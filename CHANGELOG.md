# Changelog

## 0.3.0 — Native text editing

- Single-line grapheme-aware TextEdit model, selection, caret, bounded undo/redo.
- DirectWrite hit tests/selection and horizontal scroll, UTF-16 surrogate handling.
- Text field focus and keyboard editing events, explicit Unicode clipboard bridge.
- Experimental IMM32 preedit/result and candidate positioning (live IME/clipboard validation pending).
- 23 unit tests and GUI/editor + gallery regressions; previous artifacts preserved.

## 0.2.0 — Components and layout

- Automatic fixed/weighted rows and columns with bounded overflow.
- Labels, panels, buttons, checkbox, switch, divider and progress indicator in Kova.
- Customizable dark/light themes, focus identity, Tab/Shift+Tab traversal and Enter/Space actions.
- Real widget gallery and independent consumer; 13 unit tests, GPU smoke and interaction QA.
- Versioned build output preserves the v0.1.0 executable.

## 0.1.0 — Technical preview

- Native Win32 / hardware Direct2D backend and DirectWrite text.
- Kova geometry, click/keyboard/wheel events and fixed-height list virtualization.
- On-demand rendering, UTF-8 labels, DPI coordinates and native resource cleanup.
- Windows x64 gallery with 10,000 items, unit tests and GPU + interaction QA.
- Public API is experimental; no WebView and no non-Windows support claimed.
