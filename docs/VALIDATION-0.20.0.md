# KovaUI 0.20.0 validation

Windows 11 x64, AstroPC26, Ryzen 7 5700X (16 logical processors), 16 GiB RAM, Radeon RX 9060 XT, 144 DPI GUI. Kova 0.3.3 (28519f4115b5), LLVM-MinGW Clang 23. Hardware Direct2D/DirectWrite; no browser engine, extra framework dependency or elevated runtime.

- Model: 82 Kova tests passed, zero failed (seven new tests for reverse styled/Unicode extraction, structural preservation, local copy/cut/paste undo, normalized external text, refusing overflow without overwriting clipboard, full 1 MiB copy but bounded unundoable operations rejected, and empty/separator-only fragment codec). Hardware GPU/image/window/cache smoke, ten exact pixel cases, injected recovery, scheduler, wrap, action queue, existing input/styled layout and VisualStep QA passed.
- Pure native codec: 64 KiB LF and maximum 1049599 UTF-8 bytes roundtrip via CRLF/UTF-16 conversion, framed rich data, malformed/oversize/truncated envelope rejection, invalid surrogate and existing legacy codec cases pass. Memory buffers only: no clipboard opening. Actual custom-format plus CF_UNICODETEXT private-station roundtrip is implemented in isolated QA but Windows returned Win32 5 on CreateWindowStation; test explicitly skipped before any actual clipboard access. Live Windows clipboard interoperability and IME are **not verified**. No user's clipboard was accessed or modified.
- Real Windows/UIA `qa/rich-clipboard-interaction.ps1` launches document.exe with explicit `--clipboard-local`. Both modes passed: reverse copy with internal LF and empty block; cut, paste, structural identity revocation; exact styles and bytes restored through undo/redo/save; separator-only cut/paste. Actual toolbar command path is the same as Ctrl+C/X/V; tests invoke controls without injecting global modifiers. 64 KiB/16-block styled cut/paste restored original canonical KUIDOC1 bytes and survived undo/redo; two structural history entries retained 262144 bytes. Full 1 MiB/256-block copy succeeds; attempts to cut or replace with pasted full fragment reject undo-over-budget, leaving source file hash and document/selection/history unchanged. This is an actual local GUI transport test, not a claim of native Windows clipboard success.

| Scenario | Default | Lazy commit |
|---|---:|---:|
| 64 KiB copy GUI observation | 48 ms | 47 ms |
| 64 KiB cut | 46 ms | 47 ms |
| 64 KiB paste | 43 ms | 46 ms |
| 1 MiB copy | 47 ms | 47 ms |
| Resident memory after retained 1 MiB local fragment | 56.387 MiB | 56.422 MiB |
| Private commit | 69.223 MiB | 49.605 MiB |
| CPU, 5 second idle sample | 0% | 0% |

Single fresh process per mode; GUI timings include accessibility-posted action, processing/paint and polling, not model-only or Windows clipboard latency. Memory after retaining a full encoded fragment in local clipboard; no history retained in this final scenario. WorkingSet64 vs PrivateMemorySize64; lazy commit is process-local MIMALLOC_EAGER_COMMIT=0, not system settings. Resident difference ~0.035 MiB while private commit reduced ~19.618 MiB (28.3%). CPU normalized by logical processor count; short idle sample does not guarantee zero CPU generally.

Separate existing 1 MiB document GUI after restart (no local fragment retained): 50.469 MiB resident/65.637 MiB private commit default, 50.629/43.305 lazy, 0% observed CPU in five seconds, seven visible sidebar rows top/bottom and 30 UIA descendants (three more toolbar commands). Prior v0.19 sample default 50.453/67.559 MiB. Search, editing, doc undo/redo and streaming save/restart passed both modes.

## Model/codec profile

Three fresh `document_profile.exe --clipboard` runs with **local** transport. Full 1 MiB text copy has 1048831 logical bytes including 255 structural separators; 64 KiB rich cut/paste roundtrip exact, plus undo/redo exact. Timings milliseconds.

| Run | 1 MiB extract + encode/copy | 1 MiB read/decode | 64 KiB cut | 64 KiB paste |
|---|---:|---:|---:|---:|
| 1 | 9.706 | 35.469 | 0.493 | 3.097 |
| 2 | 9.030 | 35.198 | 0.527 | 2.301 |
| 3 | 9.792 | 39.618 | 0.484 | 2.949 |
| Median | 9.706 | 35.469 | 0.493 | 2.949 |

History payload 262144 bytes across cut/paste (not total process memory). No native clipboard I/O in profile. Existing localized-edit test separate: one run 89.224 ms explicit full-serialization reference vs 10.870 ms delta (~8.2x reference, not v0.19), 524288 B bounded history, 1052428 B encoded/4111 B max chunk, buffered 7.402 ms vs streamed 9.720 ms, exact reload.

Raw: [clipboard default](benchmarks/0.20.0-document/gui-clipboard-default.json), [clipboard lazy](benchmarks/0.20.0-document/gui-clipboard-lazy.json), [1 MiB default](benchmarks/0.20.0-document/gui-large-default.json), [1 MiB lazy](benchmarks/0.20.0-document/gui-large-lazy.json), [profile 1](benchmarks/0.20.0-document/clipboard-1.csv), [profile 2](benchmarks/0.20.0-document/clipboard-2.csv), [profile 3](benchmarks/0.20.0-document/clipboard-3.csv), [localized](benchmarks/0.20.0-document/profile-1.csv), [format regression](benchmarks/0.20.0-document/gui-format-regression.json), [vertical](benchmarks/0.20.0-document/gui-vertical-regression.json), [viewport](benchmarks/0.20.0-document/gui-viewport-regression.json), [cross](benchmarks/0.20.0-document/gui-cross-regression.json).

Limitations: bounded 4096-byte block edges and 512 KiB structural undo payload may require smaller edits/splitting first; refusing unundoable operations is intentional. Plain-only interoperability for other programs, no RTF/HTML. Native actual clipboard roundtrip not verified (see isolation blocker above); no full-document UIA, live IME/screen-reader certification, other-platform or leak claims. KUIDOC1 unchanged.

All prior GUI regressions passed: gallery, widgets, single-line editor, canvas, multiple windows, multiline, wrapped read-only UIA, drawn text automation, rich text, document persistence/guards, cross-selection, continuous viewport, vertical/captured autoscroll and global formatting. Independent consumer imported and tested rich fragment extraction and replacement in local mode, plus existing model/render APIs. No remote publication.
