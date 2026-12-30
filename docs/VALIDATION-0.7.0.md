# Validation - v0.7.0

2026-12-30, Windows 11 x64 build 26300, Ryzen 7 5700X (16 logical processors), Radeon RX 9060 XT driver 32.0.32031.5009, 2560 x 1440 / 180 Hz display, physical client 1258 x 744 at 144 DPI, Kova 0.3.3 / LLVM-MinGW Clang 23 and Argus 0.10.1. Same protocol, scene, geometry and benchmark application source as v0.6.0. The optimized version was measured in three fresh-process runs (12,963 successful submissions, 90 software-input latencies, 111 resource samples, no failed Argus lookups). A fresh v0.6 baseline run immediately before changes corroborates the earlier three-run reference.

## Isolated profiling

All 600 queries per scene were checked against the independent linear reference. Results matched exactly before timing. Three profiler runs; table uses median duration and median paired speedup.

| Spatial metric | 10,000 cards | 100,000 cards |
|---|---:|---:|
| Linear exact card tests, 600 viewports | 6,000,000 | 60,000,000 |
| Indexed exact card tests | 58,880 | 58,880 |
| Reduction in exact tests | 99.02% | 99.90% |
| Matched visible count sum | 23,120 | 23,120 |
| Linear median (all queries) | 7.378 ms | 75.200 ms |
| Indexed median (all queries) | 0.202 ms | 0.504 ms |
| Median paired speedup | 36.69x | 149.21x |

Exact-test reduction does not count branch and leaf tests, and is not a whole-app CPU or frame-rate improvement. The profiler uses row-major spatially clustered cards; scattered insertion and overlap can reduce pruning, while exact results remain necessary.

For 100 labels per frame, 15 warmup + 150 measured frames, in six cache-enabled/disabled pairs across three profiler processes:

| Text metric | Original path (cache disabled) | Cache enabled |
|---|---:|---:|
| Median pre-EndDraw submission per frame | 1.071 ms | 0.132 ms |
| Median total wall time (150 frames) | 833.288 ms | 833.553 ms |
| Warm measured hits / misses | not cached | 90,000 / 0 |
| Maximum retained entries in this workload | 0 | 100 |
| Median paired speedup in pre-EndDraw stage | — | 8.451x |

Pre-EndDraw timing is wall time inside the caller's draw preparation and submission, not pure CPU time; total wall time remains display-synchronization limited. Real app frame rate was not accelerated eightfold.

## Matched end-to-end benchmark

Pooled 3-run v0.6 reference vs pooled 3-run v0.7 final, same DPI/client and viewport phases. CPU normalized to all 16 processors. Resource means are sampled process metrics, not entire-system usage.

| Metric | v0.6.0 | v0.7.0 |
|---|---:|---:|
| CPU, idle | 0.00% | 0.0033% |
| CPU, normal pan | 1.107% | 0.897% |
| CPU, dense pan | 3.012% | 2.225% |
| GPU, normal pan | 2.69% | 2.69% |
| GPU, dense pan | 8.21% | 8.24% |
| GPU dedicated memory, dense pan | 22.8 MiB | 22.7 MiB |
| Private resident RAM, idle | 16.92 MiB | 17.94 MiB |
| Private resident RAM, dense | 17.53 MiB | 18.30 MiB |
| Total working set, idle | 43.19 MiB | 42.65 MiB |
| Total working set, dense | 43.87 MiB | 43.08 MiB |
| Private commit, idle before workload | 37.16 MiB | 66.23 MiB |
| Private commit, normal pan | 37.01 MiB | 38.16 MiB |
| Private commit, dense pan | 41.01 MiB | 43.12 MiB |
| Private commit, cooldown | 41.01 MiB | 43.22 MiB |
| Software event-to-EndDraw p50 / p95 | 1.236 / 1.695 ms | 0.980 / 1.459 ms |
| PostMessage-to-title p50 | 11.682 ms | 11.847 ms |
| Submitted frames/s, normal | ~180.01 | ~180.00 |
| Submitted frames/s, dense | ~180.00 | ~179.97 |

Historical CPU reduction: 19.0% normal and 26.1% dense; in the immediately preceding single run v0.6 was 1.163% and 3.240%, corresponding to 22.9% and 31.3% lower in the optimized 3-run mean. Not a controlled laboratory: foreground status varied (0/33 active samples on the earlier reference vs 11/33 per optimized phase), background work, scheduler, warming and allocation behavior may influence results. The internal latency median decreased 20.7%; the longer external observation did not meaningfully change.

A memory tradeoff: private-resident RAM increased about 1.02 MiB in idle and 0.77 MiB in dense load. Idle private commit before input/load was 66.23 MiB (vs 37.16 MiB); it fell to 38.16 MiB during normal load and remained closer to the earlier baseline thereafter. Virtual commit is not resident RAM; this large initial commit difference is observed, not attributed solely to the layout cache or asserted to be a leak. Clear/disable controls are available for the label cache. Longer memory/lifecycle profiling remains a priority.

The dense optimized scenario still averaged 69.90 visible cards and 12.38 bitmap draws, same as the baseline. Completion intervals p95 normal/dense were 6.198 / 6.165 ms versus 6.187 / 6.182 ms; one optimized dense interval exceeded 10 ms (max 10.780 ms), versus none in the historical baseline and one in the fresh baseline. No significant rate change at the 180 Hz monitor; physical display FPS, scanout and actual click-to-photon are not verified. Startup external median was 172.355 ms (range 172.102–455.973 ms) vs historical median 204.305 ms; these small samples do not establish a startup improvement.

Benchmark SHA-256: `341e739694412b419dd5e86252abcd758a2db41abaf7684f66c510fc4f3871f2` (334,848 bytes); measured executable hash verified on rebuilding. Canvas demo is 223,744 bytes (218.5 KiB); profiler is 311,296 bytes. No rendering backend change or comparison with other frameworks.

## Regression gates and evidence

- 34/34 unit tests including oracle equality with scattered/large cards, insertion/selected order, move/resize refit across hierarchy boundaries and half-open/empty queries.
- C syntax checks, hardware/bitmap/eight-window smoke and new cache smoke: exact key differences, repeated hits across independent window targets, 768-entry churn (cap 256, eviction), oversized bypass, disabled path, clearing, close and fresh reopen passed.
- 10 synthetic pixel comparisons of original DrawText vs DrawTextLayout (WIC off-screen software target solely for QA) found zero differing bytes, including clipping, fractional placement, bold, Unicode, combining marks, surrogate pairs, multiple lines and RTL. This is supplemental raster equivalence, not a cross-device GPU pixel assertion; actual native GUI regressions and hardware drawing also passed.
- All five real Windows GUI suites (virtual list, components, editor, canvas, multi-window/UI Automation) and the independent consumer passed. Prior full IME/clipboard, live device-loss, screen-reader and cross-platform limitations remain.
- Raw files: [historical reference](benchmarks/0.6.0-windows-x64/aggregate.json), [fresh baseline](benchmarks/0.7.0-baseline-windows-x64/aggregate.json), [optimized results](benchmarks/0.7.0-windows-x64/aggregate.json), [profiler aggregate](benchmarks/0.7.0-profile/aggregate.json), plus individual captures/CSV and exact executable hashes in their folders. Re-run with [protocol](BENCHMARK.md) and [optimization profiling](OPTIMIZATION.md).
