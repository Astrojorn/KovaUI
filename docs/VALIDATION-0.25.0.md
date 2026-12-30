# Validation 0.25.0 — integrated development cycle

30 December 2026; Windows 11 x64, Ryzen 7 5700X (16 logical), Radeon RX 9060 XT, 16 GiB RAM, 144 DPI, Kova 0.3.3 (28519f4115b5), LLVM-MinGW Clang 23. Local technical preview, no GitHub publication.

## Completed sequential checkpoints

- 0.21: bounded lossless structural history, 84/84 tests, hardware/native QA, full 1 MiB repetitive local cut/paste exact save and two undo/redo operations; over-budget literal data refused before clipboard mutation.
- 0.22: global exact model search, 87/87 unit tests (intermediate model checkpoint).
- 0.23: selectable native next/previous search, 88/88 tests, build, actual UIA directional/wrapped/cross-empty-block GUI tests.
- 0.24: exact selected match replacement, 90/90 tests, build, actual UIA single replacement/style/delete/no-op/undo tests.
- 0.25: atomic batch replacement, 94/94 tests, build and full native QA. GPU smoke, image/window/text cache, 10 text equivalence cases (zero differing bytes), recovery, scheduler, wrapping, UIA queue, codec and styled DirectWrite passed.

Private WindowStation creation denied with Win32 error 5; no real desktop clipboard read or write. Codec regression and local clipboard exact GUI pass, actual cross-process Windows clipboard and IME remain not verified. No external applications or user data modified.

## Reproducible model profile

Three fresh-process runs of `document_profile.exe --search`, synthetic 256 blocks × 4096 UTF-8 bytes (marker Y at end of each block), original exact match Y→Z, no layout, stdout CSV. Median across three runs, time in ms:

| Operation | Median | Range |
|---|---:|---:|
| Missing search (whole 1 MiB) | 5.526 | 5.509–5.729 |
| Reverse wrapped search | 5.524 | 5.301–5.565 |
| Replace all 256 matches | 22.919 | 22.843–23.393 |
| Undo | 1.866 | 1.819–1.879 |
| Redo | 1.723 | 1.717–1.762 |

66 KiB (67,584 bytes) retained for the batch (one entry), vs a theoretical full raw text+styles before/after snapshot of 4,194,304 bytes (~62.1x smaller). That is internal payload, not actual RAM reduction nor benchmark against an earlier app. Exact original/edited encoded bytes checked after undo/redo. Repetitive fixture compresses well; incompressible history can be refused by design. See three raw [profile 1](benchmarks/0.25.0-document/search-profile-1.csv), [profile 2](benchmarks/0.25.0-document/search-profile-2.csv), [profile 3](benchmarks/0.25.0-document/search-profile-3.csv).

Existing 1 MiB, 64 edit profile: 80.645ms hypothetical full serialization, 8.177ms actual local delta, 524288-byte cap with 32 entries; streaming save 8.542ms vs buffered 5.924ms on this run, bounded largest chunk 4111 bytes, exact file equality. [Raw](benchmarks/0.25.0-document/document-profile.csv).

## Real GUI and process measurements

- Batch GUI: 48ms default / 49ms lazy profile for three matches including UIA invocation/polling. Exact persistent bytes, one undo/redo, cross-block styles, no-match and match-cap atomic refusal.
- Single replace: 43ms first action including polling, stale/collapsed refusal, repeated within same block, cross-block styles, delete, same-text no-op, save and undo/redo.
- Find: 59ms first action including polling, F3, same block next, backward, wrap, across empty block, missing and source unchanged.
- Rich clipboard local: full repetitive 1 MiB cut/paste 46/94ms including GUI polling; combined history 66,564 bytes, exact hash after two undo/redo operations. 64 KiB copy/cut/paste 47/44/45ms. Idle 5.002s CPU measured 0% of total, resident 54.43 MiB, private commit 46.914 MiB after full local clipboard/history operations.
- Existing global formatting: 384 KiB history, UIA events and exact save/restart; 51ms apply including polling. Vertical/edge-autoscroll, continuous viewport (1,000 blocks), cross-document edit, persistence and navigation all passed.
- Existing 1 MiB GUI after restart: initial and final sidebar 7 visible, 34 UIA descendants, 50.605 MiB total resident, 65.855 MiB private commit, CPU 0% in 5.001s sample. Local edit, search wrap, streaming save/undo/redo verified.

Raw reports in [benchmarks/0.25.0-document](benchmarks/0.25.0-document/). Do not equate GUI latency with display FPS, payload with physical memory or 0% sampled CPU with zero processing.

Final integrated regression: all ten document GUI scenarios (including local clipboard, global format, vertical, viewport, cross-document, persistence, whole-size, search, single and batch replacement), lazy batch replay, gallery/widgets/editor/canvas, multi-window, multiline, wrapped, TextPattern automation and rich style GUI regressions passed. Independent consumer rebuilt from separate package and exercised public search, selected and bulk replacement with native frame rendering; exit 0. `test.ps1` exit 0 after explicit clipboard isolation skip. No live system clipboard access. All validation reported on Windows x64 only.
