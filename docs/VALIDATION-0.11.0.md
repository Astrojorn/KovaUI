# KovaUI 0.11.0 validation - Windows x64 preview

Date: 2026-12-30. Windows 11 x64, Ryzen 7 5700X (16 logical processors), Radeon RX 9060 XT, 144 DPI, Kova 0.3.3 (28519f4115b5), LLVM-MinGW Clang 23. No elevated application runtime or installation.

## Acceptance

- C17 syntax with -Wall -Wextra, Kova check and release build: pass.
- 41/41 Kova tests (39 prior plus wrap mode and document identity tests).
- Hardware GPU, image, window and text-cache smoke: pass. Ten pixel-equivalence text cases: zero differing bytes. Hardware recovery QA: 5 target creations, one injected loss, 3 redundant resize skips, one resize, one minimized release, one trim. Frame scheduling replacement/cancel/minimize/close: pass.
- New native hardware wrap test: identical logical string at font 15 DIP and width 80 DIP, content height 19.95 DIP unwrapped vs 139.66 DIP wrapped. Second visual row begins at byte 11, coordinate hit test and Up/Down round trip passed. No software fallback.
- Prior real GUI gallery, widgets, single-line editor, canvas, two-window UIA/menu and multiline 0.10 ValuePattern tests: pass. Independent consumer built and exited 0.
- New independent GUI/UIA QA: Unicode combining cluster and surrogate pair, document range and capped text, FindText/Clone/Compare/CompareEndpoints/Move/MoveEndpointByUnit/MoveEndpointByRange, enclosing element and empty children, user drag selection read via GetSelection, automation selection denied, capture cancellation, release outside field, soft-row Up/Down, resize reflow, wrap-off/restore, stale range on edit/undo/revocation/close, unshared field without TextPattern: pass in default and process-only low-commit profiles.
- Reflow: a 130-character logical line of W was unchanged; second visual row at offset 41 wide, 22 narrow (400 DIP outer width), with wrapping off the second-row click at the first-column location returned offset 0. During expanded QA a wrap-off test initially assumed horizontal scroll was at zero after dragging to the end. Explicit Home reset scroll and both reruns passed. This is not a renderer defect.

## Process sample

Fresh process, same synthetic 130-character final document and input/UIA sequence, followed by approximately 5 seconds idle. One run per configuration. CPU normalized across all 16 logical processors. Working set is resident process memory including shared pages; private commitment is not actual occupied RAM.

| Profile | Window/title | Idle CPU | Working set | Private commitment | Second visual row (wide/narrow) |
|---|---:|---:|---:|---:|---:|
| Default | 208 ms | 0.000% | 46.027 MiB | 65.434 MiB | 41 / 22 |
| Process-only MIMALLOC_EAGER_COMMIT=0 | 213 ms | 0.01952% | 45.988 MiB | 34.809 MiB | 41 / 22 |

Private commitment was 30.625 MiB lower (~46.8%) in this pair. Working set was effectively unchanged. Startup/CPU differences from one short sample are not statistically meaningful. This does not prove a physical-RAM reduction or no leaks. Raw results: [default](benchmarks/0.11.0-editor/default.json), [low commit](benchmarks/0.11.0-editor/lazy-commit.json).

## Reproduce

Run `./test.ps1` with KOVA_EXE and KOVA_CLANG_BIN configured. GUI: `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\qa\wrapped-interaction.ps1 -Exe .\dist\v0.11.0\multiline.exe`. Set MIMALLOC_EAGER_COMMIT=0 in only the child test shell for the low-commit run. Test uses synthetic text, no clipboard contents or network.

## Limits

TextPattern is a read-only range preview, not complete UIA conformance: current user selection is queryable; automation selection, geometry/visible ranges, point-to-range, range scroll and change notifications unsupported. No screen-reader certification. No live IME/clipboard verification, rich text, visual bidi navigation, dual soft-boundary caret affinity or continuous selection autoscroll. Windows only, no app migration. Prior releases and APIs remain intact.
