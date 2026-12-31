# Validation 0.33.0 — Windows 2D foundation and application toolkit milestone

Windows 11 x64, AstroPC26, Ryzen 7 5700X/16 logical, RX 9060 XT, 16 GiB RAM, 144 DPI, Kova 0.3.3/LLVM-MinGW Clang 23. Eight sequential local checkpoints 0.26 through 0.33; no GitHub publication and no modification of Anvil Space.

## Verified implementation milestones

- 0.26: native ARGB primitives (fill/stroke/ellipse/line/gradient/polygon), checked clipping, balanced suppression on invalid/over-depth state.
- 0.27: affine scope and pure transform math; cropped/filtered alpha image region; exact pixel and hardware recovery samples.
- 0.28: min/preferred/max tracks, grid spans, split pane with captured pointer and accessible step controls.
- 0.29: grouping and persistent menus, separate 11 and 2 tab stacks, one click without selection, mouse move keeps list visible, keyboard and explicit dismissal.
- 0.30: high precision ScrollModel, VirtualTable up to a million rows (80 visible cap); real 10,000-row app table, selection and Home/End, captured scrollbar and offscreen UIA nodes removed.
- 0.31: Slider, ChoiceSelect, ConfirmDialog; actual table density and modal input/UIA isolation, cancel no mutation and restored focus.
- 0.32: bounded versioned workspace settings, atomic save/load/restart and protected invalid existing file; native owner-thread Open/Save dialogs selected and saved synthetic files, cancellation, no real personal file access.
- 0.33: independent consumer, integrated regression and isolated paired benchmark fixture.

## Native suite

`test.ps1`: exit 0; 112/112 Kova release unit tests, all binaries built. Native GPU, image, multiwindow, text cache, 10 exact pixel equivalence cases, injected target recreation/lifecycle, frame scheduling, wrap, UIA queue, text input codecs and style QA passed. Primitive QA: actual client ARGB red 128, green inside clip and black outside; affine nested translation/scale sample blue and image cropped alpha green 128. Invalid geometry/alpha source, clip/transform depth, scope unwind and recovery; invalid file dialog parameters rejected without opening UI. No software production fallback.

The private WindowStation creation failed Win32 5; live native clipboard/IME not proven and no interactive clipboard was accessed. Process-local transport and pure clipboard codecs passed.

## Integrated workbench

Actual GUI for toolkit layout/resize/capture, eleven tabs and separate stack, 10,000 rows with 23 sampled UIA descendants and selected row maintained during scroll, dropdown/slider, modal provider isolation, and synthetic workspace open/save/cancel/restart/refusal. 45.641 MiB total working set, 68.930 MiB private commit, CPU 0.0% sampled for 3.003s in table test. 46.430 MiB total working set in separate layout test, not directly comparable. All per-scenario JSON evidence in [0.33.0-toolkit](benchmarks/0.33.0-toolkit/).

## Matched comparison

[TAURI-COMPARISON.md](TAURI-COMPARISON.md): independent release fixtures, 3 pairs per scenario, same 900×600 client px (600×400 DIP), 10k list exactly 12 visible. KovaUI 16.234 MiB vs Tauri 78.289 MiB private resident (79.3% less); startup reporting 159 vs 501 ms; dedicated VRAM 17.887 vs 24.137 MiB; 1 vs 7 attributable processes. Empty 13.82 vs 74.438 MiB private resident. No claim for full Anvil/workload, active FPS or complete functionality parity. See raw [benchmark](benchmarks/0.33.0-compare/).

## Scope decision

**Foundation 2D Windows:** core hardware drawing, compositing/geometry, text, image, clipping, resource lifetime/recovery, event-driven scheduling, input and window routing are implemented within stated bounds. **Windows application toolkit:** basic app-shell, layout, core widgets/editor, tabs/popups, virtual rows, forms/modal, file picker and workspace save/load are implemented and testable as a local technical preview. It is suitable to build a representative pilot; not a claim of API/ABI freeze, production certification or complete UIA patterns. Advanced Unicode/IME, accessibility, token/range security, crash recovery, dynamic docking/reorder and performance under active matched workloads remain future steps.

## Integrated regression result

All five native workbench scenarios passed (layout, tab stacks, virtual table, forms/modal, native dialogs/workspace); plus batch/single replacement, global search, rich local clipboard, global format, vertical drag/autoscroll, virtual viewport, cross-document, persistence and full 1 MiB document. Gallery/widgets/editor/canvas, independent windows, multiline/wrapped, UIA text automation and rich editor all passed. Consumer package rebuilt and executed exit 0 with public affine/graphics, TrackLayout, TabDeck/PopupMenu, VirtualTable, WorkspaceState and prior document/canvas APIs. Native dialog test waits for its own file-name control and verifies fixture text before click; no personal content accessed.

## 240-second stability soak and review correction

Actual 240.074s, 2,133 completed cycles, 339 target creations, 266 explicit GPU target resets, 213 trims, 0 unexpected target losses. All collected resource invariants held and all tracked resources were zero after session close. Lazy commit profile: early/late private commit mean 31.0508 / 31.3164 MiB, resident mean 42.434 / 42.5769 MiB; GDI count 9 throughout, handles 836 → 832. No unbounded growth observed in this test, not proof of absence of leaks.

Initial older QA wrapper threw "Incomplete soak" solely because it demanded at least 215 samples; real event-driven logger emitted 213 with maximum actual interval 1,214ms and 119 process samples. Executable had already completed/exit 0. The corrected validator checks monotonic cycles/time and max 2,000ms resource telemetry gap instead of an arbitrary count, plus all unchanged lifecycle invariants, duration/cleanup and process coverage. Replay of original raw passed; a synthetic missing segment 50–57 sec was correctly rejected (7,945ms gap). No second run or invented samples. [Raw resources](benchmarks/0.33.0-toolkit/soak/resources.csv), [process](benchmarks/0.33.0-toolkit/soak/process.csv), [review summary](benchmarks/0.33.0-toolkit/soak/summary.json).
