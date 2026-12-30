# KovaUI 0.13.0 validation - Windows x64 preview

Date: 2026-12-30. Windows 11 x64, Ryzen 7 5700X (16 logical processors), Radeon RX 9060 XT, 144 DPI, Kova 0.3.3 (28519f4115b5), LLVM-MinGW Clang 23. No elevated application runtime or installation.

## Acceptance

- C17 syntax check with -Wall -Wextra, Kova check and release build: pass. 48/48 Kova tests (42 prior plus 6 word editing, style/history, combining and reverse/all-selection replacement tests).
- Hardware GPU, image, window, text-cache smoke: pass. Ten text pixel-equivalence cases: zero differing bytes. Hardware recovery: 5 creations, one injected loss, 3 resize skips, one resize, one minimized release, one trim. Frame scheduling replacement/cancel/minimize/close: pass. Native wrap and prior accessibility queue QA: pass.
- Native styled DirectWrite: at size 15 DIP the same word alpha measured 36.20 DIP plain, 38.74 DIP bold; real hardware draw/end-frame and styled hit test passed. Invalid map length and split surrogate/style rejected.
- Native pure input codec: CRLF/CR normalization, Unicode surrogate-pair conversion, 4096 LF byte roundtrip through 8192 UTF-16 CRLF units, invalid UTF-8/UTF-16, missing terminator and insufficient destination rejection: pass. The optional real isolated clipboard test attempted to create a new window station but Windows denied CreateWindowStation (Win32 5), exit 77. No interactive clipboard was opened, read, changed or elevated. Do not claim live clipboard/IME verification.
- Previous gallery, widgets, single-line editor, canvas, multi-window UIA/menu, 0.10 ValuePattern, 0.11 read-only TextPattern and 0.12 geometry/selection/scroll/events GUI tests all passed. External consumer built and exited 0. The last Ctrl+A style-inheritance fix was covered by the new unit test and final rebuild/paired rich GUI QA.
- Independent rich UIA GUI: Unicode WM_UNICHAR supplementary scalar accepted and surrogate rejected, word range navigation and trailing separator, bold/italic/underline and mixed attribute, style-run range expansion, retained document range identity on style-only change, undo/redo, style-aware physical bounds and point hit, typing style, private field with no TextPattern, six native text-change notifications, normal close: pass in both final configurations.

## Process and geometry sample

Fresh process, identical synthetic document ending in a supplementary rocket glyph, same input/UIA sequence, five seconds idle. One final run per profile; working set is resident process memory including shared pages, private commitment is committed virtual memory, not physical RAM. CPU normalized over 16 logical processors.

| Profile | Window/title | Idle CPU | Working set | Private commitment | Alpha plain/bold width |
|---|---:|---:|---:|---:|---:|
| Default | 341 ms | 0.000% | 45.438 MiB | 65.582 MiB | 54 / 58 physical px |
| Process-only MIMALLOC_EAGER_COMMIT=0 | 228 ms | 0.000% | 45.492 MiB | 34.367 MiB | 54 / 58 physical px |

Private commitment was 31.215 MiB lower (~47.6%) with low-commit profile; resident memory nearly unchanged. Startup differences of one short pair are not statistically meaningful. These are idle samples, not a leak-proof stability result. Raw [final default](benchmarks/0.13.0-editor/final-default.json), [final lazy](benchmarks/0.13.0-editor/final-lazy-commit.json); [pre-final default](benchmarks/0.13.0-editor/default.json), [pre-final lazy](benchmarks/0.13.0-editor/lazy-commit.json) were collected before the last select-all style fix.

## Reproduce

Run `./test.ps1` with KOVA_EXE/KOVA_CLANG_BIN configured. The private-station clipboard QA may report skip 77 on a non-privileged process; pure codec QA always runs, and the interactive clipboard must never be used by that test. GUI QA: `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\qa\rich-interaction.ps1 -Exe .\dist\v0.13.0\multiline.exe`. For low-commit comparison set MIMALLOC_EAGER_COMMIT=0 in the child test shell only.

## Limits

Rich text is bounded to 4096 UTF-8 bytes and basic bold/italic/underline flags; no rich clipboard interchange, RTF/HTML, persistence, links, images or large document model. Word policy is Unicode property/grapheme based, not dictionary/locale segmentation. UIA supports Word/Format and three attributes, not FindAttribute/visual Line units or full conformance. Live installed IME and actual interactive clipboard remained untested; screen reader behavior, other platforms and app migration are outside scope.
