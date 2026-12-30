# Components and layout — KovaUI v0.2.0

The v0.1 drawing API is retained. This release adds automatic one-axis layout and reusable widgets on top of it. All behavior, focus and geometry are implemented in Kova. It does not claim a retained DOM, accessibility support, rich text, or a complete widget catalog.

## Layout

`Rect.row(gap, slots)` and `Rect.column(gap, slots)` return a `List<Rect>` in input order. `Slot.fixed(DIP)` reserves a size; `Slot.flex(weight)` divides remaining space. When there is insufficient space, fixed slots shrink proportionally, gaps are bounded, and flex slots can become zero-sized. No row exceeds the available main-axis extent (subject to ordinary float precision). Nested layouts pass a returned rectangle to another row or column. Empty lists return no rectangles. Nonpositive and out-of-range weights/extents are treated as zero.

## Reusable components

Create `var ui = kovaui::Ui.new()`, then on each layout pass:
1. `ui->clear()` empties registered components but preserves keyboard focus by stable ID.
2. Register `ui->button(id, rect, text, enabled)`, `checkbox(id, rect, text, checked, enabled)`, `toggle(id, rect, text, checked, enabled)`, `label(rect, text)`, `progress(rect, text, fraction)`, `panel(rect)`, or `divider(rect)`.
3. `ui->finish_layout()` drops focus if the focused ID is no longer enabled and positive-sized.
4. Call `ui.draw(theme)` inside a begin/end frame.

Control IDs must be unique and non-zero; insertion returns false for duplicates or zero. Decorative controls are not focusable. `focus_id()` and `count()` are read-only.

`ui->event(event)` returns an Action with `id` (zero means no activation) and `redraw`. Click activates the topmost registered interactive control under the pointer; disabled controls do not activate. Clicking empty space clears focus. Tab and Shift+Tab traverse enabled controls in insertion order and wrap; Enter and Space activate the focused control. Application state is owned by the consumer; on activation, change state and invalidate. Recompose on the next paint. Key values currently use Win32 virtual-key codes. Event.mods contains the Shift bit (MOD_SHIFT); other modifier bits are reserved.

`Theme.dark()` and `Theme.light()` return a plain customizable Theme record for background, surfaces, text, accent, border, radius and padding. Focus is drawn as an accent outline. Progress fractions are clamped to [0, 1]. Labels are single-line and clipped; larger text editing belongs to a later release. For thousands of rows keep using the v0.1 virtual-list helpers rather than creating thousands of widget records.

## Limits

The preview uses an immediate construction pass, layout by row/column rather than a constraint solver, simple activation on mouse release/key-down, fixed line-height text and no accessibility tree. It has no hover/press-state capture, text input or focus restoration across OS windows. Shift+Tab behavior is unit-tested; native Shift modifier integration is not separately tested by the GUI script. One native window per process, Windows x64. No API stability promise.

Version 0.3 adds field(id, rect, enabled) registration and special focus routing; see [TextEdit](EDITOR.md). The field owns no text itself; the consumer preserves a TextEdit instance.
