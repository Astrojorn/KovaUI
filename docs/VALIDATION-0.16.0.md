# KovaUI 0.16.0 validation

Windows 11 x64 on AstroPC26; AMD Ryzen 7 5700X, 16 GiB RAM, Radeon RX 9060 XT; existing Kova 0.3.3 (28519f4115b5) and LLVM-MinGW Clang 23. Hardware Direct2D/DirectWrite; no browser runtime. Process samples use Windows WorkingSet64 (resident) and PrivateMemorySize64 (private commit), CPU delta normalized by logical processor count.

- Kova unit tests: 61 passed, zero failed, including six new tests for global positions/Unicode, cross-range style and undo/redo, combining-mark joins, failure atomicity, history limit, full-size split and maximum block count.
- Hardware and native QA: GPU/image/window/text cache, ten exact pixel equivalence cases, recovery injection, scheduler, wrapped geometry, accessibility action queue, normalized clipboard codec and styled layout passed. Private clipboard station denied (Win32 5); interactive clipboard untouched, live copy/paste and IME unverified.
- Independent UIA client `qa/cross-document-interaction.ps1` validated real WM_KEYDOWN Left/Right across blocks, the same selection-extension transition through accessible controls (not injected Shift/Ctrl keyboard state), local projected selection and sidebar markers, revoked old block range, typed replacement with unaffected styles, document undo/redo, Backspace merge, Split button, backward selection deletion and persisted restart. Both allocator modes passed. Small synthetic fixture saved 35 bytes.
- The existing 1 MiB/256-block GUI scenario passed in both modes: 7 visible navigator entries at the top/bottom and 24 UIA descendants, wrapping search, local edit, doc undo/redo, streamed save/restart. It exercises local edit at scale; the 1 MiB structural split itself is tested in the model suite.

| Scenario | Working set MiB | Private commit MiB | Total CPU in idle sample | Launch window ms |
|---|---:|---:|---:|---:|
| Small cross-selection, default | 45.098 | 66.473 | 0% | 312 |
| Small cross-selection, lazy commit | 45.062 | 35.535 | 0% | 569 |
| 1 MiB, default | 48.438 | 65.676 | 0.03899% | 375 |
| 1 MiB, lazy commit | 50.145 | 40.855 | 0% | 590 |

Each idle sample about five seconds, one fresh process per scenario, after restart (empty history); no claim of zero CPU under all conditions, or reduced resident RAM from the allocator profile. Low commit means process-local MIMALLOC_EAGER_COMMIT=0, not a system change. The large sample reduced private commit by 24.821 MiB, about 37.8%, with slightly higher measured resident set.

Existing document profile (one run): 64 edits on a 1 MiB document, explicit full-snapshot serialization reference 85.674 ms vs localized history 8.952 ms (~9.57x relative to that reference, not v0.15). Retained payload 524288 B, 32 entries; exact output / reload match, buffered save 6.312 ms vs streaming 8.498 ms; total encoded 1052428 B, largest serialized chunk 4111 B. These are local-edit, not cross-range throughput, data. Structural list resizing copies unaffected blocks and is bounded rather than constant time.

Raw evidence: [small default](benchmarks/0.16.0-document/gui-cross-default.json), [small lazy](benchmarks/0.16.0-document/gui-cross-lazy.json), [large default](benchmarks/0.16.0-document/gui-large-default.json), [large lazy](benchmarks/0.16.0-document/gui-large-lazy.json), [profile](benchmarks/0.16.0-document/profile-1.csv).

Limitations: active-block-only rendering/UIA, cross-selection copy/paste limited to codec, no cross-block mouse-drag/rich formatting/Ctrl+X/live IME, no automatic split of too-large merged result, no platform claims beyond Windows tested.

All previous GUI regressions also passed: gallery, widgets, single-line editor, canvas, multiple windows, multiline, wrapped read-only UIA, drawn text automation, rich text, document persistence/guards. Independent consumer compiled and exited successfully. No remote publication.
