# Validation - v0.5.0

2026-12-30, Windows 11 x64, Ryzen 7 5700X (16 logical processors), Radeon RX 9060 XT, 144 DPI, Kova 0.3.3 / LLVM-MinGW Clang 23. Release build and C syntax-only check with -Wall -Wextra passed.

- 30/30 Kova tests. New test verifies stable-ID automation activation, disabled controls and focus-only field actions.
- Hardware and image smoke tests passed (same as v0.4.0).
- New native window smoke: eight live windows; ninth rejected; independent hardware frames and per-target bitmap caches; stale ID rejected; close and reuse slot with new ID; shared image survives first-window close; ordered closure and reopening a fresh legacy session; all passed.
- Real separate Windows UI Automation client (Windows PowerShell and .NET UIAutomationClient): discover custom fragment children, automation IDs, button name/control type and screen bounds; InvokePattern, TogglePattern/state, disabled invocation rejection, programmatic focus, independent state, native menu handles and command ID routing, secondary close/reopen, stale provider rejection and final close; all passed.
- Previous four native GUI interaction suites (virtual list, widgets, editor, canvas) and independent consumer built/tested against the v0.5.0 API; passed. This includes Unicode/surrogate text, caret navigation, editing, resize, pointer capture/drag and 10,000-card canvas with culling and bitmap drawing.
- Previous executable hashes (v0.1 gallery, v0.2 widgets, v0.3 editor, v0.4 canvas) match the historical validation documents.

## Two-window GUI, final run

| Metric | Result |
|---|---:|
| First reports for both windows | 311 ms |
| Idle sample | 10.001 s |
| Normalized process CPU | 0.00000% |
| Total resident working set | 46.488 MiB |
| Private committed memory | 65.973 MiB |
| windows.exe | 209408 bytes (204.5 KiB) |

Measured after automation actions and closing/reopening the secondary window. Both windows have independent controls and share a CPU image; hardware bitmaps belong to separate targets. CPU zero is a quantized measurement, not a guarantee. No VRAM, power, frame rate, active load or cross-framework benchmark in this run; planned for the next phase.

SHA-256 windows.exe: 1b6225c283adc972a74c92728202ae3a48cbd65cec7b6035d6c7c9d69b68f55c.

## Remaining limits

UIA is an initial interactive-widget provider, not full accessibility. Focus and toggle/enabled state are queryable; event-notification subscriptions, full text/value providers, static/virtualized content, installed screen readers and multi-monitor DPI integration are not yet tested. Native menu structure/WM_COMMAND routing tested programmatically; menu walkthrough via assistive technology not tested. Existing Clipboard/IME and hardware device-loss limitations from earlier versions remain. No non-Windows backend, full performance benchmark, Anvil Space migration or GitHub publication in this local phase.
