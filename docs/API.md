# KovaUI 0.1 API

This is an experimental Kova API. Public geometry is in logical device-independent pixels (DIPs), colors are opaque 0xRRGGBB. Window size arguments are initial outer window sizes in physical pixels. Use the event's width and height for client dimensions. All native operations must run on the thread that opened the window. One window per process at a time. Call close() on every exit path, including errors. No network access, browser runtime or service is used.

| API | Behavior |
|---|---|
| open(title, width, height) | Return true on successful Win32 window and hardware target creation; false otherwise. |
| close() | Destroy window, release text and drawing resources; required even after WM_CLOSE. |
| next_event() | Wait for a native message, returning Event with kind, coordinates, client width/height and value. |
| invalidate() | Request a future paint; redraw only after state changes. |
| window_double_click(id,enabled) | Opt in per owned window to native `EVENT_DOUBLE_CLICK` (21), exclusive second release; `Event.is_pointer_release()` and `is_left_release()` support generic capture cleanup. See [Windows double click](WINDOWS.md#double-click-recognition-unreleased). |
| window_pointer_hover(id,enabled) | Opt in per owned window to passive `EVENT_POINTER_HOVER` (19) and `EVENT_POINTER_LEAVE` (20), without automatic repaint or polling. See [Windows hover](WINDOWS.md#passive-pointer-hover-unreleased). |
| set_title(title) | Change native window title; returns false on failure. |
| begin_frame(rgb) | Start clearing and drawing; returns false if not possible. |
| Rect.new(x,y,w,h) | Geometry constructor, clamps negative dimensions to zero. |
| Rect.contains(x,y) | Half-open bounds hit test. |
| Rect.inset(padding) | Nonnegative inset, clamped dimensions. |
| Rect.fill(radius,rgb) | Fill a rectangle or rounded rectangle within an active frame. |
| Rect.label(text,size,rgb,bold) | Draw a single line of UTF-8 text clipped to its bounds, Segoe UI, max 4096 UTF-8 bytes. |
| Rect.text_block_centered(text,size,rgb,bold) | Draw literal UTF-8 multiline text; DirectWrite word wrapping and horizontal per-line/vertical block centering, clipped to the rect. Returns success. |
| Rect.clip() / unclip() | Push/pop a positive-area clipping rect, max 64 active clips. End frame closes remaining clips. Balance valid pushes and pops. |
| end_frame() | 1 presented; 0 target lost and redraw requested; -1 error. |
| visible_rows(count,row_h,viewport_h,scroll) | Half-open row index range with up to one extra bottom row. |
| clamp_scroll(count,row_h,viewport_h,scroll) | Clamp scroll to available content. |
| frame_count() | Successful frame count since last open. |

Events: CLOSE=0, DRAW=1, CLICK=2 (left release), KEY=3 (Win32 virtual key), SCROLL=4 (mouse wheel delta). RESIZE=5 is reserved; native resize triggers paint using current client size. Close and fatal renderer failure end the loop; do not draw outside a frame or call close from another thread. Draw is not continuous; call invalidate() when application state changes. If end_frame returns 0, wait for the requested redraw. No accessibility tree or text input features are claimed at this stage.

### Centered literal text blocks (unreleased)

`Rect.text_block_centered(text, size, rgb, bold) bool` is a drawing primitive for plain text cards and notes, not an editable text field or Markdown parser. Call inside an active frame. Segoe UI font size is 1–256 DIP and text is valid nonempty UTF-8 up to 4096 bytes; positive rectangle dimensions up to 32768 DIP. Explicit newlines are preserved, DirectWrite wraps to the rectangle width, and each line is centered horizontally. The complete line block is centered vertically if it fits; tall overflow begins at the top and is clipped at the bottom rather than hiding the first line. Rectangle clipping applies on both axes. It returns false outside a frame, on invalid input or native layout failure. Empty content needs no draw. Existing `label` and `label_centered` remain unchanged; the latter is the historical single-line/control path that centers vertically only.

```kova
let area = kovaui::Rect.new(20, 40, 280, 160)
area.text_block_centered("Texto literal\nNão interpreta *Markdown*", 16, 0xf5f7f9, false)
```

DirectWrite layouts for short blocks (up to 256 UTF-8 bytes) use the existing bounded immutable cache with a distinct alignment/wrap key, never modifying ordinary label layouts. Long content or disabled cache uses a temporary native layout. `qa/text-block-center-test.c` verifies actual DirectWrite metrics and offscreen pixels for explicit and soft wrapping, Unicode, exact per-line horizontal centering, vertical centering within glyph ink tolerance, overflow clipping and cache isolation; `cmd/text_cache_smoke` verifies the public Kova/native hardware path.

### Canvas multi-selection (unreleased)

`Canvas.set_multi_selection(enabled)`, `multi_selection_enabled()`, `select_card(id, operation)`, `select_at(view, p, operation)`, `select_rect(view, area, operation)`, `selected_count()`, `selected_id_at(index)`, `selected_ids()`, `is_selected(id)`, `selected_world_bounds()` and `marquee_rect(view)`. `CANVAS_SELECT_REPLACE/ADD/TOGGLE` select without moving geometry. Existing hit-test, primary ID, bounds, single selection, pan/drag/resize APIs remain compatible. See the [full Canvas contract](CANVAS.md#opt-in-multi-selection-and-marquee-unreleased).

### Canvas visibility buffers (unreleased)

`CanvasVisibleBuffer.new()`, `reserve(max_entries)`, `capacity()`, `len()`, `entry(i)`, `clear()`; `Canvas.visible_into(view, mut output)` returns `CanvasVisibleResult { visible, written, overflow, valid }` with `{id,index}` entries in exact painter order (visible primary last). Reserve explicitly outside hot frames; query never grows the buffer or allocates, even when truncated. `Canvas.update_card_bounds(id,bounds)` refits indexed geometry for external model synchronization. See [Canvas visibility and overflow contract](CANVAS.md#reusable-visibility-enumeration-for-external-renderers-unreleased).

### Literal styled text spans (unreleased)

`TextSpan {start,end,flags,foreground}`, `TEXT_SPAN_BOLD/ITALIC/UNDERLINE/STRIKE/CODE/FOREGROUND`, `span_runs_valid`, `span_layout_create/release`, `span_layout_draw`, `span_layout_metrics/caret/hit`, and `SpanSelectionBuffer` plus `span_layout_selection`. Reusable immutable CPU layout with native DirectWrite wrapping/styles and shared geometry on UTF-8 grapheme offsets. Independent of legacy TextEdit/document/UIA model; see [styled span renderer contract](EDITOR.md#opt-in-literal-styled-spans-and-reusable-geometry-unreleased).

### Static label/status accessibility (unreleased)

`Ui.accessible_label(id,bounds,text)`, `Ui.accessible_status(id,bounds,text,live_setting)`, `Ui.accessible_text(id,bounds,text,live_setting)` and `LIVE_OFF/POLITE/ASSERTIVE`. Explicit enabled/nonfocusable UIA Text role; semantic-only variant avoids painting already-drawn content. Ordinary labels are not exposed. Stable IDs and snapshot-coalesced Name/LiveRegion notifications; see [Windows static Text contract](WINDOWS.md#opt-in-static-uia-text-and-live-status-unreleased).

## Version 0.2.0

The drawing API remains available. Event now has a defaulted mods field (Shift bit); explicit literals must include mods or defaults (..) when constructed by users. See [components and layout](COMPONENTS.md) for the additional UI API.

## Version 0.3.0

EVENT_TEXT, EVENT_IME_UPDATE and EVENT_IME_COMMIT supplement the previous event types. Event.mods carries MOD_SHIFT and MOD_CTRL. New editor model, field registration and platform text APIs: see [native text editing](EDITOR.md).

## Version 0.4.0

EVENT_POINTER_DOWN, EVENT_POINTER_MOVE, EVENT_POINTER_UP and EVENT_POINTER_CANCEL add native pointer capture; EVENT_CLICK remains left release for existing clients. See [canvas and images](CANVAS.md) for the new high-level API and bitmap resource contract.

## Version 0.5.0

Legacy Event remains unchanged; next_window_event() routes events with window IDs. Native windows, menus and UI Automation previews are documented in [WINDOWS.md](WINDOWS.md). The single-window restriction in the historical 0.1 API above applies to that release only.

## Version 0.7.0

Canvas.query_stats(view) reports broad-phase candidates and exact visibility. text_cache_stats(), text_cache_enable(bool) and text_cache_clear() expose bounded native label-layout diagnostics/control. See [optimization](OPTIMIZATION.md).

## Version 0.8.0

resource_stats(), trim_resources() and reset_window_graphics(id) expose owned resource counts and explicit lifecycle controls outside active frames. Minimized windows release their target automatically. See [resource lifetime](RESOURCES.md).

## Version 0.9.0

Canvas.reserve_cards(additional) reserves up to a million total cards for known batches. schedule_frame(delay_ms), cancel_scheduled_frame() and frame_scheduled() provide optional per-window one-shot invalidation. See [profiling and scheduling](PROFILING.md).

## Version 0.10.0

`TextEdit.new_multiline(text)`, `is_multiline()`, `move_home(document,extend)`, `move_end(document,extend)`, `move_vertical(down,extend)`, and `vertical_scroll()` extend the existing editor model without changing single-line construction. `Ui.field_value(id,bounds,name,value,enabled)` opts a named field into read-only UIA value access. See [editor](EDITOR.md) and [Windows accessibility](WINDOWS.md).

## Version 0.11.0

`TextEdit.new_wrapped(text)`, `set_wrap(enabled)`, `wrap_enabled()`, `dragging()` and `cancel_pointer()` add optional wrapping and captured drag handling. `TextEdit.event` uses visual Up/Down in wrapped mode; `move_vertical` remains logical. `Ui.field_document(id,bounds,name,editor,enabled)` explicitly enables a read-only UIA TextPattern range preview in addition to ValuePattern. See [EDITOR.md](EDITOR.md) and [WINDOWS.md](WINDOWS.md) for the consumer routing and incomplete UIA operations.

## Version 0.12.0

`Ui.field_document_view(id,bounds,name,editor,theme,enabled)`, `Ui.paint(theme)` and `Ui.publish_accessibility()` opt into drawn text geometry and asynchronous automation selection/scroll, with publication after render. `EVENT_ACCESS_TEXT` (17) carries a control ID and opaque native serial; `TextEdit.automation_event(id,event,bounds,theme)` validates and consumes it on the owner thread. TextPattern adds GetBoundingRectangles, GetVisibleRanges, RangeFromPoint, Select and ScrollIntoView with actual text/selection notifications. Existing `field_document` remains read-only. See [WINDOWS.md](WINDOWS.md).

## Version 0.13.0

`TextEdit.move_word(right,extend)`, `delete_word(right)`, `new_rich(text)`, `rich_enabled()`, `style_at(byte_offset)`, `format_flags()`, `toggle_style(flag)` add Unicode word editing and basic rich text; constants STYLE_BOLD, STYLE_ITALIC, STYLE_UNDERLINE. Rich document UIA Word/Format units and attributes are provided for opted-in fields. See [EDITOR.md](EDITOR.md) and [WINDOWS.md](WINDOWS.md) for the exact policy and limits.

## Version 0.14.0

RichDocument is a separate block document API with deterministic encode/decode and bounded file load/save. See [DOCUMENT.md](DOCUMENT.md).

## Version 0.15.0

RichDocument exposes block-size/query methods, bounded document-level undo/redo and payload accounting, and streamed atomic saving with identical KUIDOC1 bytes. `block_bytes(index)`, `find_block(query,start)`, `undo_block()`, `redo_block()`, `can_undo()`, `can_redo()`, `history_count()`, `history_bytes()`, `clear_history()`, `encoding_stats()`. See [DOCUMENT.md](DOCUMENT.md).

## Version 0.16.0

`DocumentPosition { block, offset }`, `DocumentSelection { anchor, caret }`, `before(other)`, `start()`, `end()`. RichDocument: `valid_position(p)`, `step(p,right)`, `selected_text(sel)`, `replace_range(sel,text,flags)`, `split_range(sel)`; ranges are grapheme-aligned and structural transactions are atomically reversible within existing document/history bounds. Native `copy_range(sel)`, `read_document_clipboard()` explicitly use the existing bounded plain-text codec. See [DOCUMENT.md](DOCUMENT.md).

## Version 0.17.0

`DocumentViewport` is a block-relative virtual geometry cache with `configure`, `height`, `remember`, `forget`, `jump`, `advance`, `visible`, `cached_count`, `first_block`, `offset`; `DocumentSegment`, `MAX_VIEWPORT_SEGMENTS` (80), `Rect.intersection`. On Windows, `TextEdit.segment_metrics/draw_segment/segment_hit/segment_automation`, `RichDocument.segment_height/draw_segment/segment_hit`, and `Ui.field_document_slice` provide exact wrapped geometry, clipped drawing and active viewport UIA. See [DOCUMENT.md](DOCUMENT.md).

## Version 0.18.0

`TextEdit.segment_vertical(width,theme,preferred_x,down)` -> `SegmentVertical { kind, offset, preferred_x }`; `RichDocument.segment_enter(index,width,theme,preferred_x,down)` -> optional byte offset; `RichDocument.vertical_step(p,width,theme,preferred_x,down)` -> optional `DocumentVerticalStep`. `Rect.drag_scroll_delta(y)`, `DragScroll.new/begin/move/stop/block_at_end/delta/hit_y`, `DRAG_SCROLL_INTERVAL_MS` (40). `take_frame_tick()` consumes expiration of the window-local scheduled frame once; `pointer_captured()` checks visible left capture; `cancel_pointer_capture()` releases current capture. See [DOCUMENT.md](DOCUMENT.md).

## Version 0.19.0

`DocumentStyleSummary { bytes, all_flags, any_flags }`, `RichDocument.range_style_summary(sel)`, `format_range(sel,set_flags,clear_flags)`, `toggle_range_style(sel,flag)`, `undo_change()/redo_change()`, `DocumentHistoryResult { index, format_selection }`. Style-only history uses three packed bit planes (384 KiB maximum for 1 MiB selection), existing history budget and KUIDOC1 format. `TextEdit.format_any_flags()`, `Ui.toggle_state(id,bounds,text,state,enabled)`, constants `TOGGLE_OFF`, `TOGGLE_ON`, `TOGGLE_MIXED`; native UIA ToggleState is Off/On/Indeterminate. See [DOCUMENT.md](DOCUMENT.md).

## Version 0.20.0

`DocumentFragment`: `empty()/decode(data)/from_plain(input,flags)`, `encode/plain_text/block_count/byte_count/logical_bytes/block_text/block_editor`; `RichDocument.fragment(sel)`, `can_replace_fragment(sel,fragment)`, `replace_fragment(sel,fragment)` (atomic structural history). `DocumentClipboard.new(local)`, `is_local/clear_local/write/read/copy_selection/cut/paste`. Windows custom rich and CF_UNICODETEXT are bounded, explicit user commands; process-local mode for QA/privacy. `MAX_DOCUMENT_CLIP_TEXT_BYTES`, `MAX_DOCUMENT_FRAGMENT_BYTES`, `Ui.compact_button`. See [DOCUMENT.md](DOCUMENT.md).

## Versions 0.21.0–0.25.0

- 0.21: `can_replace_fragment` checks a bounded internal edit plan; raw small history, lossless byte-packet fallback for large fragment transactions within unchanged 512 KiB and 64-entry cap. It now allocates bounded temporary plan data; no mutation during preflight.
- 0.22: `RichDocument.find_range(query, origin, forward, wrap)` -> optional `DocumentSearchResult { selection, wrapped }`. UTF-8 exact case-sensitive KMP with per-block grapheme endpoints, logical LF, and directional result. Legacy `find_block` remains.
- 0.23: `document_search_query(input)` adapts a single-line field: literal escaped LF and backslash, other bytes unchanged. Native document UI uses Find next/prev and F3/Shift+F3.
- 0.24: `RichDocument.replace_match(sel, query, replacement)` -> optional `DocumentReplacementResult { position, changed }`. Exact current nonempty selected match; validated plain replacement <=4096 UTF-8 bytes, no-op if same text, inherit first selected grapheme flags. Empty deletes.
- 0.25: `RichDocument.replace_all_matches(query,replacement)` -> optional `DocumentBatchResult { count, changed, position }`. Original nonoverlapping matches, up to `MAX_DOCUMENT_REPLACE_MATCHES` (4096), one atomic bounded edit; no matches/identical text no-op; any invalid/overflow/over-budget result is null. Position is first affected block start when changed. See [DOCUMENT.md](DOCUMENT.md) and [ROADMAP.md](ROADMAP.md).

## Versions 0.26.0–0.32.0

See [GRAPHICS.md](GRAPHICS.md) for ARGB primitives, checked clips, affine composition and image regions; [TOOLKIT.md](TOOLKIT.md) for constrained tracks, Grid, SplitPane, TabDeck, PopupMenu, ScrollModel, VirtualTable, Slider, ChoiceSelect, ConfirmDialog, FileChoice and WorkspaceState. These APIs are additive and retain existing RGB/Slot/editor/document contracts.

### Compact static labels (unreleased)

Use `Ui.compact_label(bounds,text)` for a private single-line label in a short row, or
`Ui.accessible_compact_label(id,bounds,text)` / `Ui.accessible_compact_status(id,bounds,text,live_setting)` for explicit
UI Automation Text roles. The latter retain the same ID, full row accessibility bounds, no focus/click behavior,
and coalesced Name/LiveRegion semantics as ordinary accessible labels. The existing APIs keep their exact old paint.

`Rect.compact_label_bounds()` is available to custom paint consumers: three DIP left/right inset, no vertical inset;
`label_centered(text,size,color,bold)` then measures the actual DirectWrite line and centers vertically if it fits.
Overwide / multiline / taller content is clipped to the rectangle and not shrunk. Font sizes are **DIP**, not physical
points. An 18-DIP row at a 14-DIP Segoe UI font was tested at 96/144 DPI; complete line metrics here are 18.62 DIP.
Use at least 19 DIP row height for this font when complete line coverage is required (more for larger font or
other scripts/font fallbacks). A 14-point font corresponds to 18.67 DIP and a 24.83-DIP line in this fixture,
so it cannot be fully accommodated by an 18-DIP row.
