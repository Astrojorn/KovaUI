# Native text editing — KovaUI 0.3.0

The original single-line editor is composed of a Kova-owned `TextEdit` model and the same DirectWrite/Direct2D native adapter used by the rest of the toolkit. The model does not depend on a window, and its UTF-8 selection/history operations are unit-testable. No WebView is used.

## Model

- `TextEdit.new(text)`, `value()`, `caret()`, `selection_start()`, `selection_end()`, `selected_text()`.
- `set_caret(byte_offset, extend)`: snap to an extended grapheme boundary. `move_left(extend)`, `move_right(extend)`, `select_all()`, `insert(text)`, `backspace()`, `delete_forward()`.
- `undo()`, `redo()`, `can_undo()`, `can_redo()`: bounded history of up to 64 snapshots per stack. Text is bounded to 4096 UTF-8 bytes. An edit that would exceed the bound is rejected, selection preserved; a multi-line paste is flattened to a single line, tabs/newlines become spaces. Invalid UTF-8 is rejected for insertion. The model works with byte offsets but moves by extended Unicode grapheme clusters (combining marks, emoji ZWJ and regional indicator sequences), not individual bytes.
- `set_composition(text)`, `composition()`, `has_composition()`, `commit_composition(text)`, `cancel_composition()`: IME preedit remains separate from committed text/history. Commit is a single undoable operation.

## Integration

Register a `ui->field(stable_id, rect, enabled)` as part of the normal layout/focus pass. Focus navigation remains in `Ui`, but field painting and edit state are the consumer's responsibility. Route click and editing keys to the corresponding `TextEdit->event(event, rect, theme)` when that field is focused. Tab stays with `Ui`. On field focus changes call `kovaui::ime_focus(true/false)` and cancel preedit on blur. Draw `TextEdit->draw(rect, theme, focused)` inside a begin/end frame; it adjusts horizontal scroll to keep the caret visible. The library uses DirectWrite text-layout hit tests for pointer-to-byte conversion, selection rectangles, and caret placement. No approximate per-character pixel calculation.

Key support: arrows (Shift extends selection), Home/End, Backspace, Delete, Ctrl+A/C/X/V/Z/Y, Ctrl+Shift+Z. Use `copy_selection()`, `cut_selection()`, `paste()` only on explicit action. Clipboard calls are synchronous, Unicode text only, and may return false when unavailable, busy, empty or larger than the bound. No automatic clipboard polling or logging. The editor demo reports only byte counts and selection positions in the window title; it does not put user text in diagnostics.

Windows events: `EVENT_TEXT` supplies a Unicode scalar (WM_CHAR UTF-16 surrogate pairs reconstructed; WM_UNICHAR also handled). `EVENT_IME_UPDATE` and `EVENT_IME_COMMIT` supply the bounded preedit/result through the native adapter. `Event.mods` includes Shift and Ctrl bits. IMM32 candidate positioning is implemented experimentally for the focused field. The GUI script verified Unicode WM_CHAR, surrogate pairs, grapheme navigation, click hit testing, delete, select and history; **no live IME or system clipboard mutation was performed**. IME behavior should be manually tested with installed input methods, including Japanese/Chinese composition, commit/cancel and candidate positioning. For manual clipboard testing, use non-sensitive sample text in the editor.

## Limitations

Historical v0.3 limitations: one line, one window, no multiline/rich editor, visual bidi caret navigation, word-segment shortcuts, mouse drag selection, blinking caret, TSF-specific compatibility, password field, search or accessibility semantics. IME preview is highlighted rather than showing each composition clause. The library represents grapheme boundaries and uses native shaping, but full multilingual input validation, clipboard interoperability and accessibility are still future work. The native rendering code is not independently security-audited. See [validation](VALIDATION-0.3.0.md).

## Multiline mode (0.10.0)

Use `TextEdit.new_multiline(text)` instead of `TextEdit.new(text)`; the legacy single-line behavior is preserved. It keeps LF line breaks, normalizes CRLF/CR and Unicode line/paragraph separators to LF, and replaces tabs with spaces. The 4096-byte text limit and bounded undo/redo history remain unchanged. Enter inserts a newline; Backspace/Delete can join lines; Up/Down preserve the logical grapheme column through short and empty lines; Home/End target the current hard line, Ctrl+Home/End the document. Shift extends selection. Horizontal and vertical caret visibility use native DirectWrite layout metrics; the wheel scrolls vertically without moving the caret, and a later edit/movement resumes caret-follow. `vertical_scroll()` reports the offset in DIPs after drawing. `is_multiline()` reports mode.

Register `ui->field_value(id, rect, name, editor.value(), enabled)` at each layout pass **only for text explicitly intended for accessibility clients**. It publishes committed text as an opt-in read-only Windows UIA ValuePattern; input remains editable by keyboard. Ordinary `field` and `field_named` never publish text. Never opt in secrets. Revocation or closure drops the provider value; a client that already obtained text cannot be forced to forget it. See [WINDOWS.md](WINDOWS.md).

The demo is `dist/v0.10.0/multiline.exe`. It demonstrates a shared document and an unshared sample. Historical v0.10 limitations: hard-line navigation, no auto-wrap, no visual-column navigation, no full TextPattern, no automated UIA SetValue and no live clipboard/IME interoperability claim. See [validation](VALIDATION-0.10.0.md).

## Wrap and pointer drag (0.11.0)

`TextEdit.new_wrapped(text)` opts into multiline wrapping at the actual inner viewport width; `new_multiline(text)` remains hard-line mode by default and `TextEdit.new(text)` remains single-line. `set_wrap(enabled)` toggles the mode and resets horizontal scroll; `wrap_enabled()` reports it. DirectWrite lays out and hits the same wrapped geometry used for rendering. Up/Down via `event` use rendered rows and a retained preferred x when wrap is on; Home/End remain hard-line boundaries, Ctrl+Home/End the entire document. `move_vertical()` remains the standalone logical hard-line model method. Resize reflows without inserting characters. Bidi visual navigation and dual affinity at soft boundaries are not implemented; the caret follows the upcoming row at a soft boundary.

For a captured left drag, focus the field on `EVENT_POINTER_DOWN`, forward that event with value 1, then route pointer moves/cancel and the final left `EVENT_CLICK` (or pointer-up where applicable) to the same editor, even outside the field. Do not also route the final click as another UI control activation. `dragging()` and `cancel_pointer()` support consumer routing and blur handling. The model retains the anchor and uses grapheme-snapped native hit testing. No continuous timer/autoscroll; a moving out-of-bounds pointer may advance by hit testing and caret following. The demo illustrates event routing.

Use `ui->field_document(id, bounds, name, editor, enabled)` instead of `field_value` to explicitly allow read-only document and selection ranges via UIA. This also preserves ValuePattern. Never use with secrets. See [Windows accessibility](WINDOWS.md).

## Accessibility actions and rendered geometry (0.12.0)

To grant automation read/selection/scroll access, use `Ui.field_document_view(id,bounds,name,editor,theme,enabled)` with the drawn editor state. Paint using `Ui.paint(theme)`, draw the editor, finish the frame, then register the actual drawn state and call `Ui.publish_accessibility()`. Do not use the full opt-in with sensitive text. For the legacy read-only document path keep `Ui.field_document` unchanged. When `EVENT_ACCESS_TEXT` (17) arrives for a still-opted-in field, dispatch `editor->automation_event(id,event,bounds,theme)`, then invalidate if it returns true. Do not interpret event.mods as keyboard modifiers; it is a one-time native command token. The model compares committed text before executing a selection or scroll request and does not modify the text itself. It rejects unexpected field IDs, stale revisions and active preedit or drag. ScrollIntoView preserves caret and selection while changing only scroll; subsequent caret motion resumes caret-follow. Geometry is unavailable during preedit and is based on real rendered bounds, not guessed character widths. See [WINDOWS.md](WINDOWS.md).

## Word editing and rich formatting (0.13.0)

`move_word(right,extend)` and `delete_word(right)` operate on grapheme boundaries. Ctrl+Left/Right moves between token starts (Shift extends); Ctrl+Backspace/Delete removes to the prior/next start or deletes the selection. Tokens are contiguous graphemes whose first code point is a Unicode word character, whitespace separators, and one token per other punctuation/symbol grapheme. It is a deterministic Unicode property-based policy, not full UAX #29 dictionary/locale word segmentation. Existing plain constructors remain available.

`TextEdit.new_rich(text)` opts into wrapped rich text; `rich_enabled()`, `style_at(byte_offset)`, `format_flags()` and `toggle_style(flag)` expose style state. Flags: STYLE_BOLD=1, STYLE_ITALIC=2, STYLE_UNDERLINE=4. Ctrl+B/I/U or the demo toolbar toggle the selected graphemes (mixed selections set the flag on all; fully styled selection clears it); collapsed selection toggles pending insertion style. Format edits are undoable with the same 64-record history. A merged combining grapheme inherits the base grapheme's style; an ordinary selection replacement inherits the first selected grapheme's style. One bounded internal style byte per committed UTF-8 byte, no extra map in legacy plain mode; all bytes of a grapheme share flags. Native DirectWrite uses the same styled layout for drawing, caret, hit testing, scrolling/geometry and UIA. Copy/paste remains plain Unicode text, not RTF or HTML. No font-size runs, links, images, serialization or rich clipboard formats.

The Windows CF_UNICODETEXT codec emits CRLF and decodes CRLF/CR to LF before the editor's existing normalization. It bounds allocation/output, rejects malformed surrogate/UTF-8 data and supports a 4096-byte normalized newline document. Pure codec QA never touches the interactive clipboard; the optional real clipboard roundtrip runs only after verifying a separate private window station and desktop. A Win32 access-denied skip does not certify real clipboard interoperability. The native UTF-16 conversion and model composition paths are tested; live installed IME composition remains unverified.

## Opt-in literal styled spans and reusable geometry (unreleased)

`TextSpan` is an independent rendering contract for a consumer's literal display text (e.g. externally parsed Markdown). It does not change `TextEdit`, `RichDocument`, their ASCII 0–7 style maps, serialization/history/clipboard formats, native UIA TextPattern publication or existing label/layout caches. A span supplies `[start,end)` UTF-8 byte offsets, flags, and optional opaque `foreground` RGB. Runs must be sorted, disjoint, nonempty, and start/end on extended grapheme boundaries. Combine flags within each run; gaps use ordinary Segoe UI and base foreground. Available flags: `TEXT_SPAN_BOLD`, `TEXT_SPAN_ITALIC`, `TEXT_SPAN_UNDERLINE`, `TEXT_SPAN_STRIKE`, `TEXT_SPAN_CODE` (Consolas monospace), and `TEXT_SPAN_FOREGROUND`. Link appearance is underline + foreground; navigation/action ownership belongs to the consumer. `span_runs_valid(text, spans)` is a pure pre-validation helper.

`span_layout_create(text, spans, size, wrap_width) u32` creates an explicit reusable CPU DirectWrite layout handle on the owner thread outside active drawing. Zero is failure. Max 4096 UTF-8 bytes (empty accepted), 256 runs, 64 simultaneous native layouts, size 1–100 DIP, wrap width 0 (no wrap) or positive up to 32768 DIP. IDs are process-monotonic and released with `span_layout_release(id)` or session close; stale/invalid handles fail safely. Reuse the same handle until text, runs, font size or wrap width changes; do not recreate it every frame. Handles are independent of the GPU target, survive render-target recovery, and are not evicted by the legacy label/font cache trim. A caller may keep its own bounded LRU for many blocks.

```kova
let body = "Bold and code"
let spans: [2]kovaui::TextSpan = [
    kovaui::TextSpan{ start: 0, end: 4, flags: kovaui::TEXT_SPAN_BOLD, .. },
    kovaui::TextSpan{ start: 9, end: 13, flags: kovaui::TEXT_SPAN_CODE | kovaui::TEXT_SPAN_FOREGROUND, foreground: 0x77ddaa },
]
let layout = kovaui::span_layout_create(body, spans, 16, content.w)
// In an active drawing frame, after painting selection backgrounds:
kovaui::span_layout_draw(layout, content, scroll_x, scroll_y, theme.text)
// When the immutable snapshot is no longer needed (outside a frame):
kovaui::span_layout_release(layout)
```

All geometry is in layout-local DIPs, not window or screen coordinates. `span_layout_metrics` reports width including trailing whitespace, height and line count; `span_layout_caret(id, offset)` gives x/y/height for a valid grapheme boundary; `span_layout_hit(id, x, y)` returns the nearest UTF-8 grapheme boundary, `inside` and `trailing`. The native immutable layout validates UTF-8, maps UTF-8 bytes to UTF-16 units once, and snaps native clusters/surrogate halves to the supplied extended-grapheme mask. For a mouse position relative to the viewport, pass `mouse_x - content.x + scroll_x`, `mouse_y - content.y + scroll_y`. Invalid positions/handles return `valid=false` rather than a fabricated position.

`SpanSelectionBuffer.new()`, `reserve(limit)` (up to 4097), `capacity/len/entry/clear`, and `span_layout_selection(id, left, right, mut buffer)` expose actual DirectWrite selection rectangle(s), with byte start/end and local `bounds`. Reserve explicitly before the hot loop. Result fields `total`, `written`, `valid`, `overflow` distinguish exact count from a deterministic prefix when the output is too small; grow outside a hot frame and retry if overflow. A zero-capacity query reports only required count. Native scratch grows on first need and is reused by the layout; no new Kova output allocation occurs in a query. Paint selection rectangles translated by `content.x/y - scroll_x/y` and clipped to the content before painting text; paint the caret geometry afterward. `span_layout_draw` clips both axes to the supplied viewport, accepts nonnegative scroll offsets and leaves selection/caret painting to the consumer.

Foreground effects use a bounded eight-brush per-render-target palette, reused for common colors. DirectWrite drawing effects are applied only for the draw and cleared before returning; the CPU layout never retains a target-specific brush. A draw with more distinct colors may cause palette churn; all handles/layouts are bounded, but DirectWrite/driver allocations are not measured as a fixed byte budget. No parser, Markdown delimiter hiding/source-to-display mapping, link action, code background, per-span font size, editing semantics, automatic word selection, IME style integration, or enriched UIA ranges are added by this rendering layer. Keep those in the app or existing editor APIs; if display text differs from source, map source byte positions separately.

`qa/rich-spans-test.c` is offscreen WIC/DirectWrite QA of production helpers: B/I/underline/strike/Consolas and foreground properties/pixels, grapheme boundaries including combining marks, surrogate pairs/ZWJ, wrapping/hard newline, exact caret/hit/selection geometry and overflow/palette reuse/reset, clipped pixels and legacy label cache isolation. No HWND or real user data is used. Actual editor/UIA integration remains a separate consumer validation step.

## Opt-in standalone plain-text transport

Consumers that need a local-first clipboard with explicit authorization, byte limits and sequence metadata may use [PlainTextClipboard](PLAIN-CLIPBOARD.md). This does not change the legacy editor/document clipboard behavior.

## Background highlights and native paragraph alignment

Opt-in [decorated spans and mixed paragraphs](SPAN-DECORATION.md) supply independent background paint, real DirectWrite alignment and global caret/hit/selection geometry while preserving the legacy rich span ABI. No automatic UIA editor integration or source parsing is implied.

## Rich accessibility geometry
Use the explicit [rich UIA snapshot](RICH-ACCESS-GEOMETRY.md) for real span or paragraph layout geometry, rather than exposing a plain TextEdit view for a styled renderer. Actions require explicit consumer handling.
