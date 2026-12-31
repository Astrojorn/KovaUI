# Validation 0.34.0 — feedback from real pilot applications

Windows 11 x64, Ryzen 7 5700X, Radeon RX 9060 XT, 144 DPI; Kova 0.3.3, LLVM-MinGW Clang 23. Local checkpoint of KovaUI. No modifications to original Órbita release or Anvil Space.

- test.ps1 / build.ps1 exit 0, 113/113 Kova model tests. Native GPU, image, multiwindow, cached labels, ten exact text pixel comparisons, recovery, scheduler, wrapped and styled text, UIA action queue, clipboard codecs and drawing primitives pass.
- Host QA: invalid/wrong-thread/layered HWND denied, no own window creation concurrently, input/timers/menu/clipboard rejected in borrowed mode, host WndProc and title preserved; drawing, resize, injected target loss/recreate, five reopen cycles, destroyed HWND detection and owned session after detach pass.
- Label pixel regression (144 DPI): actual title "ação gyp", reference 22 px / old clipped 11 px / centered 22 px for light and dark. Dark full/old/fixed ink pixels 748/333/748, light 652/292/652. Pure geometry 32/36/40/48 DIP for both themes.
- GUI widget regression passed keyboard, focus wrap/skip, counter/reset, toggle, checkbox, theme, disabled click, resize and close. Toolkit form GUI passed dropdown, slider step/capture, modal isolation, cancel/Escape, explicit reset and focus restoration.
- Private WindowStation not available Win32 5; interactive clipboard untouched. Live IME still not certified.
- No matched performance test of v0.34; the previous v0.33 experiments remain historical. See [pilot findings](UPSTREAM-PILOTS.md) for observed memory and remaining optimization hypotheses.
