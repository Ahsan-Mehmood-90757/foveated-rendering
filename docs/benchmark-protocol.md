# Benchmark protocol (draft for M4 - nothing measured yet)

Principle: no performance claim without repeated, controlled, GPU-timed runs and a stated noise floor.

## Conditions (A-D)
A. Full rate (no shading-rate image bound; `RSSetShadingRateImage(nullptr)`, base 1x1).
B. Foveated, large centre (e.g. 0.25 / 0.50).
C. Foveated, small centre + aggressive periphery (e.g. 0.10 / 0.25).
D. Simple scene, A vs B/C - expected to show little benefit; proves we are not fooling ourselves.

## Controls
Fixed resolution, fixed camera path, fixed scene, same driver and power plan, VSync off, fixed
GPU clocks if the driver allows (otherwise log clock + temperature), warm-up 30 s discarded, 60 s per run,
>= 10 runs per condition, interleaved A/B/C order (not all A then all B) to cancel thermal drift.

## Measurements
Per-frame GPU time from D3D12 timestamp queries (not just wall-clock FPS), CPU frame time (to detect
CPU-bound runs - if CPU time ~ frame time, VRS cannot help), average FPS, median / p95 / p99 frame time,
GPU clock, temperature, utilisation, config (resolution, tile size, rates, radii) written to
`results/benchmark.csv`.

## Success criteria
Report mean +/- standard deviation across runs. A difference counts only if it exceeds ~2x the A-vs-A
run-to-run spread (measure A against itself first).

## Image quality
Dump identical frames for A and B/C; compute PSNR/SSIM (and FLIP if feasible) over the whole frame and
over the periphery only; separately record subjective notes on aliasing, shimmer in motion and visible
zone edges. State the quality loss next to every speed number.
