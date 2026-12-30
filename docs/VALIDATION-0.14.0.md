# KovaUI 0.14.0 validation

Windows 11 x64, Ryzen 7 5700X, Radeon RX 9060 XT, 144 DPI, Kova 0.3.3 and Clang 23. 2026-12-30.

- 52/52 Kova tests, including full 1 MiB / 256-block encode/decode, overflow, malformed/canonical format, grapheme-safe styles, local replacement and preserved neighbors: pass.
- Release build; hardware GPU, image, window, text cache, ten pixel equivalence cases (zero differing bytes), recovery, scheduling, native wrap/styled layout, action queue and input codec: pass. Optional private clipboard test skipped because Win32 access denied; interactive clipboard not touched.
- Actual document GUI and independent UIA: Unicode, style, block navigation, old block range rejection, file save and reopen, dirty load confirmation, invalid load rollback, same file restores after process restart, private path field, overwrite confirmation and close: pass. Only synthetic files in ignored dist QA directory.
- Synthetic two-block fixture encoded to 40 bytes. Fresh GUI opened in 370 ms; 3.006 seconds idle, normalized CPU 0%, working set 45.168 MiB, private commit 66.199 MiB. One short sample, not a general performance claim. [Raw sample](benchmarks/0.14.0-document/gui.json).

Run qa/document-interaction.ps1 with -Exe dist/v0.14.0/document.exe. Large storage is segmented: each active TextEdit is still limited to 4096 bytes, history per editor instance, no continuous cross-block selection or full-document layout/UIA. Actual rich interchange outside KUIDOC1, live IME/clipboard, screen reader certification, and other-platform validation remain outside scope.
