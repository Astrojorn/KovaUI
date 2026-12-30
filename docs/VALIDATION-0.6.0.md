# Validation - v0.6.0

2026-12-30, Windows 11 x64 build 26300, Ryzen 7 5700X (8 cores / 16 logical), Radeon RX 9060 XT, driver 32.0.32031.5009, monitor 2560 x 1440 at 180 Hz, 144 DPI, benchmark outer window 1280 x 800 physical pixels, client 1258 x 744. Kova 0.3.3 commit 28519f4115b5, LLVM-MinGW Clang 23. Argus 0.10.1 local MCP for metrics of the benchmark PID only.

## Three fresh-process repetitions

10 s idle, 30 sequential software input events, 2 s warmup then at least 12 s measured for each of two pan scenarios, and 5 s cooldown per process. A separate preliminary run was not included in the final aggregates. Exactly 12,965 submitted frames and 90 latency samples in the final series. All 111 resource intervals had usable optional Argus data; no foreground samples were recorded, although the test window was visible/not minimized. The results describe hardware render submissions and process telemetry, not confirmed physical presentation.

| Metric (pooled) | Idle | Normal pan | Dense pan | Cooldown |
|---|---:|---:|---:|---:|
| CPU, normalized to all 16 logical processors | 0.00% | 1.11% | 3.01% | 0.00% |
| Private resident RAM (MiB) | 16.92 | 17.05 | 17.53 | 17.60 |
| Total resident working set (MiB) | 43.19 | 43.35 | 43.87 | 43.96 |
| Private commit (MiB) | 37.16 | 37.01 | 41.01 | 41.01 |
| GPU usage, sampled process mean | 0.00% | 2.69% | 8.21% | 0.00% |
| Dedicated GPU memory (MiB) | 20.50 | 20.50 | 22.80 | 22.80 |
| Shared GPU memory (MiB) | 2.80 | 2.80 | 2.80 | 2.80 |
| Resource samples | 30 | 33 | 33 | 15 |

Maximum sampled private-resident RAM was 17.60 MiB, total working set 43.965 MiB and GPU use 8.3%. CPU mean is interval-weighted; other resource values are arithmetic averages of the samples. Rounded zero does not imply no CPU or GPU cost. After workload the renderer returned to idle; the modest retained memory can reflect caching/allocator high-water marks and does not establish or disprove a slow leak.

| Active workload | Normal (100% zoom) | Dense (~50.7% zoom) |
|---|---:|---:|
| Scene cards | 10,000 | 10,000 |
| Mean visible cards | 20.37 | 69.90 |
| Maximum visible cards | 24 | 80 |
| Mean bitmap draws | 4.37 | 12.38 |
| Successful submissions | 6,483 | 6,482 |
| Submissions/s range over the three runs | 180.010–180.012 | 179.997–180.011 |
| Draw duration p50 / p95 / p99 (ms) | 5.499 / 6.142 / 6.372 | 5.503 / 6.134 / 6.358 |
| Completion interval p50 / p95 / p99 (ms) | 5.546 / 6.187 / 6.457 | 5.551 / 6.182 / 6.428 |
| Maximum completion interval (ms) | 8.647 | 7.805 |
| Recorded completion intervals >10 ms | 0 | 0 |

The measured ~180 submissions/s matches the 180 Hz display setting. This suggests a synchronization limit in this setup; it does not establish an uncapped throughput limit or claim 180 physically displayed FPS. Draw timings include EndDraw blocking. Only visible cards are painted; all 10,000 scene entries are examined by the current culling implementation.

| Software latency / startup | Result |
|---|---:|
| Kova receives key → successful EndDraw, p50 / p95 | 1.236 / 1.695 ms |
| Same, maximum | 2.645 ms |
| PostMessage → observed window title acknowledgment, p50 / p95 | 11.682 / 13.378 ms |
| Same, maximum | 20.059 ms |
| Fresh process launch → first ready title, median (range) | 204.305 ms (189.897–252.783) |
| Kova main → first successful EndDraw, median (range) | 151.280 ms (139.942–202.188) |

Software event measurements exclude physical input hardware latency and do not include verified display scanout. The external title observation has polling/scheduling delay and is separate from event-to-EndDraw.

Benchmark executable: 326,144 bytes (318.5 KiB), SHA-256 `ad28514c4ec857c7032e67573f58dbe9644b9e61ecc65ab40dddfda6175ac9ae`. The benchmark uses additional clock and stdout code. Existing five GUI demo binaries are byte-for-byte equal to v0.5.0 (including canvas 215,552 bytes and windows 209,408 bytes); the renderer and UI API were not changed in this phase.

## Regression and evidence

- 30/30 Kova unit tests, GPU smoke, WIC image smoke, eight-window smoke: passed.
- All five native GUI QA scripts against v0.6.0 (virtual list, components, text editor, canvas and multi-window/UI Automation): passed. The external consumer built and drew successfully.
- The benchmark pilot and three final repetitions completed successfully; per-phase headers, frame sample counts/order, positive durations and interval accounting validated. Aggregate script self-tests quantiles and missing data behavior. Full optional no-Argus execution not part of the final trial.
- Raw records: [machine and run summary](benchmarks/0.6.0-windows-x64/summary.json), [pooled aggregate](benchmarks/0.6.0-windows-x64/aggregate.json), [frames](benchmarks/0.6.0-windows-x64/frames.csv), [resources](benchmarks/0.6.0-windows-x64/resources.csv), [inputs](benchmarks/0.6.0-windows-x64/latency.csv). See [protocol](BENCHMARK.md).
- Recompute the aggregate: `pwsh -NoProfile -File .\qa\benchmark-summary.ps1 -ResultDir .\docs\benchmarks\0.6.0-windows-x64`.

No real click-to-photon, actual displayed FPS, 4K/stress beyond this scenario, extended memory soak, battery/power, performance comparison against other frameworks, or non-Windows result is claimed. Prior device-loss, clipboard/IME and screen-reader limitations remain.
