# KovaUI 0.18.0 validation

Windows 11 x64, AstroPC26, Ryzen 7 5700X (16 logical processors), 16 GiB RAM, Radeon RX 9060 XT, 144 DPI GUI. Kova 0.3.3 (28519f4115b5), LLVM-MinGW Clang 23. Hardware Direct2D/DirectWrite, no browser runtime/dependency. WorkingSet64 is resident memory, PrivateMemorySize64 is private commit. CPU normalized by logical processor count.

- Kova model suite: 69 passed, zero failed (three new pure tests for signed capped speed, inactive interior, movement-only arming, endpoint blocking, release and tiny viewport clamp).
- Native QA: GPU/image/window/text cache, ten exact pixel cases, injected recovery, scheduler (per-window single-use timer provenance and cancel/minimize/close), wrap, action queue, Unicode clipboard codec and styled geometry passed. New styled VisualStep checks explicit edge vs row, sticky X through a short row, wrap, entry to last empty line, invalid styles/offsets/direction and long diagnostic title. Private clipboard station denied (Win32 5); interactive clipboard untouched, live clipboard/IME unverified.
- Real Win32/UIA test `qa/vertical-autoscroll-interaction.ps1`, 1000 synthetic blocks: actual Up/Down crosses short blocks, hard lines, soft-wrapped lines (first next-row offset 68) and empty blocks, preserving preferred x. Accessible Extend up/down triggers the same state transition as Shift+Up/Down without injecting global keyboard modifiers; tested forward and reverse selections and local pending-edit history. Source file hash unchanged. A captured pointer moved once beyond bottom and held stationary advances viewport and selection; reverse drag moves upward; release/capture cancellation/Escape/minimize/restore and top/EOF stop rearming. Each end held stable through a 350 ms observation; EOF showed zero viewport-changing ticks. Both allocator modes passed.
- 1 MiB/256-block document: seven visible navigator entries top/bottom, 26 UIA descendants (two additional accessible extension buttons), search wrap, local edit, document undo/redo, streamed save/restart pass in both modes.
- Prior 1000-block viewport and cross-block regressions are separately exercised (see raw files).

| Scenario | Resident MiB | Private commit MiB | CPU in 5 s idle | Launch ms |
|---|---:|---:|---:|---:|
| 1000 blocks, default | 47.723 | 73.375 | 0% | 206 |
| 1000 blocks, lazy commit | 47.781 | 43.633 | 0% | 212 |
| 1 MiB document, default | 50.363 | 65.383 | 0% | 254 |
| 1 MiB document, lazy commit | 50.441 | 41.012 | 0% | 296 |

One process per sample, after exercising the above cases; default vs lazy commit is process-local MIMALLOC_EAGER_COMMIT=0, not a system change. 1000-block sample reduced private commit 29.742 MiB (~40.5%), with resident memory effectively unchanged. Compared with v0.17's matched 1 MiB sample (48.730 MiB resident, 65.871 MiB private commit), new default 50.363/65.383 MiB, a single-sample difference of +1.633/-0.488 MiB. No generalized performance or leak claims.

Stationary held-drag interval: default 24 viewport-changing ticks over 1200 ms, total normalized CPU 0.08138%; lazy 24 over 1202 ms, 0.16249%. Roughly 20 changing ticks/s during this short sample (40 ms requested one-shot interval, not display FPS). Both advanced first visible block to index 29 and reversed to top in 24 ticks. Explicit cancel after 3–4 ticks, minimize after 4, no tick at EOF; timer disarmed. 0% CPU in five-second idle samples is not a zero-CPU guarantee.

Existing 1 MiB document edit/save profile (single run): full-serialization reference 89.794 ms vs local deltas 8.646 ms (~10.39x reference, not v0.17), 524288 B retained/32 entries; exact bytes and reload verified; encoded 1052428 B, max chunk 4111 B; buffered save 5.750 ms vs stream 8.390 ms. This is an existing model workload, not measured autoscroll throughput.

Raw: [vertical default](benchmarks/0.18.0-document/gui-vertical-default.json), [vertical lazy](benchmarks/0.18.0-document/gui-vertical-lazy.json), [1 MiB default](benchmarks/0.18.0-document/gui-large-default.json), [1 MiB lazy](benchmarks/0.18.0-document/gui-large-lazy.json), [viewport regression](benchmarks/0.18.0-document/gui-viewport-regression.json), [cross regression](benchmarks/0.18.0-document/gui-cross-regression.json), [profile](benchmarks/0.18.0-document/profile-1.csv).

Limits: global vertical position uses existing DirectWrite wrap insertion affinity, not full bidi visual affinity; modifier-equivalent accessible controls tested, not global live Shift injection. Active-block-only UIA, global rich formatting not implemented, no live clipboard/IME/screen reader certification. No continuous timer when idle. Bounds and KUIDOC1 remain unchanged.

All prior GUI regressions passed: gallery, widgets, single-line editor, canvas, multiple windows, multiline, wrapped read-only UIA, drawn text automation, rich text, document persistence/guards, continuous viewport and cross-block range editing. Independent consumer compiled and executed the public committed-document vertical API and drag policy alongside its existing canvas checks. No remote publication.
