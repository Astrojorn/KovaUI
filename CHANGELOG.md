# Changelog

## Unreleased

- KUI-35: native Slider RangeValue control, integer quantization, keyboard/pointer/cancel, typed guarded owner-thread action; no fabricated Invoke/Value. 3/3 focused model tests, two native hidden provider/wire fixtures, toolkit release build. [Contract](docs/RANGE-SLIDER.md).

- KUI-34: TransientNotice one-shot lifetime without periodic idle polling; check and 1/1 focused model test. docs/TRANSIENT-NOTICE.md.

- KUI-29: reusable ActionIdSequence for non-recycled dynamic semantic row IDs and stale-event rejection; 2/2 focused model/UI dispatch tests. See docs/ACTION-ID-SEQUENCE.md.

- Development checkpoint KUI-28 6e17749, source version 0.36.0: Kova check + C17 native compile and two hidden owned-window focal cursor tests. No new model tests executed; prior KUI-27 3/3 focal and KUI-22 155/155 full not repeated. [Validation](docs/VALIDATION-UNRELEASED.md) and [panel](painel-tecnico/index.html); no new release or performance claim.

- Native opt-in `window_cursor_shape` in owned HWND, ten standard shared cursor shapes and client WM_SETCURSOR, invalid/borrowed/drawing refusal, per-window state/reset. No global hooks, movement or focus transfer. [Contract](docs/CURSOR-SHAPE.md).

- Opt-in `OverlayScope`: finite centered/anchored geometry, active registry/accessibility exclusion, confined keyboard focus, press/release guard, dismiss request and return focus. One layer per Ui; host commits, native Window/Dialog provider and stack support not implied. [Contract](docs/OVERLAY-SCOPE.md).

- Native consumer-painted UIA Menu/MenuItem, actual Invoke or ExpandCollapse only when appropriate, session-bound runtime identity/typed requests/focus and stale dismissal revocation. [Contract](docs/MENU-ACCESSIBILITY.md).

- Native consumer-painted UIA List/ListItem with Selection/SelectionItem, empty/single/multi selection, immutable replace/add/remove actions, actual fragment hierarchy and shared 128-node budget. [Contract](docs/canvas-selection-accessibility.md).

- Actual opt-in rich UI Automation geometry snapshot from real DWrite spans/paragraphs, UTF8/UTF16 mapped caret/rect/hit, clipping/scroll, visible ranges and current-layout revision-bound actions. Text-only fallback on unsupported geometry; no fake format attrs. External visible UIA client and Narrator still pending. [Contract](docs/RICH-ACCESS-GEOMETRY.md).

- Explicit `Ui.blur()` and genuine consumer-painted UIA Tab/TabItem, Selection/SelectionItem, native hierarchy and single-selection typed requests, host-owned committed state. [Contract](docs/tab-selection-accessibility.md).

- Opt-in owned-window KEY_UP/CANCEL and native repeat modifier; hide/focus/cancel, per-window revoke and legacy down/text preserved. [Contract](docs/KEY-LIFECYCLE.md).

- Native span backgrounds and alignment with separate background/selection/glyph layers, immutable geometry, mixed LF ParagraphSpanLayout with global offset/caret/hit/selection. Legacy API intact; 48 paragraphs/64 shared handles. Rich geometry publication is now opt-in in KUI-24; external visible client validation remains pending. [Contract](docs/SPAN-DECORATION.md).

- Opt-in direct camera endpoint and configurable zoom floor for large scenes, guarded idle mutations preserving geometry/selection and legacy .125..4 default. Owned-window EVENT_SCROLL_HORIZONTAL preserves raw signed ticks, DIP anchor and modifiers with per-window queue purge. Native hidden-window branch QA. Host owns routing/calibration; no matched hardware/WebView2 or FPS claim. [API](docs/direct-camera.md).

- Opt-in `PlainTextClipboard` local-first bounded Unicode transport, explicit authorized system CF_UNICODETEXT commands, own foreground PID/handle, 64 KiB default / 1 MiB maximum and observed sequence token. Legacy editor/document APIs unchanged. No real clipboard access in QA; authorized Win32 operations still require an isolated synthetic desktop. [Contract](docs/PLAIN-CLIPBOARD.md).

- Additive Windows MOD_ALT=4 on native event dispatch; existing Shift/Ctrl bits remain. Opt-in Canvas single-card move/resize rollback on cancellation, with spatial refit and stale release suppression; default legacy unchanged. Unit and offscreen message-thread sampler QA.

- Opt-in single-line compact static labels and UIA statuses preserve full row height and use native DirectWrite vertical centering. Legacy labels retain original 3-DIP inset on all sides; no semantic or accessibility event changes. Offscreen 96/144 DPI short-row pixel QA.

- Explicit UIA Text/LiveRegion labels, statuses and consumer-painted semantic text (`Ui.accessible_label/status/text`, LIVE_OFF/POLITE/ASSERTIVE). Enabled and nonfocusable, stable runtime IDs, no fake button/actions or private-label exposure; coalesced Name or LiveRegion notification after changed snapshots.
- Opt-in literal rich-span DirectWrite layouts with bold/italic/underline/strike/monospace code, optional RGB foreground, UTF-8 grapheme caret/hit/selection geometry and reusable selection output. CPU handles and per-target palettes preserve legacy editor/document/UIA serialization and label cache; offscreen native pixel/geometry QA.
- Reusable `CanvasVisibleBuffer` and `Canvas.visible_into` expose exact spatial visibility IDs/insertion indices in painter order with explicit reserve/overflow, zero hidden query allocations, shared draw/count traversal. `Canvas.update_card_bounds` synchronizes external geometry via incremental AABB refit. Headless visibility profile compares sparse/dense scenes with an independent linear scan.
- Opt-in Canvas multi-selection, Shift add/Ctrl toggle, clipped marquee commit/cancel, stable allocation-free selected-ID enumeration and union bounds. Explicit thresholded group drag refits each affected AABB leaf/branch once; single-select default and native drawing order retained.
- New opt-in `window_double_click` and `EVENT_DOUBLE_CLICK` per owned native window, Windows timing/location policy, exclusive valid second terminal release and drag/cancel rejection. Generic release predicates preserve Canvas, TextEdit and widget routing; default windows keep legacy click events.
- New opt-in `window_pointer_hover` and `EVENT_POINTER_HOVER/LEAVE`, per owned window. Native TrackMouseEvent, duplicate/coalesced positions, capture separation and lifecycle cancellation; no polling, app timer, automatic repaint or default behavior change.
- New `Rect.text_block_centered` draws literal Unicode text with native DirectWrite wrapping, horizontal and vertical centering, and rect clipping. Cache keys isolate centered blocks from unchanged standard labels; native pixel QA and hardware cache smoke cover the new path.
- New consumer-painted semantic button API (`Ui.custom_button`) and opt-in `Ui.set_custom_paint` for buttons, checkboxes and toggles. `Ui.control_state` supplies bounds, enabled/focus and check state to custom painters while retaining native UI Automation and keyboard/pointer routing. No generic paint or overpainting required.
- Windows Widgets demo and external UIA regression cover name/role/bounds, invoke, focus, keyboard, disable/re-enable and close. Consumer paints their own visible focus and state cues; custom controls retain their original semantic role.

## 0.36.0 - Reusable dynamic image uploads

- New premultiplied BGRA image creation and RGBA/BGRA same-dimension content updates between frames; retain image ID and CPU backing.
- Per-target bitmap revision makes uploads lazy; reuse GPU bitmap with CopyFromMemory, discard stale copies on error and recreate from current CPU backing. Separate upload counters expose behavior.
- Native multiwindow image update/recovery/trim regression. No claim of measured application-wide memory or latency win yet.

## 0.35.0 - Cancelable close request for real editors

- Owned window opt-in: UI close produces a stable window ID and positive request serial; application chooses to cancel or accept after its own draft/save decision.
- Coalesced duplicate requests, stale/wrong-window resolution rejection, force-close and default legacy behavior retained.

## 0.34.0 - Real application feedback: host windows and control labels

- Opt-in render-only integration for a same-thread, same-process opaque Win32 HWND, without taking ownership of the window or message loop.
- Control text uses available vertical space and real DirectWrite layout height; fixes clipped labels in normal buttons, toggles and checkboxes.
- Native host lifetime, target recovery and text pixel regression QA. No transparent overlay support or claim of lower retained process memory.

## 0.33.0 - Windows toolkit milestone and matched Tauri comparison

- Integrated native foundation, workbench and external package validation, 112 model tests and GPU pixel QA.
- Standalone identical-size empty and virtual-list comparison fixtures; Tauri compiled offline from local cache, isolated WebView2 profiles, measured process-group RAM/CPU/VRAM and startup.
- Reproducible raw reports and updated toolkit/graphics/roadmap documentation. No dependency on Tauri in KovaUI itself.

## 0.32.0 - Native files and atomic workspace settings

- Strict KUIWORK1 settings codec with explicit load/save via atomic Draft, guarded overwrite and restart restoration.
- Owner-window Win32 Open/Save chooser with bounded encoding, separate cancel/error, no recent-list addition flag.
- 112 model tests and actual synthetic open, save, cancel and invalid file QA.

## 0.31.0 - Form controls and modal confirmation

- Reusable bounded slider, choice selector and single-use confirmation model with explicit outcomes.
- Workbench combobox and slider adjust real row layout; Reset view modal isolates UIA and accepts/cancels explicitly.
- 110 tests, release build and real UIA/GUI form integration.

## 0.30.0 - Virtual table and scrollbar

- High precision bounded scroll, capture, thumb geometry and virtual row selection/reveal. Up to a million addressable rows, at most 80 visible rows.
- Workbench has 10,000 synthetic records, actual UIA row selection, page and Home/End navigation, captured scrollbar.
- 107 tests and real GUI sample.

## 0.29.0 - Tab stacks and persistent popup menus

- Reusable TabDeck and PopupMenu, stable identities, disabled item skipping, keyboard focus/reveal and bounded viewport.
- Native workbench shows an eleven-item and separate second stack, one-action open without selecting a different tab, explicit dismiss and no underlay click-through.
- 104 model tests and actual UIA/keyboard/tab interaction.

## 0.28.0 - Constrained layout and native workspace

- Track min/preferred/max/weight, bounded grid spans, weighted redistribution and explicit compression/unused extent.
- Reusable split pane geometry, captured drag and accessible size actions in the new toolkit workbench.
- 101 unit tests, release build and GUI resize/capture evidence.

## 0.27.0 - Scoped affine composition and image regions

- Pure affine map, composition, inverse and bounds, 16 checked native transform scopes reset each frame.
- Cropped pixel-coordinate image draw with opacity and nearest/linear filtering, preserving prior image APIs.
- Actual GPU pixel validation of composition and crop, 97 model tests.

## 0.26.0 - Native graphics primitives and balanced clipping

- ARGB fill, rounded stroke, ellipse, line, gradient and bounded polygon/path via Direct2D.
- Checked clip push and balanced legacy suppression: invalid/empty/over-depth scopes no longer pop an unrelated parent or leak drawing.
- Actual hardware pixel, lifecycle and primitive demo validation.

## 0.25.0 - Atomic bulk replacement

- Exact left-to-right non-overlapping matches in original document; no recursive match on inserted text.
- Bounded one-pass affected block reconstruction; at most 4096 matches, one undo/redo, no partial mutation on overflow/history rejection, no-op for identical text.
- Native accessible Replace all control, explicit result count, exact style/persistence tests, search and batch profile.
- Consolidated technical preview, 94 model tests; comprehensive development history and roadmap in docs/ROADMAP.md.

## 0.24.0 - Exact selected-match replacement

- Replace current exact selected match, including multi-block ranges; empty replacement deletes, identical text is a no-op and preserves styling.
- Plain inserted text inherits the first selected grapheme style; retained text/structure unchanged, single undo transaction.
- Native replacement field and accessible control. 90 unit tests and real GUI interaction.

## 0.23.0 - Selectable native global find

- Find next/previous, F3/Shift+F3, exact match projection and optional wrap in continuous editor.
- Single-line query accepts escaped line breaks and literal backslashes.
- 88 unit tests, native build and actual UIA search interaction (including cross-block selection).

## 0.22.0 - Document-wide exact search model

- Linear KMP over logical UTF-8 bytes, including structural and internal LF, with per-block grapheme boundary bitmap.
- Forward/backward search, optional single wrap, exact directed ranges, bounded transient memory; old block search API remains.
- 87/87 model tests; full 1 MiB search and boundary cases. Intermediate development checkpoint.

## 0.21.0 - Bounded compressed structural history

- Large rich fragment transactions fall back to lossless byte packets within the existing 512 KiB payload limit.
- Full 1 MiB repetitive document cut/paste and exact undo/redo; incompressible history rejected before clipboard mutation.
- 84 unit tests plus actual local-clipboard GUI and native regression evidence.

## 0.20.0 - Structured rich document clipboard

- Grapheme-safe fragments preserve styled text, empty pieces, structural separators and internal line breaks.
- Atomic multi-block paste and cut, bounded preflight and undo/redo; copy up to the full 1 MiB document.
- Windows registered rich fragment format plus CF_UNICODETEXT fallback, explicit local-only clipboard for deterministic QA.
- Compact Copy/Cut/Paste commands and 64 KiB exact roundtrip/1 MiB copy evidence; unchanged KUIDOC1.

## 0.19.0 - Global rich formatting and compact history

- Bold/italic/underline across whole or partial multi-block selections, atomic combined set/clear masks and cached mixed style aggregates.
- Compact three-bit-plane style-only history: 384 KiB for an entire 1 MiB document, preserving directed selection on undo/redo.
- Compact Off/On/Mixed toolbar, UIA Indeterminate state and format notifications, Select all and existing keyboard shortcuts.
- Full-document format/persistence/undo evidence; unchanged text, block limits and KUIDOC1.

## 0.18.0 - Visual vertical movement and captured autoscroll

- Global Up/Down across styled wrapped rows and block boundaries, sticky horizontal x and vertical selection extension.
- Captured edge autoscroll with bounded speed, one-shot scheduling, visible hit clamp and automatic cancellation at release, focus/capture loss and document ends.
- Single-use native timer provenance, explicit visual-row edge result, capture control and larger bounded diagnostic title.
- Real 1000-block navigation/autoscroll evidence and unchanged KUIDOC1/history constraints.

## 0.17.0 - Continuous virtual rich document

- Continuous native text surface with lazy variable-height segment geometry, a block-relative scroll anchor, and a bounded visible pass.
- Captured pointer selection across visible blocks, exact native hit tests, keyboard caret reveal and scroll independent of caret.
- Vertically clipped active-block UIA geometry and viewport ScrollIntoView; no document-wide UIA provider.
- Width/structural invalidation and 1000-block interaction evidence; preserves KUIDOC1 and prior APIs.

## 0.16.0 - Global segmented editing

- Grapheme-safe document positions and forward/reverse selection with logical block boundaries.
- Transactional cross-block replacement, deletion, split/merge, style preservation and bounded document history.
- Real native boundary navigation, accessible selection extension controls and virtual sidebar markers; active-block layout/UIA remains bounded.
- Atomic range-limit rejection, Unicode/style and full-capacity tests; same KUIDOC1 format.

## 0.15.0 - Local document history and virtual navigation

- Individually reversible block edits, append/removal and bounded in-memory document history.
- Streamed atomic KUIDOC1 save with identical bytes and bounded serialized chunks.
- Virtualized block navigation, case-sensitive wrapping search and document undo/redo controls.
- 1 MiB GUI/benchmark evidence, with explicit full-snapshot reference and buffered/stream timing tradeoff.

## 0.14.0 - Rich block documents

- Bounded document model up to 1 MiB, canonical KUIDOC1 run-length style format and atomic file drafts.
- Native block editor with local save/reload, invalid-file rollback and overwrite/discard guards.

## 0.13.0 - Unicode word editing and basic rich text

- Grapheme-safe Unicode word tokens, Ctrl+Left/Right and Ctrl+Backspace/Delete; matching UIA Word units.
- Optional bold/italic/underline per grapheme, insertion style, undo/redo and format toolbar; UIA Format unit, individual/mixed attributes and styled geometry.
- Bounded CRLF/UTF-16 clipboard conversion and Unicode adapter QA without interactive clipboard access. Optional actual clipboard round trip requires a verified private station, never elevated runtime.
- No RTF/HTML interop, full regional word segmentation or live IME/screen reader certification.

## 0.12.0 - Accessible text geometry, actions and notifications

- Explicit drawn-view opt-in for real clipped physical text bounds, point hit testing and visible grapheme ranges using DirectWrite on demand.
- Bounded, revision- and model-checked owner-thread selection and scroll actions; no text replacement and no caret move on scroll.
- TextChanged and TextSelectionChanged notifications after published changes; legacy read-only field_document and ordinary unshared fields preserved.
- Independent GUI/UIA and native negative queue QA. No claim of full UIA conformance or real IME/clipboard validation.

## 0.11.0 - Wrapped native editor and accessible ranges

- Opt-in DirectWrite wrapping, live reflow, visual row Up/Down and retained preferred x.
- Captured drag selection, cancellation, and grapheme-safe hit testing.
- Explicit document TextPattern read preview: document/selection ranges, grapheme movement, search, compare and revision-safe invalidation. ValuePattern remains compatible.
- New native wrap and real GUI/UIA QA; no claim of full TextPattern geometry or automation selection.

## 0.10.0 - Native multiline editor and opt-in accessible value

- Explicit multiline mode with normalized LF, grapheme-column navigation, vertical wheel/caret scrolling and native DirectWrite two-dimensional hit testing.
- Opt-in read-only UI Automation value for named text fields; normal fields remain unshared. Independent GUI/UIA regression and demo.
- Retains previous rendering, frame scheduling, API and limits. No auto-wrap, TextPattern or real IME/clipboard verification.

## 0.9.0 - Allocation tracing and optional frame pacing

- Process-scoped virtual-memory metadata profiling across matched historical releases; allocation-group deltas without content or address logging.
- Explicit bounded bulk capacity reservation for known Canvas scenes; reserve/off configuration for the benchmark.
- Coalesced one-shot per-window frame requests, cancellation and minimize/close cleanup; default on-demand behavior unchanged.
- Controlled paced benchmark with optional Windows GPU counters alongside Argus, and 240-second resource stability soak.

## 0.8.0 - Resource lifetime, memory diagnostics and stability

- Visible window size tracking with redundant resize suppression, automatic hardware target release on minimization and lazy restoration.
- Explicit window graphics reset, cache trim and session resource snapshots, preserving CPU image IDs, other windows and application state.
- Deferred resize/DPI reset during drawing and guarded EndDraw lifetime; test-only simulated recreate result plus hardware re-creation and real minimize/restore QA.
- Native and application-level paired memory diagnostics and bounded two-minute multi-window resource soak with process telemetry.

## 0.7.0 - Spatial and text optimization

- Two-level insertion-order bounding hierarchy with incremental refit on drag and resize; exact visibility and selection order preserved.
- Bounded immutable DirectWrite label layout cache shared across session windows, with exact keys, fallback, diagnostics, explicit clearing and disable switch.
- Isolated 10,000/100,000-card and text-cache A/B profiler, deterministic reference tests and repeated v0.6 benchmark comparisons.
- Existing API and event-driven architecture preserved; no backend migration or unconditional continuous renderer.

## 0.6.0 - Reproducible native performance benchmark

- Dedicated Kova 10,000-card canvas load test with bounded warmup, normal/dense pan and per-frame monotonic samples.
- Isolated runner: startup, idle, synthetic Win32 input latency, active CPU/RAM/GPU/VRAM sampling and cooldown; repeatable JSON and CSV with optional Argus PID metrics.
- No new dependency in the production renderer; historical version artifacts and public API retained.
- Distinguishes frame submission completion from physically displayed FPS, resident memory from private commit, and software latency from click-to-photon.

## 0.5.0 - Multiple native windows, menus and UI Automation

- Independent top-level native windows, bounded event queue, per-window drawing and input state; shared CPU image handles with per-window GPU cache.
- Native Win32 menu groups and commands, monotonic window identity and legacy Event source compatibility.
- Server-side UI Automation fragment tree for interactive widgets with Invoke/Toggle/focus action routing and checked/enabled metadata.
- 30 unit tests; hardware, image and eight-window smoke tests; isolated native UIA client and previous GUI regressions.
- UIA remains a preview; no full editor text/value provider, static/virtual content tree or validated screen-reader experience.

## 0.4.0 — Native canvas and images

- Kova-owned camera, cursor-anchored zoom, pan, selection, card drag/resize with captured pointer, active-card hit priority.
- World-space viewport culling and a 10,000-card gallery using a shared texture.
- Explicit native RGBA/WIC image handles, bounded CPU backing cache and cached Direct2D bitmaps.
- 29 unit tests, image and GPU smoke, external consumer and four native GUI interaction tests.
- Prior version binaries preserved; live device-loss, broader image formats and v0.3 IME/clipboard still need additional testing.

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
