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
