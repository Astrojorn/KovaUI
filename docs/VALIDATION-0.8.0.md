# Validation - v0.8.0

2026-12-30, Windows 11 x64 build 26300, Ryzen 7 5700X / 16 logical processors, Radeon RX 9060 XT (driver 32.0.32031.5009), Kova 0.3.3 and LLVM-MinGW Clang 23. No driver reset, system memory settings or unrelated application changes.

## Why did private commit increase before load in v0.7?

The v0.7 benchmark measured initial idle private commit of 66.23 MiB versus 37.16 MiB in v0.6, then 38.16 MiB during normal load. This is not 29 MiB of resident RAM. To investigate, isolated native probes used the **unchanged v0.7 native adapter** first: six fresh processes (3 cache-on and 3 cache-off), 24 identical labels, same window and redraws, with own-process GetProcessMemoryInfo and VirtualQuery region accounting. Median initial probe idle commit was 33.21 MiB off and 33.86 MiB on (+0.65 MiB). One cold off run was substantially higher even before any cache entries existed; timing/driver state affected commitment. Repeating the same phases against v0.8 gave 33.45 MiB off and 33.95 MiB on (+0.50 MiB). This isolates native label rendering but is not the full Kova benchmark process.

A separate controlled A/B used the exact same v0.8 benchmark executable, 10,000-card scene, identical 1280×800 outer size, and same 30 window-local input messages. Two alternated pairs, five 1-second samples per idle phase per process:

| Mean | Cache off | Cache on | On minus off |
|---|---:|---:|---:|
| Initial idle private commit (MiB) | 65.81 | 66.45 | +0.64 |
| Initial idle total working set (MiB) | 43.87 | 43.87 | +0.00 |
| After-input idle private commit (MiB) | 65.88 | 66.50 | +0.61 |
| After-input idle total working set (MiB) | 43.97 | 43.95 | −0.03 |

This reproduces the high initial commitment with both cache settings. The label cache's measured increment is small and cannot explain the previous ~29 MiB change by itself. The source of the remaining difference between v0.6 and v0.7 initial commitment is not established. It could include runtime/graphics allocator state and OS accounting. No claim that the full startup commitment difference was fixed. The cache remains enabled by default because v0.7 measured substantial CPU savings; explicit trim and disable are now available.

## Reclamation and graphics lifecycle

The native v0.8 probe added a 1024×1024 RGBA fixture (4 MiB CPU backing) and tracked its actual bitmap object ownership. Median cache-on values across three processes:

| Stage | Live targets | GPU bitmap logical backing | CPU image backing | Process private commit |
|---|---:|---:|---:|---:|
| Image drawn | 1 | 4 MiB | 4 MiB | 48.19 MiB |
| Trimmed | 1 | 0 MiB | 4 MiB | 48.19 MiB |
| Minimized (after bitmap redraw) | 0 | 0 MiB | 4 MiB | 56.19 MiB |
| Restored and image drawn | 1 | 4 MiB | 4 MiB | 60.25 MiB |
| Closed | 0 | 0 MiB | 0 MiB | 42.78 MiB |

The owned bitmap and render target release is verified; the logical byte count is **not an actual VRAM measurement**. Windows/driver private commitment did not fall at trim and increased on minimize/restore in this probe. No forced working-set trimming is used. The same-size WM_SIZE skip was exercised in native probes and QA. A fault-injected hardware QA test substituted D2DERR_RECREATE_TARGET after a successful EndDraw, preserving CPU image data and another window, then drew successfully on the recreated target: 5 target creations, 1 injected loss, 3 redundant resize skips, 1 real resize and 1 real minimized release. Closing/reopen and stale IDs passed. Actual hardware device removal was not induced or verified.

## Two-minute stability soak

Native event-driven test with 2 independent windows, temporary image allocation/release every fifth cycle, explicit secondary-window graphics reset every eighth, shared resource trim every tenth and secondary window close/reopen every thirtieth. A bounded 100 ms wait between cycles keeps this a lifecycle churn test rather than a max-FPS test.

- 120.095 seconds, 1,160 cycles; 185 target creations, 145 explicit resets, 116 trims, 38 secondary window close/reopens and 232 transient images. No spontaneous target losses. All internal resource invariants passed (two live targets, two bitmap copies, one shared image, bounded fonts/layouts); final session snapshots zero after closure.
- 116 internal resource samples and 59 external process samples.
- 10–30 second mean private commit 70.727 MiB; final 100–120 second mean 70.750 MiB (+0.023 MiB). Final private commit min/max both 70.750 MiB.
- Working set 55.456 → 56.828 MiB mean over those periods; final range 56.824–56.832 MiB.
- Handles rose during warmup (mean 821.9 early) then plateaued at 837 in all late samples; GDI 9 stable, USER objects reached 25 and plateaued. Mean normalized process CPU 0.1135%.

The data show stabilization over this specific 120-second workload, not proof that no slow leak or driver issue exists. Process-private commitment includes objects allocated by Windows and the graphics stack. The sample after session teardown confirms owned resource counts are zero; it does not assert zero OS allocations.

## Regression

34/34 Kova unit tests, hardware/image/window/text-cache smoke, 10 software offscreen pixel-equivalence cases, and the new native recovery QA passed. Owned resource counts, cache trim refusal during drawing, stale IDs, independent windows, frame accounting and simulated-recreate path verified.

## End-to-end smoke benchmark

One fresh v0.8.0 run of the existing 10,000-card protocol at 144 DPI, 1258×744 physical client, 180 Hz, Argus 0.10.1. This is a single matched regression check, not a new three-run performance claim.

| Metric | v0.7.0 (3-run pooled) | v0.8.0 (one run) |
|---|---:|---:|
| CPU normal / dense | 0.90 / 2.23% | 0.77 / 2.05% |
| GPU normal / dense | 2.69 / 8.24% | 2.70 / 12.40% |
| Private resident RAM idle / dense | 17.94 / 18.30 MiB | 18.06 / 18.59 MiB |
| Private commit idle / normal / dense | 66.23 / 38.16 / 43.12 MiB | 66.35 / 66.41 / 43.16 MiB |
| Dedicated GPU allocation dense | 22.7 MiB | 22.5 MiB |
| Software event-to-EndDraw p50 | 0.98 ms | 0.914 ms |
| Successful submissions per second normal / dense | ~180 / ~180 | 180.006 / 180.004 |

4,322 successful frame submissions; completion interval p95 normal/dense 5.830 / 5.849 ms; all 30 latency samples and Argus resource observations completed without reported lookup failures. The v0.8 run had 11/11 foreground samples in each active phase vs 11/33 in the v0.7 pooled comparison, so the higher sampled dense GPU load must not be interpreted as a confirmed regression without further matched repetitions. Physical displayed FPS and click-to-photon are still not measured. Initial idle commit remained elevated and fell only after dense workload in this single run; the diagnostic direction remains open.

The v0.8 benchmark executable is 336,384 bytes, SHA-256 `388d5de90766a141c695ea770adb7f34fb3f3542f1ac1d415f398da9a420c495`. The stability executable is 305,152 bytes, SHA-256 `2253ad187cbdf4c1d0d993d5ba74068b56526bffd46650f73c1e70eb68fb44c1`. Rebuilding after the CLI diagnostic option change preserved the measured stability binary hash. The canvas demo is 224,256 bytes.

## Evidence

- [v0.7 native probe](benchmarks/0.8.0-native-baseline/aggregate.json), [v0.8 native probe](benchmarks/0.8.0-native/aggregate.json), [same-binary application cache A/B](benchmarks/0.8.0-memory-ab/summary.json).
- [Stability summary](benchmarks/0.8.0-stability/summary.json), [owned resources](benchmarks/0.8.0-stability/resources.csv), [process samples](benchmarks/0.8.0-stability/process.csv).
- [Single-run benchmark](benchmarks/0.8.0-windows-x64/summary.json) and [aggregate](benchmarks/0.8.0-windows-x64/aggregate.json).
- Recompute native probe phases with `pwsh -NoProfile -File .\qa\memory-summary.ps1 -ResultDir .\docs\benchmarks\0.8.0-native`. Raw measurements are preserved, not inferred between samples.


All five actual native GUI regression suites (virtual list, components, editor, canvas and multi-window/UI Automation) and the standalone Kova consumer passed against the final v0.8.0 binaries. The earlier IME/clipboard, full screen-reader and real device-loss limits remain.
