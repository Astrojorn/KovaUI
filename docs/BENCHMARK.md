# Reproducible Windows benchmark (0.6.0)

The benchmark is an independent Kova command using the same public Canvas, image, input, hardware Direct2D and DirectWrite APIs as the gallery. The normal toolkit is still event-driven and redraws on invalidation, not continuously. Only this opt-in benchmark requests repeated paints during bounded load phases.

## Run

Build with Kova 0.3.3 and LLVM-MinGW as documented in the README. Then run from the project directory using PowerShell 7:

```powershell
pwsh -NoProfile -File .\qa\benchmark.ps1 -Repeats 3 -IdleSeconds 10 -LatencySamples 30
```

Optional arguments: `-Exe` (benchmark executable), `-OutputDir` (must not already exist), `-Width` and `-Height` (initial outer-window physical pixels, default 1280 x 800), `-ArgusExe` (path to installed Argus), `-NoArgus` (no optional system monitor). No download, driver, network connection, administrator elevation or third-party package installation is required. Argus is an optional local observation source; enable its local MCP access if you want the extra counters. Without it, GPU, dedicated/shared GPU memory and private-resident RAM are explicitly null, not zero.

The benchmark opens its own window and posts messages only to that window. Keep it visible and avoid resizing/minimizing during the run. It will not stop other applications, change monitor settings, use global keyboard input or alter the system. Press Esc to stop an interactive run. Each automated run has bounded timeouts and tears down its own process and bridge. For portable use, run from the extracted archive: `pwsh -NoProfile -File .\qa\benchmark.ps1 -Exe .\KovaUI-benchmark.exe`.

## Scenarios

Each repetition creates a fresh process, constructs exactly 10,000 cards in a 100-column grid, and shares one 64 x 48 RGBA bitmap across every fifth card. Exposed geometry is DPI-scaled; the actual physical client dimensions and monitor information are recorded.

1. Startup: from creation to first observed ready title (external stopwatch), and from Kova main entry to first successful EndDraw (Kova monotonic clock).
2. Idle: default 10 seconds, after a short settling period. No input or requested redraw; measure process resource counters.
3. Latency: default 30 sequential synthetic Win32 key messages routed through the normal event loop, shifting the camera a small amount. Record receipt-to-successful EndDraw and draw itself with the in-process monotonic clock; separately measure PostMessage-to-title acknowledgment with an external stopwatch and approximately 1 ms polling (actual scheduling may be coarser).
4. Normal active canvas: 100% zoom, deterministic horizontal/vertical oscillating pan. Warm up 2 seconds, then actively invalidate for at least 12 seconds. No artificial sleep or changed display synchronization.
5. Dense active canvas: approximately 50.7% zoom (six wheel notches), same pan pattern and durations. More cards become visible without changing the 10,000-card scene.
6. Cooldown: 5 seconds without requested redraw, after load. Observe retained process memory and return to idle CPU/GPU. This is not a long-run leak test.

The active phases retain up to 16,384 frame samples in memory and emit CSV rows only after a phase. A failed, recreated or otherwise unsuccessful EndDraw fails that run rather than hiding it. The runner verifies sample counts, sequential indices, positive times and accounting of elapsed intervals. It records process times and memory at approximately 1-second intervals; samples crossing the phase end are excluded.

## Metrics and interpretation

- Frame draw duration = camera movement, BeginDraw, canvas traversal/culling, visible drawing and successful EndDraw; includes time inside Direct2D and any blocking/synchronization there. Not a standalone GPU rendering timer.
- Completion interval = time between successive successful EndDraw completions, including event dispatch and scheduling. Submitted frames/s = successful submissions divided by measured phase length. This is neither display FPS nor a guarantee that the compositor displayed every submission. Monitor synchronization may cap the observed rate.
- Latency to EndDraw starts when the application receives the key event (not at hardware input). Post-to-title includes dispatch and acknowledgment observation and is a separate upper-bound-like software proxy, not click-to-photon.
- CPU = process CPU time divided by elapsed wall time and logical processor count; one-core equivalent is also reported. Zero reflects measurement resolution. Working set is total resident process memory; private commit is not equivalent to physical RAM. The optional monitor's private-resident figure is separate. GPU use/VRAM/shared memory are reported by Argus for the benchmark PID only, and may include driver allocations or trailing monitor samples. The record includes sample counts; absent metrics remain null.
- Percentiles use nearest rank (`ceil(p*n)`) on raw frame/latency samples. Resource summaries use actual interval-weighted CPU and arithmetic means for sampled memory/GPU; not a whole-system benchmark. Foreground sample counts are recorded; visibility does not guarantee lack of occlusion.
- The benchmark binary includes timing, sampling and stdout code and is not a minimal toolkit or gallery size measurement. No inference about Tauri, GPUI or Blood UI is made.

## Outputs

A newly created results directory contains `summary.json` and one `run-N.json` per process, `frames.csv` (per-frame draw time, interval, visibility and images), `latency.csv` (each posted input), `resources.csv` (per-interval CPU and sampled memory/GPU), and the original process frame text. All durations include explicit units, and the executable SHA-256 and hardware context are recorded. Do not mix results across window size/DPI, display refresh rate, driver, system load, or active/idle scenarios.

To pool repetitions using the saved raw data, run `pwsh -NoProfile -File .\qa\benchmark-summary.ps1 -ResultDir <results-directory>`; optionally add `-OutputPath <new-json-file>`. The v0.6.0 reference series is saved under `docs/benchmarks/0.6.0-windows-x64`.