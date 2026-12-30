# Validation — v0.2.0

2026-12-30, Windows 11 x64, Ryzen 7 5700X, 16 logical processors, Radeon RX 9060 XT, 144 DPI, Kova 0.3.3 / LLVM-MinGW Clang 23. Compilation and C syntax check with -Wall -Wextra passed.

- 13/13 Kova tests, including the previous 5 geometry/virtual-list tests. New tests check weighted rows, constrained columns, excessive gaps, wrap/reverse and skip-disabled focus, click routing, duplicate IDs, stable focus, theme and progress.
- Hardware Direct2D smoke open/draw/close/reopen passed.
- The independent consumer package imports new layout/widgets/focus and renders one hardware frame successfully.
- Actual Widgets GUI: Tab and Enter/Space, counter/reset, switch, checkbox, theme, disabled-control click, focus wrap/skip, two window sizes, pointer action and Esc shutdown all passed. Reverse focus is covered by unit test, not by injected Shift simulation.
- Previous 10,000-row gallery interaction script passed unchanged against both builds, verifying click, list scrolling, accent control, keyboard and closure.
- v0.1.0 executable still has SHA256 24ee6a0f99fa15ad220f58b2e2ca542c45889832679768f1158a19929fb83005.

## Idle samples

Three individual 10-second foreground samples after each respective interaction scenario. The gallery A/B runs were sequential, not randomized or repeated; values are descriptive, not a statistically rigorous performance claim. Initial window time is 50 ms polling, not first paint.

| Workload | Window detected | CPU total (%) | Working set MiB | Private commit MiB | Executable bytes |
|---|---:|---:|---:|---:|---:|
| 0.1.0 gallery | 216 ms | 0.00000 | 43.684 | 64.332 | 177152 |
| 0.2.0 gallery | 255 ms | 0.00000 | 41.453 | 64.082 | 177152 |
| 0.2.0 widgets (different workload) | 248 ms | 0.00000 | 59.961 | 80.328 | 187904 |

CPU reported zero at the timer's resolution; actual cost is not proven zero. The sample does not include compositor CPU or GPU/VRAM. No claim of faster startup or general RAM reduction is made. The old gallery binary and tagged release remain untouched. Future work: repeated workloads, window resize and scroll frame timing, GPU/VRAM measurements, input and accessibility validation.
