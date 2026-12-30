# KovaUI 0.10.0 validation - Windows x64 preview

Date: 2026-12-30. AstroPC26, Windows 11 x64, Ryzen 7 5700X (16 logical processors), Radeon RX 9060 XT, 144 DPI, Kova 0.3.3 (28519f4115b5), LLVM-MinGW Clang 23. No installation or elevated application runtime.

## Acceptance

- C17 syntax with -Wall -Wextra: pass; Kova check: pass; release build: pass.
- Kova tests: 39/39 (35 previous + 4 multiline). Code paths cover CRLF/CR, LF and tabs, grapheme-safe vertical navigation/selection across short and empty lines, Home/End, joining lines, undo/redo, Enter and bounded insert.
- Hardware GPU, image, window and text-cache smoke: pass. Ten offscreen text-equivalence cases: zero differing bytes. Recovery QA: 5 target creations, one injected loss, 3 redundant resize skips, one resize, one minimized release, one trim. Frame scheduler replacement/cancellation/minimize/close: pass.
- Existing real GUI gallery, widgets, single-line editor, canvas and independent two-window UIA/menu client: pass. External package consumer built and exited 0.
- New GUI test: actual WM_CHAR and surrogate pair, line breaks, combining grapheme deletion, Home/End and Up/Down, mouse wheel and hit testing at two lines, resize, UIA focus and Undo, actual Unicode and LF values through a separate .NET UIA client, SetValue rejected, unshared field lacks ValuePattern, revoked value unavailable or empty from old client provider, re-enable and close/stale provider: pass. Both allocator profiles passed the same sequence. No real clipboard or IME used.
- During initial GUI QA, the document had zero height at 144 DPI due to fixed rows. Increased the initial outer size and used actual layout bounds; reruns passed.

## Editor process sample

Fresh process, same 26-line synthetic document and same GUI/UIA actions followed by 5 seconds of idle. One run per configuration; private commit is committed virtual memory, not physical RAM. Working set is process-resident memory including shared pages. CPU normalized to all 16 logical processors.

| Profile | Startup to window/title | Idle CPU | Working set | Private commit | Scroll offset |
|---|---:|---:|---:|---:|---:|
| Default | 247 ms | 0.000% | 45.277 MiB | 66.859 MiB | 368 DIP |
| Process-only MIMALLOC_EAGER_COMMIT=0 | 255 ms | 0.000% | 45.305 MiB | 35.582 MiB | 368 DIP |

Private commit decreased 31.277 MiB (~46.8%) in this pair; working set essentially unchanged. This is not a physical RAM reduction or a general benchmark. The previous low-commit launcher remains opt-in. Samples: [default](benchmarks/0.10.0-editor/default.json), [lazy commit](benchmarks/0.10.0-editor/lazy-commit.json).

## Reproduce

`./test.ps1` (set KOVA_EXE and KOVA_CLANG_BIN or provide parameters). New GUI test: `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\qa\multiline-interaction.ps1 -Exe .\dist\v0.10.0\multiline.exe`. Test uses synthetic text only, no actual clipboard contents, no network. For process-only low-commit run, set MIMALLOC_EAGER_COMMIT=0 in the test shell before launching; do not change the system environment.

## Limits

Hard line breaks only, no word wrap, visual bidi/column navigation, mouse drag selection, rich text, full UIA TextPattern, programmatic value writing, value-change notification or screen-reader validation. ValuePattern is explicitly read-only to automation even though the document is keyboard-editable; normal fields do not expose content. The new idle sample is not a stability soak and does not prove zero leaks. Windows only; no application migration.
