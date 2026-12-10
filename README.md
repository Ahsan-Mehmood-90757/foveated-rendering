# Universal fixed foveated rendering for PC games (experimental)

Goal: cut real pixel-shading work with D3D12 Variable Rate Shading, first in a standalone demo, later in
games, eventually driven by eye tracking. **Post-processing a finished frame is never counted as a saving.**

## Milestone status

| | Milestone | Status |
|---|---|---|
| M0 | Environment + repo | Done for the Linux dev container. **Intel Mac not inspected yet** - run `scripts/check_env.sh` there. |
| M1 | Portable foveation map + tests + visualisation | **Done** (26 + 9 + 11 tests pass; GCC + Clang) |
| M2 | Windows capability detection (RX 6700 XT) | Not started - needs the PC. See below |
| M3 | Standalone DX12 VRS scene | Not started |
| M4 | Benchmarks + quality evaluation | Not started |
| M5 | Cyberpunk 2077 / NieR:Automata integration research | Not started |
| M6 | Eye tracking | Not started |

## Build and test

macOS / Linux, any of:
```bash
./scripts/build_and_test.sh                 # uses cmake if present, else compiles directly
```
```bash
cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure
```
Requirements: a C++17 compiler (Xcode Command Line Tools: `xcode-select --install`). CMake is optional.
Check a machine first with `./scripts/check_env.sh`.

Generate pictures / stats:
```bash
build/foveation_viz --out map.png --ascii
build/foveation_viz --width 2560 --height 1440 --tile 16 --fx 0.3 --fy 0.6 --grid --out map.png
build/foveation_viz --supported core --out fallback.png   # simulate a GPU without 4x4
build/foveation_viz --help
```
Colours: **yellow = 1x1**, **teal = 2x2**, **purple = 4x4** (also separable in greyscale), red cross = fixation.
Examples in `docs/images/`. Rates shown are *requested* (or resolved against a *simulated* capability set).

## Layout
See `docs/architecture.md` (algorithm, D3D12 translation design, limits of VRS, visual-angle notes),
`docs/hardware-capabilities.md` (to fill in on Windows), `docs/benchmark-protocol.md` (M4 draft).

## Known limitations (M1)
- Nothing has run on your Mac, on Windows/MSVC, or on a GPU. Verified only with GCC 13 (+ASan/UBSan) and
  Clang 18 on Linux, -Wall -Wextra -Wpedantic -Wconversion clean.
- The 15.3 % "theoretical shading fraction" for the default zones is an upper bound, not a prediction.
- Radii are in units of `min(W,H)`; degrees-of-visual-angle conversion is documented, not implemented.
- Only three concentric zones; rate "stripes" (1x2/2x1) are supported by the types but not generated.
- The PNG writer is uncompressed (palette images ~550 KiB each); fine for debugging.
- 8x8 tile size is a placeholder until the GPU reports its real `ShadingRateImageTileSize`.

## Continuing with M2 on the Windows PC
1. Install (all free): Visual Studio 2022 Community with "Desktop development with C++" + a Windows 10/11 SDK
   (>= 10.0.18362), CMake (bundled with VS or cmake.org), Git.
2. Copy this repo over (zip/USB/GitHub) and, as a sanity check *before* any DX12 work, run
   `cmake -S . -B build && cmake --build build --config Release && ctest --test-dir build -C Release`.
   The MSVC build has never been tried - fix any compile errors first.
3. Run `winver` and note the Windows version/build and the AMD driver version.
4. Ask Claude to start M2: a minimal console app in `src/platform/windows/` that creates a D3D12 device on the
   discrete adapter, queries `D3D12_FEATURE_D3D12_OPTIONS6`, `ID3D12GraphicsCommandList5` and Shader Model 6.4,
   prints everything, and converts the result into `SupportedRates`. Start from Microsoft's
   `D3D12VariableRateShading` sample in DirectX-Graphics-Samples; re-check the API docs at that time.
5. Paste the output into `docs/hardware-capabilities.md`. Do not start M3 until the decision table there is resolved.
