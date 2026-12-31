# Real application feedback — 0.34.0

## KUI-01 — clipped control text (PKMS 2)

Observed with default theme: a normal button 36 DIP tall with 12 DIP padding on all sides yielded only a 12 DIP text rectangle for a 15 DIP font. Text such as "Próximo" lost its lower glyph portion. This is a toolkit defect; fixed without modifying the app's hit geometry or general Rect.inset behavior. The widget's control_label_bounds keeps horizontal padding/reserved icon space and 2 DIP border room vertically. Rect.label_centered uses actual DirectWrite layout metrics, draws immutable cached layouts and clips to the content area. Existing top-aligned label behavior is unchanged. Both cache hits and temporary layouts follow the same positioning.

Windows 11 x64, 144 DPI, actual hardware render target; test string "ação gyp", 15 DIP. Own test HWND pixel scan: dark reference 22 px / old clipped 11 px / fixed 22 px; ink pixels 748 / 333 / 748; light 22 / 11 / 22, ink pixels 652 / 292 / 652. This is pixel coverage of the **single tested string**, not universal typography/IME certification. Pure model regression checks default light/dark themes with 32, 36, 40 and 48 DIP heights. Other scales and very short controls remain physically limited.

## KUI-02 — integrate with an existing native renderer (Órbita)

The Órbita 0.4.0 experiment needed a local backend extension to draw in its own Win32 editor. The previous KovaUI API owned each window itself. This checkpoint adds a render-only adapter.

- `host_attach(hwnd: usize)`: opaque same-thread, same-process Win32 window handle; a normal, non-layered HWND with a non-empty client area. Only one session, cannot mix owned and borrowed windows. A private window property detects stale/destroyed HWND identities.
- Draw as usual with `begin_frame`, shapes/text/images, `end_frame`. Host owns painting schedule and all input, and handles target recreation reports. Actual DPI and client size are checked on each frame; zero/minimized client releases the target without drawing.
- `host_detach()`: outside a frame, release GPU target, images, fonts, layout cache, factory and toolkit session. Does not close, rename, subclass or change the host window's DPI policy or WndProc. `close()` is safe on a borrowed window between frames and does not destroy it. `window_close`, UIA, input, clipboard, native menus/dialogs, scheduler and next_event are unavailable in this mode; host handles them. The host must detach before destroying the window and must not destroy it mid-frame; unexpected destroyed host between frames is detected; detach remains supported.
- QA uses a new synthetic window: wrong-thread/invalid/layered HWND denied, nested attachment denied, native-window APIs and clipboard denied, caller WndProc and title intact, actual resize and injected target recovery, multiple attach/detach and destroyed host, and owned-window mode afterwards. No app-specific code imported.
- This API is not an alpha-composited layered overlay, and does not change the Órbita release. The previous tested GDI winner remains recommended until an equivalent retest.

## KUI-03 — retained memory and allocator A/B (measured; optimization remains opt-in)

The original Órbita v0.4.0 / KovaUI v0.33 editor comparison had 22.52 MiB additional private commit immediately after close. Follow-up: three rounds of four conditions, same binary per renderer, synthetic 120 FPS D3D11 fixture, unchanged GDI overlay and real ETW capture; lazy = MIMALLOC_EAGER_COMMIT=0 in the child environment only. After six further open/close cycles, sample a 15-second cooldown. All 12 completed cases, 40,504 intervals, zero gaps/discontinuities, one process/no children, focus preserved; the average rate remains near 120 FPS. See [aggregated data with ranges and anonymous region changes](benchmarks/0.36.0-pilot-memory/orbita-summary.json).

| Median | GDI default | GDI lazy | KovaUI default | KovaUI lazy |
|---|---:|---:|---:|---:|
| Private commit idle MiB | 42.52 | 10.56 | 43.00 | 10.97 |
| Private commit editor MiB | 48.54 | 18.37 | 79.75 | 49.25 |
| Private commit after close MiB | 43.29 | 13.43 | 66.19 | 35.75 |
| Private commit at end of cooldown MiB | 43.32 | 13.42 | 45.85 | 15.42 |
| Total WS at end MiB | 27.18 | 27.21 | 34.04 | 34.07 |
| Private WS at end MiB | 10.26 | 10.29 | 11.99 | 12.01 |
| Editor open ms | 21.84 | 16.59 | 90.70 | 101.00 |

The additional KovaUI commit after close (~22.90 MiB) falls after cooldown to ~2.53 MiB default or ~2.00 MiB lazy compared with matching GDI; a ~20 MiB anonymous private committed group disappears in every KovaUI run, independent of allocator setting. This supports transient retention/decommit, **not proof that there is no leak** or attribution to a named library. About 6.9 MiB additional total WS and 1.7 MiB private WS remain. GDI is still preferred for the lightweight Órbita. No 0.35/0.36 pilot performance claim.

Independent PKMS 2 MCP stdio ping A/B, six trios, 1,000 requests each, same Kova binary, child-only opt-in, Rust reference. Commit MiB Rust 1.04 / Kova default 32.96 / Kova lazy 1.85; total WS 5.77 / 5.43 / 5.45 MiB; 1,000 ping medians 42.83 / 41.94 / 42.06 ms, no statistically established latency gain/equivalence. Kova default vs lazy commit reduced 94.38%, **not physical RAM**. [Raw 18 executions](benchmarks/0.36.0-pilot-memory/pkms-mcp-ping.csv). Both pilots support the existing process-local [low-commit profile](PROFILING.md); retain default for normal launch until workload-specific tests.

## KUI-05 — reusable dynamic preview bitmap (implemented in 0.36)

The Órbita v0.33 adapter created and released a temporary Direct2D bitmap on each preview draw. KovaUI now supports `image_bgra_premultiplied` (contiguous, validated alpha), `image_update_rgba` and `image_update_bgra` for fixed-size updates **between** frames. Preserve image handle and CPU backing; first draw per target after each revision updates the existing bitmap via CopyFromMemory; failed uploads discard the stale bitmap and recreate on demand. Target loss/trim rebuild from the latest CPU pixels. `image_upload_stats` reports revisions accepted, creations, reused uploads and failures. No timer, file or network access; no app-specific adapter included. Native real two-target QA verified two initial creations and two reused uploads for one update, subsequent no-op draws do not upload; alpha pixel, recovery, trim and stale ID rejection passed. Further matched testing in the actual Órbita editor is required before claiming lower RAM or frame times.

## KUI-04 — cancelable close request (implemented in 0.35)

PKMS 2 identified that the toolkit traditionally destroys its owned HWND on WM_CLOSE before delivering EVENT_CLOSE. This was legacy behavior, not a new regression. The application can now opt in:

1. Open an owned window, retain the nonzero window ID, and call `window_defer_close(id, true)` outside a drawing frame.
2. On `next_window_event()` with `EVENT_CLOSE_REQUEST` (18), the window remains live; `window` is its stable ID and `event.value` is a positive serial. Repeated WM_CLOSE while this request is pending is coalesced.
3. Validate/save the application's own data or display a modal. Call `window_resolve_close(id, u32(serial), false)` to cancel (window and draft remain), or true once safe to destroy. The application owns the draft and save. A stale serial, wrong ID, or action during drawing is rejected without mutation. You may leave the request pending while the app awaits a decision.
4. Default owned-window behavior is unchanged unless explicitly enabled; intentional `close_window(id)` and `close()` remain force-close operations, revoking the request. Borrowed render-only windows never receive toolkit close requests. Do not disable deferral while pending; resolve first.

Native QA on two independently owned windows: repeated close, serial freshness, wrong window, draw guard, cancel/render, accept, last-window forced close and default legacy path all passed. This is the reusable toolkit primitive; the pilot must still integrate its own draft/recovery policy.

All changes are upstream in KovaUI; no original app data was modified. Report new reusable defects with a minimal reproduction, current version, observed result, independent test and app-specific vs toolkit distinction. Keep pilot dependencies pinned until a new checkpoint is verified.


## KUI-06 — consumer dispatch of UI Automation while text has focus (PKMS 2 0.0.3)

An actual PKMS 2 GUI test found an Invoke action on a button did not navigate when a text editor held focus. Investigation found the consumer sent all non-pointer, non-Tab events to TextEdit. The toolkit already generated EVENT_ACCESS_ACTION and Ui.event supported both EVENT_ACCESS_ACTION and EVENT_ACCESS_FOCUS. This was an **application integration defect**, not a provider defect; no renderer code changed. Route these explicit event kinds to Ui.event regardless of the current text focus, before generic editor/key routing. Keep editor-specific EVENT_ACCESS_TEXT actions on the appropriate document path if enabled. The pilot now follows this rule in its card and document modes; its independent UIA client successfully invoked navigation, save and close modal actions starting with a text field focused. Test accessibility while focus is inside a text field, not only when a button already has focus. Avoid treating a successful Invoke call alone as confirmation of a completed action: wait for actual app state and persisted results.

## KUI-07 - lossless plain Markdown editing (PKMS 2 0.0.4)

The existing multiline TextEdit normalizer converts U+0009 (tab) to a space, removes selected control characters, and converts Unicode LS/PS to LF. This is intentional legacy behavior, not a newly introduced defect, but it is unsuitable for lossless editing of Markdown source (tab indentation can change the parsed document). Minimal model reproduction: `TextEdit.new_wrapped("a\tb").value() == "a b"`. The pilot now uses a grapheme-aligned, bounded, one-page-at-a-time plain-text editor, and explicitly refuses such documents rather than silently changing them. An actual Windows UIA fixture confirmed refusal without writing; another fixture read, edited and verified all bytes of a 1 MiB document. App saves its exact chunk concatenation, not KUIDOC1. Proposed reusable extension: opt-in multiline literal-tab policy, preserving legacy default, with tests for initial value, insert/paste, undo/redo, grapheme offsets, DirectWrite tab geometry, UIA and read-only. A continuous raw Markdown viewport needs explicit separator semantics and cross-page history; do not use RichDocument's serialized representation as user Markdown. There is no measured toolkit performance improvement yet.

## KUI-08–14 — reusable pilot checkpoints

KUI-08: PKMS corrected its consumer gesture-end dispatch (CLICK for left release, POINTER_UP for middle/right, cancellation distinct). Not a demonstrated toolkit defect. KUI-09 consumer-painted semantic controls (c7e523e) and KUI-10 literal centered wrapped blocks (685fcd4) introduced native opt-in draw/state and DirectWrite cache paths; 115/115 tests and pixel/equivalence QA. KUI-11 window-scoped hover/leave (aac731d, 116/116), no polling or default repaint. KUI-12 per-window double-click (459a124, 120/120), exclusive terminal release and capture/drag cancellation. KUI-13 multi-selection, marquee and group drag (0c96d27, 127/127). KUI-14 reusable visibility buffer, painter-order IDs, explicit reserve/overflow and incremental bounds refit (cc4ae2d, 133/133). Headless 2k-query visibility profile (three rounds): sparse 100/1k/10k scenes 3.14–3.29x / 9.95–13.05x / 81.23–107.14x versus independent linear scan; dense 1.34–1.47x / 1.41–1.71x / 1.35–1.42x. This is a visibility-query microbenchmark, not FPS, PKMS CPU/GPU or 10k-card parser capacity. See [Canvas](CANVAS.md), [Windows](WINDOWS.md), [API](API.md).

## KUI-15 — reusable rich-span layout (11387b0, 136/136)

The PKMS Markdown projection needed styled text, color and byte-safe selection geometry without embedding a browser. Explicit CPU-backed immutable native handles expose B/I/underline/strike/Consolas and RGB foreground, wraps, UTF-8 grapheme caret/hit/selection rects and bounded target brush palette. 4096 bytes, 256 runs, 64 simultaneous handles and 8 per-target foreground brushes; reserve reusable range output and release handles on eviction/session close. Offscreen native WIC/DirectWrite QA covers combining accents/ZWJ/invalid offsets, clips, palette recovery and cache isolation. Revalidated at current checkpoint: red106/green71/blue258/default931 ink pixels, three lines and three selection rects, 10/10 unchanged legacy equivalences. See [Editor](EDITOR.md), [Resources](RESOURCES.md), [Validation](VALIDATION-UNRELEASED.md). This is renderer geometry, not a complete rich editor or Markdown parser, no link activation, full styled IME, enriched UIA ranges, arbitrary backgrounds or per-span fonts added by it. PKMS 0.0.29 uses it for note/quote preview; 0.0.31-pre synthetic rich editing and guarded source fallback are consumer work.

## KUI-16 — static UIA text/live status (0cd029c, 138/138)

PKMS search partial-state caption needed semantic readout without fake action buttons. accessible_label/status/text explicitly register stable, nonfocusable Text nodes and LIVE_OFF/POLITE/ASSERTIVE. Ordinary labels and custom paint remain private by default. Bound: 255 UTF-16 units/name, 128 nodes/snapshot; commit coalescing is per changed ID/snapshot (not cross-commit rate limit). No Invoke/Value/TextPattern or click interception. Previous external COM test: 2 Name and 2 LiveRegionChanged for two changes, no duplicate event or ordinary-text exposure. Headless rerun at current checkpoint exercised 128-slot stress and 129 Name/130 live/257 setting event counts, unchanged redraw/init/revoke silent. Real screen-reader speech not asserted. PKMS 0.0.29 exposed intended public search caption, subsequently backup preview status; no general access to private content. See [Windows](WINDOWS.md).

## KUI-17 — compact label/status (bf227b4, 140/140)

PKMS compact backup panel clipped text in 18-DIP row because legacy inset(3) leaves only 12 DIP vertically. New compact_label/accessible_compact_label/accessible_compact_status keep lateral inset but remove vertical inset and center actual line metrics. Existing legacy labels unchanged. Offscreen 14-DIP font, 18 row, line 18.62 DIP: 96 DPI 349→638 ink pixels (reference638); 144 DPI 791→1317 (reference1337, 98.5%). Recommend >=19 DIP for this font; 14-point line 24.83 DIP cannot fit 18-DIP and clips intentionally. PKMS 0.0.30 uses compact label at 20 DIP. See [Components](COMPONENTS.md) and [Validation](VALIDATION-UNRELEASED.md).

## KUI-18 — additive Alt + cancel geometry rollback (8db86fc, 144/144)

PKMS snapping needed Alt during press/move/release and rollback rather than persistence on canceled single-card drag. MOD_ALT=4 is additive; opt-in Canvas.set_single_cancel_rollback(true) snapshots ID and rect at press, restores bounds/refits index on cancel, ignores stale terminal release, preserves default legacy behavior and existing group/pan semantics. Host must never save POINTER_CANCEL; validates revision on true release. Eight native Shift/Ctrl/Alt combinations tested on isolated message-thread keyboard state with hidden HWND, restored state, no global input. Four added model tests include rollback/resize/refit/legacy/release. 144/144 revalidated. PKMS 0.0.31-pre integrates guarded cancel and snap logic; application QA reproduced cancel hash preservation and next drag/undo. See [Windows modifiers/cancel](windows-modifiers-cancel.md).

All four changes are in **unreleased local KovaUI source**, not a new published package. The [current validation](VALIDATION-UNRELEASED.md) and [development status](DESENVOLVIMENTO.md) distinguish toolkit-native QA from consumer app results. No new general performance or compatibility claim.
## KUI-19 - opt-in local-first plain clipboard transport (9d0f090, 148/148)

PKMS clipboard parity required a distinct reusable transport for bounded plain Unicode with explicit copy/paste authorization and change sequence metadata. `PlainTextClipboard.new()` is local by default; `local(limit)` and `system(limit)` select a transport without accessing the OS clipboard. `read/write(authorized)` return status/text/sequence, `clear_local` cannot clear the system clipboard. Windows CF_UNICODETEXT only, foreground owned PID/handle, strict conversion and 64 KiB default / 1 MiB hard byte bound. No PKMS marker logic, polling, file access or legacy TextEdit/DocumentClipboard changes. Sequence is an observed change token, not an authentication mechanism; uncertain publication after EmptyClipboard is reported separately.

Four new tests cover local Unicode/CRLF and limits, unauthorized system mode and native ABI denial before any clipboard access. Model suite 148/148 debug and release, C Clang Werror, no GUI or real clipboard access. Authorized native read/write and delayed rendering must be tested in an isolated desktop with synthetic clipboard data, not the user's live clipboard. Consumer owns cut/undo/commit/marker policy. No new performance claim. See [contract](PLAIN-CLIPBOARD.md).

## KUI-20 - direct camera and horizontal wheel (9b80147, 152/152 branch)

PKMS2 camera reference needed a direct idle transform endpoint below the legacy .125 zoom floor to fit a synthetic 4096-card canvas, and raw horizontal wheel routing without synthesizing pointer gestures. Opt-in `Canvas.configure_direct_camera` accepts a configurable floor .1..1 and existing max 4. `set_view_camera` validates finite coordinates/ranges atomically, refuses active scene gestures and leaves geometry, index, selection and rollback state untouched. Per-owned-window `window_horizontal_wheel` enables EVENT_SCROLL_HORIZONTAL=22 with signed raw ticks, existing modifier bits and window-local DIP anchor; disabling purges only that window's horizontal events. Existing vertical event/ABI/defaults unchanged. Host owns calibration, routing, invalidation and persistence.

Branch evidence: 152/152 release (+4), 19 executables compiled but not launched, 4096-card endpoint/visible IDs/hit against independent f64/linear oracle, legacy floor/gesture cancellation refusal. Native hidden noninteracting owned HWNDs exercised DPI 96/144, horizontal fractions/sign, vertical compatibility and separate opt-in/purge; 8 existing modifier masks passed; no physical input or visible GUI. **Integrated main rerun pending after benchmark**; historical branch evidence only until then. No claim of actual WebView2 input equivalence, app parity, FPS or resource improvement. [API/evidence](direct-camera.md).
