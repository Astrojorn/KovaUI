# KovaUI 0.17.0 validation

Windows 11 x64 on AstroPC26; AMD Ryzen 7 5700X, 16 GiB RAM, Radeon RX 9060 XT; Kova 0.3.3 (28519f4115b5), LLVM-MinGW Clang 23, 144 DPI in GUI. Hardware Direct2D/DirectWrite; no browser engine or new native C ABI. WorkingSet64 is resident memory; PrivateMemorySize64 is private commit, not resident RAM. CPU delta is normalized by logical processor count.

- Kova model suite: 66 passed, zero failed (five new tests for lazy variable heights, signed scroll through unknown extents, viewport clip/80-segment cap, resize/epoch invalidation and rectangle intersections).
- Native hardware QA: GPU/image/window/text-cache smoke, ten exact pixel cases, injected recovery, frame scheduler, wrapping, action queue, Unicode clipboard codec and styled DirectWrite passed. Private isolated clipboard station denied (Win32 5); real user clipboard untouched and live clipboard/IME remain unverified.
- Real independent UIA and Win32 input QA (`qa/viewport-interaction.ps1`), 1000 synthetic blocks including a 3774-byte long block: four intersecting segments/measurements/height entries initially, five intersecting segments after direct jump to the end and six cached heights after resize. Not all 1000 layouts were created. Captured mouse down/move/up across two blocks selected their text; typing replaced the range, undo restored it. The previous active range was invalidated. Tail started offscreen; ScrollIntoView moved the viewport 2436 DIP, and bounding rectangles were confined to the active visible slice. Wheel scrolled past the active block without changing caret; the offscreen active provider disappeared and keyboard input revealed the caret again. Resizing changed active text width from 706 to 445 physical px and reset cached heights. Navigator jump to final block passed. Both allocator modes passed.
- 1 MiB document with 256 blocks passed virtual navigator, wrapping search, local edit, document undo/redo, save/restart under both allocator modes. Seven navigator rows at top/bottom and 24 UIA descendants; the separate 1000-block QA verifies document viewport counters (not just navigator counts).
- Existing cross-block QA passed; 35-byte persisted fixture, keyboard boundary navigation, range extension transitions, style preservation, undo/redo, split/merge, deletion and restart.

| Scenario | Working set MiB | Private commit MiB | Total CPU idle | Launch window ms |
|---|---:|---:|---:|---:|
| 1000-block viewport, default | 47.191 | 69.254 | 0% | 272 |
| 1000-block viewport, lazy commit | 47.066 | 39.508 | 0% | 233 |
| 1 MiB, default | 48.730 | 65.871 | 0% | 257 |
| 1 MiB, lazy commit | 50.355 | 41.086 | 0% | 253 |
| Cross-selection regression, default | 45.348 | 66.699 | 0% | 192 |

These are single-process samples of about five seconds each, at rest after interactions. Compared with v0.16's single matched 1 MiB default sample (48.438 MiB resident and 65.676 MiB private commit), the new sample is within 0.3 MiB resident and 0.2 MiB private commit; no general performance or leak conclusion from single draws. The 1000-block low-commit mode reduced measured private commit by 29.746 MiB (~43%), not a corresponding resident-memory reduction. Process-local MIMALLOC_EAGER_COMMIT=0, no system registry/environment change. 0% observed in these short idle samples, not a claim of zero CPU under load or all conditions.

Existing 1 MiB document profile (one run, not a viewport throughput benchmark): 64 edits, explicit full-snapshot serialization reference 103.042 ms vs localized delta 12.496 ms (~8.2x relative to reference, not prior release). 524288 B bounded retained history, 32 entries. Serialized output equality and reload verified; 1052428 B encoded, 4111 B largest serialization chunk. Buffered save 6.479 ms vs streaming 15.001 ms; single sample, not a storage speed guarantee.

Raw evidence: [1000 default](benchmarks/0.17.0-document/gui-viewport-default.json), [1000 lazy](benchmarks/0.17.0-document/gui-viewport-lazy.json), [1 MiB default](benchmarks/0.17.0-document/gui-large-default.json), [1 MiB lazy](benchmarks/0.17.0-document/gui-large-lazy.json), [cross regression](benchmarks/0.17.0-document/gui-cross-regression.json), [profile](benchmarks/0.17.0-document/profile-1.csv).

Limits: viewport paints at most 80 contiguous measured segments per pass, may run additional bounded measure/reveal/end passes; cached scalar heights are not cached native layouts. No global UIA provider, edge autoscroll, document-wide Up/Down, scrollbar thumb of unknown total pixel height, cross-block formatting, rich clipboard, certified screen reader/IME or platform claims beyond Windows tested.

All prior GUI regressions passed: gallery, widgets, single-line editor, canvas, multiple windows, multiline, wrapped read-only UIA, drawn text automation, rich text, document persistence/guards and cross-document range editing. Independent consumer compiled and exited successfully. No remote publication.
