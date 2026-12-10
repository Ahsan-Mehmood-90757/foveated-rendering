# Architecture

Status: M0 + M1 done (portable core). Everything below the "Windows backend" heading is a
**design for M2/M3, not yet implemented or run on hardware.**

## Goal and the one rule that matters

Reduce *actual* pixel-shading work by feeding the GPU a shading-rate image **before** pixel
shading runs (D3D12 Variable Rate Shading). Post-processing an already-rendered frame is not
foveated rendering and will never be used as evidence of GPU savings.

## Layout

```
src/core/   platform-independent, no DirectX, builds on macOS/Linux/Windows
  ShadingRate.h      requested rates; numeric values == D3D12_SHADING_RATE
  FoveationMap.*     config validation, map generation, stats, R8 packing
  RateSelection.*    requested rate -> best supported rate (capability fallback)
src/viz/    PNG writer + map renderer (debug tool; also platform independent)
tools/      foveation_viz CLI
tests/      dependency-free tests (tests/TestHarness.h), run via ctest
src/platform/windows/   (M2+) D3D12 device, VRS capabilities, shading-rate image, renderer
```

The core never includes a DirectX header. The Windows backend converts between the two worlds
only at the edge (capabilities in -> `SupportedRates`, `FoveationMap` out -> R8 bytes).

## Algorithm (src/core/FoveationMap.cpp)

1. Tile grid: `tilesX = ceil(W / tileW)`, `tilesY = ceil(H / tileH)`.
2. Tile centre in pixels, using the part of the tile actually inside the target
   (so a 4-px-wide edge tile has its centre 2 px in, not 16).
3. Distance from the fixation point `(fx*W, fy*H)` is measured **in pixels** (isotropic), so zones
   are true circles on screen at any aspect ratio.
4. Radii are fractions of `min(W, H)` (= screen height on landscape). 18 % of 1080 = 194 px.
5. `d < r_inner` -> inner rate; `d < r_middle` -> middle rate; otherwise outer.
   Strict `<`: radius 0 means "no such zone".

Validation rejects: zero sizes, NaN/inf, fixation outside [0,1], negative radii, inner > middle,
invalid rate values, rates that get *finer* toward the periphery, and absurd tile counts.
`GenerateFoveationMap` throws `std::invalid_argument` rather than silently clamping.

### Radius unit - a decision you may want to change

Normalising by `min(W,H)` makes one number mean the same physical size on every aspect ratio.
Alternatives: normalise by the diagonal, or specify radii in degrees of visual angle
(see below). Degrees is the long-term goal; it needs monitor size + viewing distance, which only
the app layer knows, so it should be a conversion *in front of* this API, not inside it.

### Theoretical shading cost (`ComputeStats`)

`shadingInvocationFraction = sum(tilePixels / rateArea) / totalPixels`.
For the default 1080p config this is **15.3 %** (5.7 % at 1x1, 19.8 % at 2x2, 74.5 % at 4x4).
This is an **upper bound on shading savings**: it ignores quad/helper-lane overshading, vertex
and geometry work, ray tracing, compute passes, post-processing, memory bandwidth and fixed costs.
Real speed-ups will be far smaller. Only benchmarks (M4) count.

## Translating the map into a D3D12 shading-rate image (design for M2/M3)

Facts from the Microsoft VRS documentation (to be re-verified against current docs on the PC):

| Item | Value |
|---|---|
| Capability query | `CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS6)` -> `D3D12_FEATURE_DATA_D3D12_OPTIONS6` |
| Fields used | `VariableShadingRateTier` (NOT_SUPPORTED / 1 / 2), `ShadingRateImageTileSize`, `AdditionalShadingRatesSupported` |
| Tier 1 | per-draw rate only (`RSSetShadingRate`). **No shading-rate image -> cannot do screen-space foveation** |
| Tier 2 | adds per-primitive rate (`SV_ShadingRate`) and the screen-space shading-rate image |
| Always-defined rates | 1x1, 1x2, 2x1, 2x2 |
| `AdditionalShadingRatesSupported` | gates 2x4, 4x2, 4x4 (one flag covers all three) |
| Command list | `ID3D12GraphicsCommandList5` (Windows 10 1903+ SDK) |
| Image resource | 2D texture, `DXGI_FORMAT_R8_UINT`, size `ceil(W/tile) x ceil(H/tile)`, 1 mip, no MSAA |
| Image state when bound | `D3D12_RESOURCE_STATE_SHADING_RATE_SOURCE` |
| Texel value | the `D3D12_SHADING_RATE` numeric value - identical to our `ShadingRate` (asserted by a unit test) |
| Bind | `RSSetShadingRateImage(image)` (pass `nullptr` to disable) |
| Combiners | `RSSetShadingRate(base, {c0, c1})`; c0 merges base with per-primitive rate, c1 merges that result with the image |

Planned wiring: `RSSetShadingRate(1x1, {PASSTHROUGH, OVERRIDE})` so the image alone decides.
(`MAX` for c1 would instead keep the *coarser* of the image and whatever a game sets per draw -
that matters for M5.)

Per-frame/upload path:
1. `QueryCaps()` -> build `SupportedRates` (Core + 2x4/4x2/4x4 iff `AdditionalShadingRatesSupported`).
2. `ResolveRates(cfg, supported)`; **show the user any requested->resolved change**.
3. `GenerateFoveationMap` with `tileWidth/Height = ShadingRateImageTileSize` (the hardware tile is
   a single value; our config keeps two fields only for generality).
4. `PackShadingRateImage(map, rowPitch)` with `rowPitch = align(tilesX, 256)`
   (`D3D12_TEXTURE_DATA_PITCH_ALIGNMENT`) into an upload buffer, `CopyTextureRegion` to the image,
   transition `COPY_DEST -> SHADING_RATE_SOURCE`.
   For a *fixed* centre this happens once. For eye tracking (M6) it is per frame, or the map is
   generated by a compute shader into a UAV image to avoid CPU upload latency.
5. Verify, don't trust: in the demo's pixel shader read `SV_ShadingRate` (SM 6.4) and colour-code it;
   the on-screen result must match `foveation_viz` output.

### Likely outcome to prepare for
If the RX 6700 XT reports `AdditionalShadingRatesSupported = FALSE`, 4x4 is unavailable and the
default config resolves to 1x1 / 2x2 / 2x2 (`foveation_viz --supported core`, example image 04):
theoretical bound 29.3 % instead of 15.3 %. I have **not** verified what this GPU reports; M2 will.

## What VRS cannot do (affects M4/M5 expectations)

- No effect on vertex/geometry/mesh work, draw-call count, CPU cost, ray-tracing, memory bandwidth for
  geometry. Only pixel-shader invocations (and some ROP/depth-independent cost) shrink.
- Passes that are full-screen compute shaders (many deferred lighting, SSR/SSAO, denoisers, TAA,
  upscalers) are **not** affected by the shading-rate image at all. Modern engines spend much of the
  frame there, so game-level gains can be small even when the demo shows big ones.
- Coarse shading can alias, shimmer in motion, and make zone borders visible - needs the quality
  evaluation in `benchmark-protocol.md`.

## Visual angle (for later; numbers are back-of-envelope, not validated)

24" 16:9 panel at 61 cm: 20.9 x 11.8 in -> **47.1 deg x 27.5 deg** (your "about 50 x 29" is slightly
generous; the 24" diagonal and 24" distance give 47 x 27.5). At 1080p that is ~40 px/deg.
Default radii therefore equal **~4.9 deg (inner) and ~10.3 deg (middle)**.

A common linear acuity model (minimum angle of resolution ~ 1 arcmin x (1 + E/2.3 deg)) suggests 2x2
(about 3 arcmin) stops being resolvable around E ~ 4.6 deg and 4x4 (6 arcmin) around ~ 11.5 deg -
close to the defaults, with little margin, and it only covers resolving power, not aliasing/flicker
(which are more visible in the periphery). Treat as a starting hypothesis only.

**Fixed-centre limitation:** the eye is free to move. Looking at the screen edge (~23 deg eccentric)
means staring at the 4x4 region. A fixed centre is a testbed for the VRS pipeline, not a
comfortable user experience; the gaze interface in M6 exists to fix that.

## Gaze interface (M6 design sketch)

`GazeSample { x, y (normalised), confidence, timestampNs, valid }` -> `GazeProvider::latest()`.
The renderer consumes `FoveationConfig.fixationX/Y`; a `GazePolicy` (smoothing, confidence threshold,
tracking-loss -> fixed-centre fallback, latency prediction, safety margin added to the radii) sits between
them. Swapping providers then changes nothing in the VRS backend. Not implemented yet.
