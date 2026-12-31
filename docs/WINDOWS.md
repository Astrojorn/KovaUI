# Windows, native menus and UI Automation (0.5.0)

KovaUI now supports up to eight independent top-level windows on one owning thread. Each window has its own hardware Direct2D target, brush, scale, capture, IME state, frame count, menu and optional semantic snapshot. DirectWrite and CPU image resources are session-wide; each target lazily creates its own GPU bitmap. Closing one window does not release the images needed by other windows. Release image handles explicitly or call close() at session end. The 64 MiB CPU image limit is not a VRAM limit: a bitmap can exist in multiple GPU targets.

## Public API

| Function | Contract |
|---|---|
| window_open(title, width, height) | Nonzero monotonic window ID, zero on failure; selects the newly opened window. |
| current_window() | Selected live ID, or zero. |
| select_window(id) | Select live window outside an active frame; returns false for a stale ID. |
| next_window_event() | Returns WindowEvent { window: u32, event: Event }; selects the source for non-close events. |
| close_window(id) | Close the given live window outside a frame. |
| close() | Destroy all windows, release session resources; mandatory after last close or fatal error. |
| menu_add(group, title, command) | Add a native menu item for the selected window; 1..65535, unique per window, nonempty UTF-8 labels (up to 127 UTF-16 units). Ampersand marks mnemonics. |

The old open()/next_event()/close() API and Event structure remain available. Only a single active frame is allowed per owning thread. A normal window close yields EVENT_WINDOW_CLOSED (13) with the old ID when other windows remain, or EVENT_CLOSE (0) with the last window ID; select another live window explicitly before issuing drawing calls after a close event. A fatal failure/queue overflow returns EVENT_CLOSE with ID zero. The bounded event queue coalesces redundant paints. Call close() before starting a new session after the last close.

EVENT_MENU (14) carries the registered command in Event.value. Native menus are built from HMENU and Win32 WM_COMMAND, not web controls. Menu updates and removals, accelerators beyond standard Win32 mnemonics, context menus and modal dialogs are not yet implemented.

## Accessibility preview

Ui.draw() publishes a native server-side UI Automation fragment tree for up to 128 interactive controls per window. IDs must be positive signed 32-bit values (stable and unique); AutomationId is kui-ID. Names are valid UTF-8 that fit 255 UTF-16 units. Empty text fields use a generic name; field_named(id, bounds, name, enabled) provides an explicit accessible name without exposing editor content. The snapshot includes supported control type, name, ID, screen bounds, enabled status, focus and toggle state. Buttons implement InvokePattern; checkbox and toggle implement TogglePattern. SetFocus and automation actions route through the owner's event loop as EVENT_ACCESS_FOCUS (16) and EVENT_ACCESS_ACTION (15), respectively. Application-owned Ui.event handles them like regular actions. The application must redraw/publish after changing widget state. No extra accessibility control windows and no webview.

Providers retain a refcounted, locked, bounded snapshot rather than Kova object pointers. Closed-window providers report unavailable. WM_DESTROY clears the UIA provider map following [Microsoft's UiaReturnRawElementProvider guidance](https://learn.microsoft.com/en-us/windows/win32/api/uiautomationcoreapi/nf-uiautomationcoreapi-uiareturnrawelementprovider). Focus and checked/enabled change notifications are implemented for listeners; notification subscriptions require separate validation.

Historical v0.5 limits (see 0.10 additions below): interactive widget metadata only; static labels, progress, canvas cards, virtual-list rows, rich semantic hierarchy, full TextPattern and automated value editing, screen reader experience and cross-monitor DPI/IME are not yet fully covered. This is not a WCAG certification or an assertion that every control is accessible. Native menu semantics are supplied by Windows; QA verifies the actual menu handles and command routing, not screen reader traversal of menus.

Run: `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\qa\windows-interaction.ps1` (Windows PowerShell 5.1 for its UIAutomationClient assemblies). The example is `dist/v0.5.0/windows.exe`. Two independent windows share a four-color bitmap and each has its own state. The secondary may close/reopen via the primary menu.

## Opt-in committed text value (0.10.0)

`Ui.field_value(id, bounds, name, value, enabled)` adds a field with read-only-to-automation ValuePattern, capped at 4096 UTF-8 bytes. It copies only the opted-in value into a per-window locked snapshot; no Kova pointer or IME preedit is retained. Values are allocated only for exposed fields, replaced at publish, and freed on revocation/close. Ordinary named or unnamed fields have no ValuePattern. GetValue returns a copy, SetValue is rejected, and revoked or closed providers cannot return the previous value. At v0.10, UIA TextPattern, range navigation, value-change notifications and real screen reader validation were outstanding; see the v0.11 preview below. The consumer controls redraw/publishing and must not opt in passwords or private content. Clients may retain values they already read.

Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\qa\multiline-interaction.ps1` for an independent process test of Unicode/newlines, changing values, denied writes, unshared fields and revocation.

## TextPattern read preview (0.11.0)

`Ui.field_document(id,bounds,name,editor,enabled)` is a **separate explicit opt-in**: it exposes the committed UTF-8 text converted to UTF-16, grapheme boundary table and current selected range/caret, plus the 0.10 read-only ValuePattern. `field_value` remains ValuePattern only, while ordinary fields expose no content. No composition or private Kova pointer is retained. The range object stores only its window state reference, control ID, revision and bounded endpoints. Each operation validates that revision under the snapshot lock. A text edit, removal or revocation invalidates existing ranges; restoring the same text after an intervening published edit does not revive ranges. A caret-only redraw preserves ranges.

Supported preview: DocumentRange, GetText, GetSelection (including collapsed caret), Clone, Compare/CompareEndpoints, FindText, ExpandToEnclosingUnit, Move/MoveEndpointByUnit/MoveEndpointByRange, and enclosing element/empty children. Character units follow Kova extended grapheme boundaries; other units use hard paragraph or document fallback. GetText length caps never split a grapheme. TextPattern is read-only to automation: the SupportedTextSelection property reports None (automation cannot set selection), but GetSelection exposes the current user selection. Selection mutation, scrolling by range, visible ranges, range rectangles, point-to-range, attributes and change notifications are not implemented. These operations report unsupported or no attribute match rather than inventing geometry. This is not full UIA conformance or screen-reader certification. External clients can retain data they already received; revocation cannot erase those copies.

Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\qa\wrapped-interaction.ps1 -Exe .\dist\v0.11.0\multiline.exe` for actual Windows messages and an independent .NET UIA client.

## Drawn text geometry and actions (0.12.0)

`Ui.field_document_view(id,bounds,name,editor,theme,enabled)` is a new explicit opt-in for an already-drawn editor. It augments the 0.11 document with the actual inner viewport, size, scroll and wrap state. Publish **after** a successful frame with `Ui.publish_accessibility()`; `Ui.paint(theme)` paints widgets without publishing. See the multiline demo for this split. The legacy `Ui.field_document` keeps its read-only range semantics and deliberately does not expose geometry/actions. `field_value` remains value-only. Never opt in secrets. During IME preedit the drawn-view API retains only committed text/selection and disables geometry and actions, rather than giving mismatched coordinates.

Geometry queries: GetBoundingRectangles (physical screen pixels, clipped by editor viewport and window client; empty for offscreen or degenerate ranges), RangeFromPoint (nearest insertion point snapped to grapheme boundary), GetVisibleRanges (contiguous visible grapheme spans, including partially visible glyphs). A bounded snapshot copy of UTF-16, grapheme mask and rendered settings is made under lock; a separate DirectWrite layout with the same Segoe UI format is created on demand outside the renderer's thread and lock. No renderer COM objects cross threads; query results revalidate document revision, drawn view, client origin/size/DPI. No allocation or timer for geometry queries when nobody calls them. Visible ranges iterate at most the 4096-byte document limit. Ordinary fields expose no ranges.

Selection/scroll: the full opt-in reports SupportedTextSelection_Single while enabled/valid. Select and ScrollIntoView enqueue at most 16 pending actions per window (one-time non-reused serial and document revision). Native WM_APP event becomes EVENT_ACCESS_TEXT (17), value=control ID, mods=opaque serial **not keyboard modifiers**. Application routes only currently permitted actions to `TextEdit->automation_event(id,event,bounds,theme)` on the owner thread. The command is consumed once, checks selected window, field ID, published revision, enabled/view, and exact current committed UTF-8 model before translating grapheme endpoints to byte offsets. Selection updates the model/caret without editing text; scroll aligns the requested range top/bottom, including horizontal clipping without moving the caret/selection. Actions are asynchronous: success means accepted for delivery, not applied until the owner consumes them; stale/disabled/revoked/changed/active-composition or drag requests can be dropped safely. Consumers must not route actions after opting out, including before redraw. Queue saturation rejects new actions. AddToSelection/RemoveFromSelection and ValuePattern.SetValue remain unsupported; multi-selection is not implemented.

TextChanged and TextSelectionChanged events fire after a committed document publication changes text or selection, for listeners. Events carry no text payload; clients can query opted-in text. A selection-only change does not produce a text-change event. ValuePattern property-change notifications, UIA text attributes, visual Line units, embedded children, live IME/clipboard and end-to-end screen reader behavior are still outside this preview. The demo supports `--read-only` for the prior document opt-in.

Tests: `qa/accessibility-action-test.c` white-box bounded queue, identity, exact model and stale rejection; `qa/text-automation.ps1` actual separate UIA process verifying Unicode range rectangles, point hits, visible ranges, reflow, horizontal/vertical clipping, real events and owner-thread actions.

## Rich attributes and word units (0.13.0)

Opted-in document snapshots include the committed grapheme style mask (bold/italic/underline) and word starts, with no style exposure for ordinary private fields. TextUnit_Word uses the same Unicode grapheme-token policy as editor Ctrl+arrows; ranges include trailing whitespace where present. TextUnit_Format uses contiguous identical style flags. TextPattern GetAttributeValue supports FontWeight (400/700), IsItalic, UnderlineStyle (None/Single), and the reserved mixed-attribute value where the requested attribute differs within a range. Style-only changes preserve document revision/ranges and emit TextChanged for the formatting change. Geometry, visible ranges and RangeFromPoint reconstruct the same DirectWrite style runs; geometry queries revalidate the mask as well as the text revision/view. Other attributes, FindAttribute and visual Line units remain outside the preview. Automation cannot edit formatting or replace text; UIA selection remains supported by the explicit drawn-view opt-in. No full UIA conformance or screen-reader validation claim.

## Passive pointer hover (unreleased)

`window_pointer_hover(window_id, enabled) bool` explicitly enables/disables uncaptured pointer tracking for an owned native HWND. Call on the owner thread outside an active frame; the render-only host adapter continues to leave all input to its host. All windows default to disabled, and enabling one does not affect others. Use `current_window()` for a single-window app. No synthetic hover event is generated merely by enabling; the next client-area mouse move establishes tracking.

- `EVENT_POINTER_HOVER` (19): latest uncaptured pointer position in client DIPs; identical physical coordinates are suppressed and immediately adjacent pending samples coalesce. `value` is zero. It does not activate or focus registered widgets, and the native layer does not invalidate the window.
- `EVENT_POINTER_LEAVE` (20): the last accepted client point, sent once when passive tracking ends (`TrackMouseEvent`/WM_MOUSELEAVE, beginning capture/drag, focus loss, hiding/minimizing, DPI change, cancel mode or explicit disable). Pending hover positions for that window are revoked when tracking stops. During capture the existing `EVENT_POINTER_DOWN/MOVE/UP/CANCEL` and left-release `EVENT_CLICK` contracts are unchanged. Release inside the client resumes hover after the activation event; release outside waits for a later in-bounds move.
- No polling, background thread, app timer or repaint is installed. Consumers track the current hovered item, hit-test event coordinates, and request invalidation only when their visual state changes. For a tooltip delay, use the existing per-window one-shot scheduler only when needed. Maintain the last position if the layout is rebuilt while the pointer is stationary. Delivery is transient; consecutive samples may coalesce, and under a completely saturated event queue optional hover notifications yield to input/lifecycle traffic.

```kova
kovaui::window_pointer_hover(kovaui::current_window(), true)
// In the event loop, with `hovered` and `control` owned by the application:
if e.kind == kovaui::EVENT_POINTER_HOVER || e.kind == kovaui::EVENT_POINTER_LEAVE {
    let next = e.kind == kovaui::EVENT_POINTER_HOVER && control.contains(e.x, e.y)
    if next != hovered {
        hovered = next
        kovaui::invalidate()
    }
}
```

The Widgets sample uses this API to paint its counter's hover border and redraws only when the target changes. `qa/pointer-hover-test.c` opens isolated native windows, sends input solely to fixture HWNDs, checks actual Win32 TrackMouseEvent registration or generated leave, duplicates/coalescing, coordinate conversion, no invalidation, capture separation, lifecycle cleanup, per-window opt-in and idle message-loop behavior; it does not move the real pointer.

## Double click recognition (unreleased)

`window_double_click(window_id, enabled) bool` opts an owned window into native double-click recognition, outside an active frame on the owner thread. All windows default to disabled. A native `CS_DBLCLKS` class receives `WM_LBUTTONDBLCLK`, `WM_MBUTTONDBLCLK` or `WM_RBUTTONDBLCLK` on the second press, using Windows' user-configured double-click time and location tolerance. When not opted in, those messages are mapped to ordinary `EVENT_POINTER_DOWN` so existing two-click behavior is preserved. The render-only adapter continues to leave all input to its host.

For opted-in windows, both first and second presses still capture and emit `EVENT_POINTER_DOWN`; the first completed click emits its normal terminal release (`EVENT_CLICK` left or `EVENT_POINTER_UP` middle/right). If the second native double-click press also completes validly, capture is released and the second terminal event is **only** `EVENT_DOUBLE_CLICK` (21), with client DIPs x/y and `value=1` left, `2` middle, `3` right. It replaces, rather than duplicates, the second CLICK/UP. It is never emitted on second down. The first single click is delivered immediately and is not delayed or revoked. A gesture moving outside the client or beyond the DPI-adjusted system drag threshold, even if it returns to the original point, or canceled/hidden/minimized/focus-lost/disabled, cannot qualify as a double click. A rejected candidate retains the original click/release behavior so existing drag cleanup is not skipped. Eligibility is window-local and requires the same button; the consumer additionally verifies that both clicks target the same semantic item/card because the OS recognizes only the native window and coordinates.

`Event.is_pointer_release()` recognizes CLICK/UP/DOUBLE_CLICK; `Event.is_left_release()` recognizes historical CLICK and double left. Use those predicates for custom gesture completion. Canvas and TextEdit use them to release internal drag/selection; `Ui.event` treats a forwarded left double release as one normal control action, just as a single release. If handling double-click specially (e.g. inline editing), intercept it before forwarding to the ordinary action handler, but still terminate any logical gesture. TextEdit does not automatically implement word-selection semantics. There is no input polling, timer, asynchronous first-click buffering, automatic invalidate or global hook.

```kova
kovaui::window_double_click(kovaui::current_window(), true)
// In the app event loop, route the gesture end, then dispatch specialized action:
if e.is_pointer_release() {
    // End any captured application gesture.
    if e.kind == kovaui::EVENT_DOUBLE_CLICK && e.value == 1 {
        // Open inline editing if both clicks hit the same card.
    }
}
```

`qa/double-click-test.c` uses native owned HWNDs and validates the class style and real WndProc message sequences without moving the global cursor or injecting system input. It covers all three buttons, default compatibility, exclusive terminal release/actual capture, both drag directions, out-and-back, cancellation, focus/hide, opt-in changes, per-window state and hover coexistence. Kova regressions cover generic release handling in widgets, Canvas and TextEdit.

## Opt-in static UIA Text and live status (unreleased)

Ordinary `Ui.label`, direct drawing and other decorative text continue to expose **no** text content through UI Automation. Use these explicit registrations only for non-sensitive text already intended for display/public assistive access:

- `Ui.accessible_label(id,bounds,text)`: normal label painting and an enabled UIA `Text` control with current `Name`, `AutomationId` (`kui-ID`), bounding rectangle and `LiveSetting=Off`.
- `Ui.accessible_status(id,bounds,text,live_setting)`: same normal label painting, with explicit `LIVE_OFF` (0), `LIVE_POLITE` (1) or `LIVE_ASSERTIVE` (2). UIA clients decide the actual presentation/announcement behavior.
- `Ui.accessible_text(id,bounds,text,live_setting)`: semantic-only variant for an app's already-painted text/status. No generic painting or overpainting; publish the same intended visible text and bounds as the consumer's drawing.

All are noninteractive: `IsEnabled=true`, `IsKeyboardFocusable=false`, `HasKeyboardFocus=false`; no Invoke/Toggle/Value/TextPattern, no fake disabled button, no keyboard/tab focus, and no click activation or interception of underlying app controls. They are ordinary UIA fragment nodes, with `IsControlElement/IsContentElement=true`. Short static text is read from Name; this is not editable text or a document range provider. IDs must be unique, nonzero and at most INT32_MAX; name must be nonempty, valid NUL-free UTF-8 up to 255 UTF-16 code units, and bounds finite/positive. Invalid or duplicate registrations return false. These nodes share the existing bounded 128-node publication snapshot: register only meaningful text rather than thousands of decorative items; publication beyond that bound is not guaranteed.

Stable IDs preserve UIA `RuntimeId` across layout rebuilds. `ui.draw(theme)` and `ui.publish_accessibility()` publish the latest full snapshot. Coalescing is by committed snapshot and ID: initial publication, unchanged repeated redraws, removal and re-opt-in do not announce. If an `Off` label's Name changes, the provider raises a single Name property-changed event with old/new opted-in text. If a `Polite`/`Assertive` status changes Name, it raises a single `UIA_LiveRegionChangedEventId` (no duplicate Name-property notification from the provider); clients can query the current Name. A live-policy change publishes its `LiveSetting` property change but an unchanged Name does not announce. Events are raised outside the snapshot lock only when UIA clients are listening. There is no polling, timer, or per-frame event for identical content. Separate committed changes can each announce; prefer infrequent meaningful statuses and avoid live opt-in for rapidly changing counters or sensitive data. Removing a node disables its current provider access, not any text a client has already cached. Actual screen-reader speech is not guaranteed.

```kova
ui->accessible_label(110, header_rect, "Search index")
// Already painted by custom drawing (choose LIVE_OFF if a status should not announce):
ui->accessible_text(111, status_rect, "Índice parcial", kovaui::LIVE_POLITE)
ui->finish_layout()
ui.publish_accessibility()
```

The Widgets demo has a static label, polite live counter status and a separately consumer-painted read-only counter label. `qa/static-text-provider-test.c` tests the real provider and snapshot logic headlessly with simulated notification sinks; it confirms Name/role/live policy/focus/no-pattern/stable runtime ID/opt-in privacy and coalescing without opening a window. The external COM client `qa/static-text-uia-client.c` can additionally launch and inspect only its own `widgets.exe` fixture and subscribe to actual Windows UIA Name/LiveRegion events (requires an interactive Windows desktop). Build and run after normal toolkit build:

```powershell
clang.exe -std=c17 -Wall -Wextra -O2 qa/static-text-uia-client.c -o dist/v0.36.0/static-text-uia-client.exe -lole32 -loleaut32 -luser32 -luiautomationcore -ldxguid
& .\dist\v0.36.0\static-text-uia-client.exe (Resolve-Path .\dist\v0.36.0\widgets.exe).Path
```

Observed Windows x64 fixture (2026-12-31): the external COM client confirmed Text control role, polite LiveSetting, names, bounds, no action/edit patterns or keyboard focus, ordinary display-only text omitted, and stable RuntimeId. Two counter changes delivered exactly two LiveRegionChanged events and two plain NamePropertyChanged events; the live status emitted zero duplicate Name events. Three identical redraws remained silent, and the synthetic demo closed normally. Headless provider QA also saturated all 128 publication slots and verified exact one-per-ID change notifications.
