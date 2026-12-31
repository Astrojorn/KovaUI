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

## Static Text accessibility (unreleased)

`Ui.accessible_label(id,bounds,text)` and `Ui.accessible_status(id,bounds,text,live_setting)` explicitly expose non-sensitive text to UI Automation as enabled, nonfocusable Text elements; `Ui.accessible_text` registers the same semantics without painting, suitable for consumer-rendered status indicators. `LIVE_OFF/POLITE/ASSERTIVE` control publication notifications, not widget input. Ordinary labels remain private and no text node consumes clicks or Tab focus. See [Windows Text/LiveRegion contract](WINDOWS.md#opt-in-static-uia-text-and-live-status-unreleased) for limits and coalesced updates.

## Consumer-painted controls

`Ui.custom_button(id, bounds, accessible_name, enabled)` registers a normal button without painting the toolkit's generic frame or label. Its nonempty name, ID, bounds, enabled state, Windows UIA Button/Invoke semantics, click routing and keyboard focus/activation use the same pipeline as `button`. It is suitable for native toolbars, icon buttons and tabs whose exact chrome is owned by the app. No native ABI or platform change is required. It is not a new accessibility role (e.g. tabs still expose Button semantics unless a future API supplies a selected tab role).

For an already registered button, checkbox or toggle, `Ui.set_custom_paint(id, true)` opts out of standard drawing; pass `false` to opt back in. Fields and decorative items are unsupported, and opt-in requires a nonempty accessible name. This is a per-layout flag: register/configure it again after `clear()`. A normal `ui.draw(theme)` still publishes accessibility; only default paint is skipped.

Inside the frame after layout, `ui.control_state(id)` supplies `id`, `bounds`, `enabled`, `focused`, `checked` (`TOGGLE_OFF`, `TOGGLE_ON` or `TOGGLE_MIXED`) and `custom_painted`. An unknown ID returns zero. The consumer owns appearance, painter ordering, clipping, hover/press and a visible keyboard-focus cue, disabled appearance, and check-state indication; do not paint over the generic button. For multiple controls or large lists, use the same registered bounds for drawing and layout; querying state currently scans the registered widgets by ID. Preserve the order of hit testing for overlapping interactive controls.

```kova
ui->custom_button(17, toolbar_slot, "New workspace", enabled)
ui->finish_layout()
// Inside begin_frame/end_frame:
ui.draw(theme)
let item = ui.control_state(17)
if item.id != 0 {
    if item.focused {
        item.bounds.fill(6, theme.accent)
    }
    item.bounds.inset(2).fill(5, theme.surface)
    var color: u32 = theme.text
    if !item.enabled {
        color = theme.muted
    }
    item.bounds.label_centered("+", 20, color, true)
}
```

The Widgets demo uses this API for its custom counter button. `qa/custom-control-interaction.ps1` tests the actual Windows UIA name, role, Invoke, focus/action, disabled state and restoration in the demo. `qa/widgets-interaction.ps1` tests pointer, keyboard/Tab, disabled and resize behaviors for the same registration.

## Limits

The preview uses an immediate construction pass, layout by row/column rather than a constraint solver, simple activation on mouse release/key-down, fixed line-height text and no accessibility tree. It has no hover/press-state capture, text input or focus restoration across OS windows. Shift+Tab behavior is unit-tested; native Shift modifier integration is not separately tested by the GUI script. One native window per process, Windows x64. No API stability promise.

Version 0.3 adds field(id, rect, enabled) registration and special focus routing; see [TextEdit](EDITOR.md). The field owns no text itself; the consumer preserves a TextEdit instance.

### Compact static status rows

Use `ui->compact_label(row, "Private label")` or
`ui->accessible_compact_status(101, row, "Index ready", LIVE_POLITE)` when a one-line row is too short for the
normal three-DIP vertical inset. The compact variant respects the configured theme font size and muted color,
retains the horizontal inset, and uses native vertical centering. Accessibility is opt-in exactly as before;
choose only non-sensitive statuses for announcements. All existing label methods remain unchanged.

## Popup menu accessibility
Consumer-painted menus can use real [Menu/MenuItem semantics](MENU-ACCESSIBILITY.md), explicit menu opening session, typed UIA invoke/expand/collapse/focus and real submenu hierarchy. The host retains command and dismissal/focus restoration.

## Modal and anchored overlays

Use the opt-in [OverlayScope contract](OVERLAY-SCOPE.md) for confined focus, input and semantic registration; the application still owns content and commits.
