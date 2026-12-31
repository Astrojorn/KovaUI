# Allocation trace, scene reservation and frame scheduling (0.9.0)

## Allocation profile

The v0.8 investigation ruled out the label cache as the main source of the initial committed-memory difference. In v0.9 the new `qa/allocation-trace.ps1` launches the exact v0.6 and v0.8 benchmark binaries in alternating fresh-process pairs. The same 10,000-card scene, dimensions, 30 posted input events and dense phase are used. It samples process private commit and working set and walks the virtual address map of the benchmark PID only, using VirtualQueryEx metadata (no memory contents or raw addresses). Four stages: initial idle, after input, dense active and after dense. It groups committed private/mapped/image and reserved regions by allocation base, ranks largest changes and discards the addresses before serializing. The groups are observations, not allocation call stacks; address reuse can complicate correspondence. Virtual private committed ranges and process-private commitment have different accounting views. Mapped committed ranges do not imply unique process-owned commit.

```powershell
pwsh -NoProfile -File .\qa\allocation-trace.ps1 -ReferenceExe .\dist\v0.6.0\benchmark.exe -CandidateExe .\dist\v0.8.0\benchmark.exe -Pairs 2
```

The official installed Kova 0.3.3 runtime sources for the Windows executable use bundled mimalloc for Kova-managed blocks and a separate C heap for C allocation. A large reserved region with committed pages later decommitted is consistent with allocator behavior; a virtual region walk by itself cannot identify the allocating function or prove ownership by a specific runtime. Do not force decommit of live allocations or alter global memory settings.

## Scene preallocation

`Canvas.reserve_cards(additional)` reserves additional capacity in the card list, ID map and both spatial hierarchy levels before bulk insertion. It does not alter any IDs, state or painter order. It refuses a request exceeding one million total cards (existing incremental insertion API is unchanged). Actual allocator failure behavior is the same as the standard Kova containers, not a promise to recover from host OOM. The canvas gallery and benchmark, which know the 10,000-card scene size, use this by default. The same benchmark binary accepts `--no-reserve` to reproduce the old incremental build. The runner `qa/benchmark-memory.ps1 -CompareReserve` alternates reservation off/on with the same binary, identical input and stage timing.

## Optional deferred drawing

`schedule_frame(delay_ms)` requests a single window-local invalidation, replacing any previous scheduled request. Delay zero invalidates immediately. Nonzero requests use a Win32 window timer (clamped to its 10 ms minimum, accepted range 1–60,000 ms), checked against a monotonic tick deadline; expiration kills the timer and invalidates the window. If an old timer message arrives early, it does not expire the new request. `cancel_scheduled_frame()` removes a pending request; `frame_scheduled()` queries the currently selected window. All are owner-thread operations, between frames, and requests are rejected for invalid/minimized/hidden windows or fatal state. Minimize/destroy cancels pending timers; normal restoration redraws on its own. Immediate invalidate cancels the scheduled request. OS paints and input can still cause earlier draws independently, and timer delivery can be delayed. No periodic redraw is started by default and no global clock-resolution or driver setting changes.

The deterministic benchmark supports `--paced-60`, targeting a roughly 60/s update cadence by scheduling a frame after the remaining nominal frame budget. This is not a hard-real-time FPS cap: Windows timer granularity, event scheduling and display synchronization can lower the actual rate. Frame submission counts and elapsed times are measured. Panning steps are still per submitted frame, so pacing reduces animation speed in this synthetic variant; scene content and visible workload per frame remain comparable.

```powershell
pwsh -NoProfile -File .\qa\benchmark.ps1 -Exe .\dist\v0.9.0\benchmark.exe -Repeats 2 -GpuCounters
pwsh -NoProfile -File .\qa\benchmark.ps1 -Exe .\dist\v0.9.0\benchmark.exe -Repeats 1 -GpuCounters -Paced60
```

Optional `-GpuCounters` augments Argus with Windows GPU engine and process-memory formatted performance counters filtered to the launched PID. They are independently sampled, not synchronized with Argus, and unavailable data is null. Maximum engine percentage is not sum of engines; sum can exceed 100% on concurrently active engines. 3D max, dedicated/shared/committed values and query overhead are recorded. These counters report GPU allocated memory, not necessarily resident VRAM, and cannot establish physical screen FPS. Foreground observations are recorded; the harness does not force focus or change display settings.

## Extended stability

The lifecycle soak defaults to 240 seconds (twice v0.8) with the same two-window image/target/cache churn and process sampling. Use `qa/stability.ps1` with its new default, or `-ExpectedSeconds 120` when explicitly using the older v0.8 executable. Native scheduler QA covers replacement, independent windows, cancellation, rejection during draw, minimize/restore, and close; time checks tolerate Windows clock granularity. See [validation](VALIDATION-0.9.0.md) for actual results.

## Low-commit launch profile (Windows)

The trace identified a 32 MiB private committed group in the candidate that later decommitted 26.75 MiB (leaving 5.25 MiB). The reserve/off experiment alone did not materially change initial commit. The installed Kova runtime bundles mimalloc 2.2.7, and its allocator option table in the compiled example contains eager_commit. The [mimalloc maintainer's Windows commit guidance](https://github.com/microsoft/mimalloc/issues/659) describes disabling eager commit, and the [upstream options documentation](https://github.com/microsoft/mimalloc#common-options) describes process environment overrides. We tested only MIMALLOC_EAGER_COMMIT=0 in a newly launched process; no other allocator option was changed.

```powershell
pwsh -NoProfile -File .\qa\benchmark-memory.ps1 -CompareLazyCommit -Pairs 2
pwsh -NoProfile -File .\qa\launch-low-memory.ps1 -Exe .\dist\v0.9.0\canvas.exe
# Extracted portable package:
pwsh -NoProfile -File .\qa\launch-low-memory.ps1 -Exe .\KovaUI-canvas.exe
```

The launcher is opt-in: it supplies an environment value only to the chosen child, before the runtime initializes. It does not modify user/machine environment variables or the compiled Kova runtime. Direct launching retains the allocator's existing defaults. The option can change commit timing and potentially page-fault/throughput behavior; measured data are in validation. Use the same binary and `-LazyCommit` to reproduce performance and soak measurements; do not assert that lower private commit equals lower resident RAM.


## Independent application A/B (0.36 checkpoint)
The existing opt-in launcher was tested independently in the PKMS 2 MCP and Órbita editor. PKMS ping commit 32.96→1.85 MiB, resident WS 5.43→5.45; Órbita baseline and KovaUI both reduced committed memory by about 30 MiB, with similar WS. After 15 s cooldown the KovaUI transient ~20 MiB private group decommitted independent of lazy profile. No all-workload latency claim or automatic default change. Use [pilot raw and summary data](benchmarks/0.36.0-pilot-memory/) and [scope/limitations](UPSTREAM-PILOTS.md). Keep process-only option and measure again in your own workload.
