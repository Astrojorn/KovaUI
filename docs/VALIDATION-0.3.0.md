# Validation — v0.3.0

Windows 11 x64, Ryzen 7 5700X (16 logical processors), Radeon RX 9060 XT, 144 DPI, Kova 0.3.3, LLVM-MinGW Clang 23. 2026-12-30. Release build and C syntax check with -Wall -Wextra passed.

- 23/23 Kova tests: all 13 from 0.2.0 plus 10 editor tests for grapheme-safe navigation/deletion, combining marks, selection, history/redo invalidation, bounds, single-line paste normalization, preedit/commit, no-op edits, field focus, shortcut routing, and navigation while composing.
- Direct2D hardware smoke open/draw/close/reopen passed.
- Independent consumer package imports TextEdit, edits state, and renders the field through DirectWrite hardware target: passed.
- Real GUI editor: WM_CHAR ASCII and combining accent, UTF-16 surrogate pair emoji, grapheme movement, Backspace/Delete, button-driven undo and redo, selection/clear, DirectWrite click hit test, resize and Escape shutdown: passed. The test uses PostMessageW, not ANSI conversion, and verifies state through byte counts/caret/range in the native window title.
- Original virtual-list and 0.2 component gallery interaction tests passed in 0.3.0. The v0.1 executable SHA-256 24ee6a0f99fa15ad220f58b2e2ca542c45889832679768f1158a19929fb83005 and v0.2 widgets executable SHA-256 1e4aaf2bfcdf52dc4b64771e78202cf707e962c65f1cfa3f1cc5cfae67b5ccf8 remain identical.
- IME: model preedit/commit tested; Windows IMM32 bridge compiled and integrated, but actual installed IME composition/candidate behavior has not been manually verified. Native clipboard read/write code compiled and is exposed only through explicit actions; no user's clipboard data was read or altered in QA. Ctrl-based navigation/history routing tested at model level. Live clipboard and modifier interoperability remain manual QA items.

## Resource samples (one run each)

| 0.3.0 workload | Window detected | CPU total (%) | Working set MiB | Private commit MiB | Executable bytes |
|---|---:|---:|---:|---:|---:|
| Editor, 10 s idle | 348 ms | 0.00976 | 42.020 | 66.230 | 237568 |
| Widgets, 10 s idle | 263 ms | 0.00000 | 41.484 | 68.977 | 189440 |
| Virtual list, 5 s idle | 238 ms | 0.00000 | 41.250 | 64.328 | 178688 |

Editor SHA-256: df8aee138223414f51e9d90324ab21159ae19659c1d37f46e35e121770798886. All outputs live in dist/v0.3.0; previous artifacts remain untouched.

CPU values reflect timer quantization and do not mean the app literally uses zero CPU. Launch measures native window discovery at 50 ms polling intervals, not first paint. This is one short idle sample per distinct workload, not a controlled framework comparison. No GPU utilization or VRAM measurement, extended stress or other-platform validation.
