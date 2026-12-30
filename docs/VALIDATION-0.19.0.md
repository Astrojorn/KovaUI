# KovaUI 0.19.0 validation

Windows 11 x64, AstroPC26, Ryzen 7 5700X (16 logical processors), 16 GiB RAM, Radeon RX 9060 XT, 144 DPI GUI. Kova 0.3.3 (28519f4115b5), LLVM-MinGW Clang 23. Hardware Direct2D/DirectWrite; no WebView or added dependency.

- 75 Kova model tests passed, zero failed (six new: mixed reverse Unicode selection, combined masks, invalid/empty/no-op preserving redo, structural/format history interleaving and cached summaries, full 1 MiB compact history, three-state widget). Native GPU/image/window/cache smoke, ten exact pixel cases, injected recovery, scheduler, wrap, action queue, Unicode input codec, styled geometry and VisualStep passed. Private clipboard station denied (Win32 5); live clipboard and IME unverified and interactive clipboard untouched.
- Independent real Windows UIA `qa/global-format-interaction.ps1` in both allocator modes: reverse selection across four blocks including an empty block, initial genuine Indeterminate state for all three attributes, mixed->on property notification, style-only TextChanged (7 observed) and old same-text range retaining updated attributes. Bold/italic/underline applied globally, reverse direction restored on undo/redo, unselected attributes preserved, exact saved KUIDOC1 bytes and reload validated. Separator-only range disables style controls. Five toggle property events observed by subscribed bold control. Toolbar and Ctrl+B/I/U use same formatting path; test uses accessible control invocation, does not inject physical modifier keys.
- 1 MiB/256-block actual GUI: Select all, mixed->bold, one 393216-byte undo entry, undo/redo with selection retained, last active UIA attribute changed correctly, all 256 block style maps saved exactly, restart first block style restored. GUI action-to-title observation includes posted invocation, processing, rendering and polling (not just model time).

| Mode | Whole format GUI ms | Undo ms | Redo ms | Idle resident MiB | Idle private commit MiB | Total CPU, 5 s idle |
|---|---:|---:|---:|---:|---:|---:|
| Default | 52 | 51 | 48 | 51.395 | 68.809 | 0% |
| Lazy commit | 38 | 37 | 46 | 51.512 | 44.695 | 0% |

One sample per mode after save with full selected document and retained 384 KiB style history. Private commit reduced by 24.114 MiB (~35.0%) with virtually unchanged resident memory; process-local MIMALLOC_EAGER_COMMIT=0, no system change. WorkingSet64 (resident) vs PrivateMemorySize64 (private commit). CPU normalized by logical processor count. Short 0% sample is not a zero-CPU guarantee.

Separate 1 MiB prior GUI interaction after restart (empty history): default 50.453 MiB resident / 67.559 MiB private commit, lazy 50.379 / 41.086 MiB, 0% CPU in each 5 s sample. Seven visible navigator rows at top/bottom and 27 UIA descendants including Select all. Search/local edit, history and streaming save/restart passed. v0.18 matched default sample was 50.363 / 65.383 MiB; small single-sample differences are not generalized performance conclusions.

## Model format profile

Three fresh `document_profile.exe --format` runs over synthetic 1 MiB plain document, one apply-all-mask-7/undo/redo with exact before/after byte equality and canonical decode verified; 1000 identical complete-range summary queries. Times in milliseconds.

| Run | Format | Undo | Redo | 1000 summaries |
|---|---:|---:|---:|---:|
| 1 | 6.562 | 5.193 | 3.481 | 0.456 |
| 2 | 5.429 | 5.251 | 3.000 | 0.482 |
| 3 | 5.798 | 5.867 | 6.281 | 0.710 |
| Median | 5.798 | 5.251 | 3.481 | 0.482 |

Retained style undo payload 393216 bytes (384 KiB, three bit planes), vs 4194304 bytes (4 MiB) for an explicitly calculated hypothetical before/after full text+style snapshot of the same selected bytes: 10.67x smaller (~90.6% reduction) and within the existing 512 KiB cap. This comparison is payload accounting, not measured process RAM or a v0.18 global formatting benchmark (feature did not exist). Transient style copies and metadata/allocator overhead excluded. Cached style aggregates avoid scanning all text per complete-range query; timings for identical query repeated are workload-specific.

Existing 64 localized document edits profile one run: explicit full-serialization reference 87.117 ms vs local delta 8.536 ms (~10.2x reference, not previous release), 524288 B retained/32 entries; identical encoded and reload verified, 1052428 B total and max chunk 4111 B, buffered 8.893 ms, stream 8.458 ms. Separate workload, not a format throughput claim.

Raw evidence: [format default](benchmarks/0.19.0-document/gui-format-default.json), [format lazy](benchmarks/0.19.0-document/gui-format-lazy.json), [1 MiB default](benchmarks/0.19.0-document/gui-large-default.json), [1 MiB lazy](benchmarks/0.19.0-document/gui-large-lazy.json), [vertical regression](benchmarks/0.19.0-document/gui-vertical-regression.json), [viewport regression](benchmarks/0.19.0-document/gui-viewport-regression.json), [cross regression](benchmarks/0.19.0-document/gui-cross-regression.json), [format 1](benchmarks/0.19.0-document/format-1.csv), [format 2](benchmarks/0.19.0-document/format-2.csv), [format 3](benchmarks/0.19.0-document/format-3.csv), [localized profile](benchmarks/0.19.0-document/profile-1.csv).

Limitations: no full-document UIA provider, no additional font attributes or rich clipboard/cut, no certified screen reader/live clipboard/IME, no claim outside tested Windows x64. Existing immutable text and history bounds retained; oldest entries may be evicted for a large new format transaction.

All previous GUI regressions passed: gallery, widgets, single-line editor, canvas, multiple windows, multiline, wrapped read-only UIA, drawn text automation, rich text, document persistence/guards, cross-selection, continuous viewport and vertical/captured autoscroll. External consumer compiled and exited successfully exercising public format masks, aggregate and directed history, in addition to vertical and canvas APIs. No remote publication.
