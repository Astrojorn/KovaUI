# Validation - v0.9.0

2026-12-30. Windows 11 x64 build 26300, Ryzen 7 5700X / 16 logical processors, Radeon RX 9060 XT driver 32.0.32031.5009, 2560×1440 display at 180 Hz. Matched benchmark window 1280×800 physical outer, 1258×744 client at 144 DPI. Kova 0.3.3 (commit 28519f4115b5), LLVM-MinGW Clang 23, Argus 0.10.1 and optional independent Windows GPU formatted counters.

## Initial memory: finding and intervention

The previous ~29 MiB startup private-commit difference was reproduced by **two alternating pairs** of fresh exact v0.6.0/v0.8.0 benchmark binaries. VirtualQueryEx sampled metadata of the launched PID; no target memory contents or addresses were retained.

| Measurement (MiB) | v0.6 pair 1 | v0.8 pair 1 | v0.6 pair 2 | v0.8 pair 2 |
|---|---:|---:|---:|---:|
| Initial private commit | 37.15 | 66.25 | 37.14 | 66.08 |
| Initial virtual private committed ranges | 32.29 | 61.25 | 32.28 | 61.09 |
| Initial mapped committed ranges | 37.34 | 37.34 | 37.34 | 37.34 |
| After dense private commit | 40.99 | 43.18 | 40.96 | 43.03 |

The dominant candidate allocation group had 33,554,432 private committed bytes initially and 5,505,024 after dense load, a decrease of exactly 28,049,408 bytes (26.75 MiB) in both repetitions. Reserved bytes in the same group increased by the same amount; this is decommit, not an equivalent release of physical RAM. The residual between private commit and virtual private counting remained approximately 5 MiB. No mapped-commit change explains the difference. The installed Kova runtime uses the bundled mimalloc 2.2.7; region metadata does not establish allocation call stacks or exact module ownership.

The same v0.9 benchmark executable was then tested with two alternate pairs per intervention (5 s idle, 30 identical posted inputs, another 5 s idle). Explicit reserve for the known 10,000-card scene: 66.10 MiB private commit off vs 66.16 MiB on, with resident total 41.94 vs 41.78 MiB; no material commit reduction. The API remains useful to avoid dynamic container growth for known batches, not claimed as the memory solution.

Based on the runtime notice, linked option names, and [mimalloc maintainer's Windows guidance](https://github.com/microsoft/mimalloc/issues/659), the next A/B changed **only** the child process's documented MIMALLOC_EAGER_COMMIT environment option (absent vs 0). This produced:

| Mean over 10 samples per phase | Default | Lazy commit |
|---|---:|---:|
| Initial private commit | 66.20 MiB | **36.99 MiB** |
| Initial total working set | 40.74 MiB | 41.79 MiB |
| Post-input idle private commit | 66.23 MiB | 37.04 MiB |
| Post-input idle total working set | 40.79 MiB | 41.86 MiB |

The matched executable's 29.21 MiB (44.12%) lower initial private commitment reproduces the magnitude of the previous difference; the eager-commit policy is the supported explanation for the observed excess, not a label cache leak. It costs about 1 MiB extra resident working set in these idle samples, so do not describe this as 29 MiB physical RAM savings. The allocator option is exposed via the opt-in process-local launcher (`qa/launch-low-memory.ps1`), not set globally or imposed by KovaUI. Direct execution retains the runtime's default; sources and compiler/runtime binaries are unchanged. No unsafe allocator decommit or unsupported internal APIs are called.

## GPU and matched frame scheduling runs

Three fresh runs, same v0.9 executable, one each at the original synchronization-limited default, low-commit mode, and low-commit + nominal 60-update scheduler. All used 5-second initial idle, 10 input latency samples and standard 2 s warmup / 12 s per active phase. Foreground observations in dense phases were 0/11 in each run; no display configuration or focus was forced. A previous v0.8 run with different foreground observations reported 12.4% Argus GPU usage. It was not reproduced here. Windows WMI queries were filtered by exact benchmark PID and independently sampled; engine maximum and sum are separate metrics. Windows counter lookups all succeeded; Argus had two missing observations in the lazy run, none in the other two (dense samples all available).

| Metric | Default | Lazy commit | Lazy + paced |
|---|---:|---:|---:|
| Idle private commit (MiB) | 66.21 | 36.95 | 36.83 |
| Idle working set (MiB) | 40.69 | 40.68 | 40.79 |
| Dense private commit (MiB) | 69.93 | 42.46 | 41.69 |
| Normal submissions/s | 180.013 | 180.011 | 39.937 |
| Dense submissions/s | 180.009 | 179.998 | 54.916 |
| Dense CPU total | 2.12% | 2.04% | 0.21% |
| Dense Argus GPU | 6.75% | 6.75% | 2.53% |
| Dense Windows max engine / sum | 8.00% / 8.00% | 8.00% / 8.00% | 2.45% / 2.45% |
| Dense Argus dedicated allocation (MiB) | 22.38 | 22.80 | 22.77 |
| Dense Windows dedicated allocation (MiB) | 22.76 | 22.76 | 22.76 |
| Dense completion interval p95 | 6.118 ms | 6.134 ms | 30.552 ms |
| Mean dense visible cards | 69.90 | 69.90 | 69.91 |
| Successful submissions, both active phases | 4,322 | 4,322 | 1,139 |

At the original cadence the low-commit option preserved ~180 submissions/s and similar dense CPU and GPU values in the two one-run comparisons. GPU sampling sources differ in cadence/quantization; they agree on direction. The original 12.4% one-run observation cannot establish a regression; conditions and independent samples vary. Paced draw deliberately updates less often (actual cadence 40/55 rather than exact 60) and pans per submitted frame, with similar visible cards. In dense load this is 62.5% less sampled Argus GPU utilization and 69.3% less Windows maximum engine utilization than the unpaced low-commit run, but **not** equivalent animation cadence or a general renderer speedup. No claim of displayed FPS. CPU zeros at low cadence reflect measurement resolution. Native scheduler has no global timer resolution impact.

Benchmark executable 339,456 bytes (331.5 KiB), SHA-256 `ea62526e10c1d5c89270760dc15ce831f58106a490839422c80e349424cf4d1e`. The canvas demo is 225,792 bytes (220.5 KiB).

## Regression

35/35 deterministic Kova tests including capacity-reservation bounds, hardware/image/window/cache smoke tests, ten software offscreen pixel equivalence cases and native recovery QA passed. The added direct native scheduler QA verified replacement, independent timers, cancellation, minimize/restore, rejection in an active frame and close; observed 125/93 ms from common start for 120/45 ms timers on Windows (timing is not precise). Existing widget/UIA/editor/canvas functionality remains within the prior scope; live hardware loss, full editor accessibility and non-Windows backends remain unverified.

## Extended stability: lazy commit and one-shot scheduling

The latest soak exercised the opt-in allocator setting and scheduled each 100 ms cycle through the new native one-shot frame API instead of blocking the event loop with a sleep. Two windows, one shared 64×64 RGBA image, one temporary 128×128 image every fifth cycle, secondary-window reset every eighth, trim every tenth and secondary window close/reopen every thirtieth.

- **240.003 seconds (4 minutes), 2,177 cycles**, 346 actual target creations, 272 explicit resets, 217 trims, 72 secondary window close/reopens and 435 temporary image allocations/releases. No spontaneous target losses. At every completed cycle, two live windows/targets/bitmap copies, exactly one retained image, 16 KiB CPU image bytes, 32 KiB logical GPU image backing, bounded label/font counts; final session reported zero owned resources.
- 220 internal resource samples and 119 external process samples. Mean private commit 30.9961 MiB in seconds 10–30 and 31.3203 MiB in the last 20 seconds; all late samples were exactly 31.3203 MiB. Working set warmup mean 40.209 MiB, late plateau 42.625 MiB.
- Process handles rose during warmup (810.1 early mean) and plateaued at 831 late, maximum 835 during the run; GDI objects remained 9 and USER objects plateaued at 23. Normalized CPU mean 0.0339%. The v0.8 120-second lifecycle workload had 70.75 MiB late commit and 56.83 MiB late working set; this run differs by allocator mode and scheduler, so the difference is descriptive rather than a strict isolated A/B.

No progressive resource invariant failure or continuing late-period growth was observed within the 4-minute workload. This is not proof of zero slow leaks over an arbitrary run. Stability executable SHA-256: `3e682d13bdd5d67f38679a5221308140db93df40827ec093f69042ba41a0d402` (305,152 bytes).

## Evidence

- [Allocation snapshots](benchmarks/0.9.0-allocation-trace/snapshots.csv) and [anonymized largest changes](benchmarks/0.9.0-allocation-trace/largest-changes.csv).
- [Capacity reserve A/B](benchmarks/0.9.0-reserve-ab/summary.json), [allocator lazy-commit A/B](benchmarks/0.9.0-allocator-ab/summary.json).
- [Default benchmark](benchmarks/0.9.0-default/summary.json), [lazy commit benchmark](benchmarks/0.9.0-lazy/summary.json), [paced benchmark](benchmarks/0.9.0-paced/summary.json), complete raw CSV and aggregate files in each folder.
- [Extended soak summary](benchmarks/0.9.0-stability/summary.json), [resource samples](benchmarks/0.9.0-stability/resources.csv) and [process samples](benchmarks/0.9.0-stability/process.csv). Reproduce with `qa/stability.ps1 -LazyCommit`.

All five actual native GUI regression suites (virtual list, components, editor, canvas and multi-window/UI Automation) and the independent Kova consumer passed against the final v0.9.0 binaries. The opt-in low-commit launcher was tested with the hardware smoke executable and exited successfully.
