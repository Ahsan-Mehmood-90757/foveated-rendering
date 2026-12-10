# Hardware capabilities

**Nothing in this file has been measured yet.** It is filled in during M2 on the Windows PC.
Do not copy expectations from the internet into the "Measured" column.

| Item | Measured on RX 6700 XT | How |
|---|---|---|
| Windows version / build | _TBD_ | `winver` |
| AMD driver version | _TBD_ | Adrenalin > Settings, or DXGI `CheckInterfaceSupport(IDXGIDevice)` |
| Adapter name, VRAM, LUID | _TBD_ | `IDXGIAdapter1::GetDesc1` |
| Max feature level | _TBD_ | probe 12_0 / 12_1 / 12_2 with `D3D12CreateDevice` |
| `VariableShadingRateTier` | _TBD_ | `OPTIONS6` |
| `ShadingRateImageTileSize` | _TBD_ | `OPTIONS6` |
| `AdditionalShadingRatesSupported` (2x4/4x2/4x4) | _TBD_ | `OPTIONS6` |
| `PerPrimitiveShadingRateSupportedWithViewportIndexing` | _TBD_ | `OPTIONS6` |
| `ID3D12GraphicsCommandList5` obtainable | _TBD_ | `QueryInterface` |
| Shader Model 6.4 (`SV_ShadingRate`) | _TBD_ | `D3D12_FEATURE_SHADER_MODEL` |
| Other VRS-relevant caps (MSAA interaction, SV_ShadingRate + depth export) | _TBD_ | read docs on the day |

Expected-but-unverified: RDNA 2 is marketed as DirectX 12 Ultimate (which includes VRS Tier 2).
Whether 4x4 is exposed is exactly the thing we must not assume.

## Decision table once measured

| Result | Consequence |
|---|---|
| Tier < 2 or NOT_SUPPORTED | Screen-space shading-rate-image foveation is impossible on this stack. Report it. Do **not** substitute per-draw VRS silently. Options: other GPU, or Vulkan `VK_KHR_fragment_shading_rate` (separate investigation). |
| Tier 2, `AdditionalShadingRatesSupported = FALSE` | Max coarse rate is 2x2: config resolves to 1x1 / 2x2 / 2x2 (theoretical bound 29 %). Consider 1x1 / 1x2-or-2x1 / 2x2 gradient. |
| Tier 2 with 4x4 | Proceed with the default 1x1 / 2x2 / 4x4. |
