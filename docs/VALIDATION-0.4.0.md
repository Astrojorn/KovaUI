# Validation — v0.4.0

2026-12-30, Windows 11 x64, Ryzen 7 5700X (16 logical processors), Radeon RX 9060 XT, 144 DPI, Kova 0.3.3 / LLVM-MinGW Clang 23. Release build and C syntax-only check with -Wall -Wextra passed.

- 29/29 Kova tests (23 previous, 6 canvas). New tests cover anchored camera transform/zoom bounds, hit test and culling, drag/resize and lower bound, pan/capture cancel, 10,000 cards, and selected-card priority during overlap.
- Hardware Direct2D smoke open/draw/close/reopen passed.
- Native image smoke: valid premultiplied RGBA and WIC PNG decode, invalid input and dimension rejection, two successful image submissions, explicit release, 16-image limit, close/reopen cleanup and stale-handle rejection: passed. Live device removal/target reset not forced; recovery implemented but not tested.
- Independent consumer package uses Canvas, image handle, culling and hardware draw: passed.
- Canvas real-window QA: selection, drag, resize overlapping neighbor, panning, scroll zoom, Home, culling/bitmap draws, 20 successive pan updates and Escape exit: passed. The first QA uncovered overlapping card resize selection; corrected selected-first hit and selected-last draw, added regression test.
- Previous virtual-list, components and editor GUI regression scripts all passed against 0.4.0. The v0.3 live clipboard/IME caveats remain.
- Previous release executables preserved and SHA-256 verified (v0.1 gallery 24ee6a0f99fa15ad220f58b2e2ca542c45889832679768f1158a19929fb83005; v0.2 widgets 1e4aaf2bfcdf52dc4b64771e78202cf707e962c65f1cfa3f1cc5cfae67b5ccf8; v0.3 editor df8aee138223414f51e9d90324ab21159ae19659c1d37f46e35e121770798886).

## 10,000-card canvas

| Metric | Single test result |
|---|---:|
| Total cards | 10,000 |
| Visible cards in final QA viewport | 20 |
| Successful bitmap draws | 4 |
| First title report after launch | 235 ms |
| 20 pan events, median title detection | 12.90 ms |
| Maximum title detection | 24.24 ms |
| Foreground idle 10.008 s, CPU total | 0.00000% |
| Total resident working set | 43.715 MiB |
| Private commit | 70.094 MiB |
| Canvas executable | 204800 bytes (200 KiB) |

Pan detection is measured from injected Win32 input to observing new window title after application frame submission, using 10 ms polling. It is neither display latency, frame time nor FPS. CPU zero is the reported timer resolution, not proof of no CPU cost. There was no full-system or cross-framework benchmark.

A separate idle run sampled the newly launched canvas PID through Argus 0.10.1 (three one-second-spaced samples after startup): 17.6 MiB private resident RAM, 43.4 MiB total resident working set, 65.0 MiB commit, 19.3 MiB dedicated GPU memory and 2.8 MiB shared GPU memory at each sample; 0.0% reported CPU/GPU utilization. This is a different window geometry and run from the GUI QA; not an active pan GPU benchmark. Only the canvas PID metrics were queried.

Canvas SHA-256: f1b8d66614e2265ae4e8cfc1c26f63e8787bb5cbbeF9e34c4dd65f6c54fcb6a7 (case-insensitive). Prior artifacts untouched. No other-platform, 4K/120 Hz FPS, sustained memory growth, real device-loss or decoder fuzz validation.
