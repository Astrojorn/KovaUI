# KovaUI 0.12.0 validation - Windows x64 preview

Date: 2026-12-30. Windows 11 x64, Ryzen 7 5700X (16 logical processors), Radeon RX 9060 XT, 144 DPI, Kova 0.3.3 (28519f4115b5), LLVM-MinGW Clang 23. No elevated application runtime or installation.

## Acceptance

- C17 syntax check with -Wall -Wextra, Kova check, release build: pass. 42/42 Kova tests (41 prior + opt-in view and unrelated action model test).
- Hardware GPU, image, window and text-cache smoke: pass. Ten text pixel-equivalence cases: zero differing bytes. Recovery QA: 5 target creations, one injected loss, 3 redundant resize skips, one resize, one minimized release, one trim. Frame scheduling replacement/cancel/minimize/close: pass. Native wrap test: 19.95 DIP unwrapped vs 139.66 DIP wrapped at 80 DIP, hit and visual row movement passed.
- Native action queue white-box QA: UTF-16-to-UTF-8 exact endpoints over combining/emoji text, one-time dispatch and consumption, rejected incorrect current model, scroll token, 16-slot saturation, stale edit, disabled/revoked view and closed provider. Pass.
- Existing real gallery, widgets, single-line editor, canvas, independent multi-window UIA/menu, 0.10 ValuePattern and 0.11 read-only TextPattern GUI tests: pass. Independent consumer built and exited 0. A final demo guard rejects actions when the consumer opts out before the next publish; the final binary was rebuilt and reran both full automation profiles below.
- Independent UIA GUI client: exact Unicode and wrapped range rectangles, point-to-range, visible ranges, clipping horizontally and vertically, physical screen move/resize, soft reflow, selection of one grapheme, ScrollIntoView top and bottom without caret movement, rejection of stale/revoked/closed ranges, no private field TextPattern, actual TextChanged/TextSelectionChanged subscriptions. Pass in both profiles.
- Both final runs received 36 text and 38 selection events in the subscribed sequence; selecting a grapheme did not emit a text-change event. The marker in a 132-character logical line moved from 47 to 137 physical pixels relative to the editor top when outer width changed from 900 to 360 DIP. The underlying logical text remained the same.

## Process and accessibility query sample

Fresh process, same synthetic document and keyboard/UIA actions, 132-character final line, about 5 seconds idle. One run per configuration; CPU normalized across 16 logical processors. Working set is resident process memory including shared pages. Private commit is virtual committed memory, not physical RAM. Visible-range timing is one cross-process .NET/UIA call in the wrapped/narrow state, including client and provider work.

| Profile | Window/title | Idle CPU | Working set | Private commitment | Visible-range query |
|---|---:|---:|---:|---:|---:|
| Default | 317 ms | 0.000% | 46.086 MiB | 66.414 MiB | 1.20 ms |
| Process-only MIMALLOC_EAGER_COMMIT=0 | 274 ms | 0.000% | 46.230 MiB | 35.984 MiB | 1.76 ms |

Private commitment was 30.430 MiB lower (~45.8%) in this pair; working set effectively unchanged. The query samples are not a latency distribution or evidence that one allocator is faster; idle observation is not a leak proof. Raw results: [default](benchmarks/0.12.0-editor/default.json), [low commit](benchmarks/0.12.0-editor/lazy-commit.json).

## Reproduce

Run `./test.ps1` with KOVA_EXE and KOVA_CLANG_BIN configured. Interactive/full UIA: `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\qa\text-automation.ps1 -Exe .\dist\v0.12.0\multiline.exe`. Legacy read-only: `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\qa\wrapped-interaction.ps1 -Exe .\dist\v0.12.0\multiline.exe`. For the optional allocator profile set MIMALLOC_EAGER_COMMIT=0 in the child test shell only. Synthetic text only; no clipboard contents or network.

## Limits

UIA actions are asynchronous acceptance with owner-thread revalidation; consumers must route only still-permitted requests. Single selection only, no automated text replacement, no value-property change notification, rich attributes, visual Line/Word units, embedded objects or full UIA conformance. Geometry is unavailable during IME preedit, and live IME/clipboard and screen reader behavior have not been verified. No other-platform backend or app migration.
