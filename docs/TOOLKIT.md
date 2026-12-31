# Windows native application toolkit

Scope: Windows x64 native 2D application foundation. A toolkit for building a real local application prototype, not a finished web engine or production-grade general-purpose desktop framework. Native graphics [GRAPHICS.md](GRAPHICS.md), document/editor [DOCUMENT.md](DOCUMENT.md), components [COMPONENTS.md](COMPONENTS.md), Windows/UIA [WINDOWS.md](WINDOWS.md).

## Reusable APIs

| Feature | Public model |
|---|---|
| Constrained rows/columns | `Track.fixed(size)`, `Track.flex(minimum,preferred,maximum,weight)`, `Rect.track_row/track_column(gap,tracks)` ⇒ optional TrackLayout {rects, compressed, unused}. Maximum 128 tracks. Impossible minimums proportionally compress instead of overflowing. |
| Grid | `Rect.grid(rows,columns,row_gap,column_gap)` ⇒ optional Grid; `cell(row,column,row_span,column_span)` ⇒ optional Rect; out-of-bounds/zero spans refused. |
| Splitter | `SplitPane.new(fraction)`, `geometry(area,horizontal,min_first,min_second,divider)`, `begin/move/stop`, `adjust(delta)`, `fraction/dragging`. Consumer routes captured pointer, cancels at resize/capture loss and uses accessible increment/decrement controls. |
| Tabs | `TabDeck.new/add/select/remove/selected/selected_label/headers/group_items` (up to 128 stable ids, group 0 standalone). One grouped header has representative, group identity, count and selected state. Consumer assigns separate group trigger ids. |
| Persistent popup | `PopupMenu.new/show/close/is_open/focused/first_index/move/reveal/scroll/visible/activate`. Invalid model input leaves existing menu intact, skip disabled, max 128 choices, viewport bounded. Pointer move doesn't dismiss; close on intended selection, outside click, Escape. |
| Focus | `Ui.focus(id)` validates enabled visible registered identity; legacy keyboard, click, accessible action unchanged. |
| Scrolling | `ScrollModel.new/configure/offset/maximum/set_offset/scroll/thumb/begin/drag/stop`. f64 bounded scroll offsets, proportional thumb with min size, no timer while idle. |
| Virtual rows | `VirtualTable.new/configure/row_count/selected_index/visible/row/select/step/page`, up to 1,000,000 addressable fixed-height rows (height 8–256 DIP), at most 80 materialized rows by default. Expose visible rows with bounded UIA buttons/toggles, no offscreen nodes. Scroll doesn't move selection. |
| Form controls | `Slider.new/percent/set_value/fraction/set_fraction/adjust/begin/drag/stop`; exact integer step divisions, explicit capture. `ChoiceSelect.configure/selected/label/options/choose`, validates and retains prior state on invalid input. `ConfirmDialog.show/resolve/take_result` only one result, yes and cancel distinct. |
| Files | `choose_file(save,initial_directory,extension)` returns FileChoice {kind,path}; 1 selected, 0 canceled, -1 failure, bounded UTF-8/UTF-16 and alphanumeric extension. OS common dialog on owner thread, no recent-list addition flag, no path read/write until application decides. |
| Workspace settings | `WorkspaceState.encode/decode/save/load`; KUIWORK1 six canonical bounded numeric settings, max 4096 bytes, atomic fs.Draft commit. No filenames/document text inside state. Example save guard refuses untrusted malformed existing target. |

## Workbench executable

`toolkit.exe` demonstrates a native Windows workspace: grouped tabs (11-member stack and separate stack), responsive split and grid, 10k generated records and captured scrollbar, density combo, slider, genuine modal confirmation, open/save/reload. Row entries are synthetic, not files from your PC.

`toolkit.exe --workspace "example.kuiwork" --dialog-dir "path-to-test-directory"` enables explicit path state; the picker is still explicit and no autosave. Save writes only the chosen or authorized workspace path. Reload invalid files leaves active controls/state intact and refuses silent overwrite of an untrusted file. Closing the workbench has no hidden background process.

Tab/popup use accessible existing Button/Toggle patterns with stable ids; list rows register only visible toggles. Modal composition publishes only its controls to UIA, traps input via the app event router, cancels on Escape and restores focus. KUI-23 adds opt-in native Tab/TabItem with Selection/SelectionItem and explicit Ui.blur() for custom-painted consumers; this existing high-level toolkit still uses Button/Toggle until adopted. KUI-25 adds native consumer-painted List/ListItem Selection/SelectionItem for empty or multiple selection and visible-card collections; host owns selection and budget. [Selectable collections](canvas-selection-accessibility.md). ExpandCollapse, RangeValue, Table/Grid/Scroll and global document TextPattern remain future work. [Tab accessibility](tab-selection-accessibility.md). UIA actual actions and keyboard are validated; screen-reader certification and full IME are not claimed.

## Acceptance gates

- Foundation: hardware target on Windows, no embedded web browser; primitives, affine composition, bounded clip scopes, text, alpha images, device recovery, idle no frame polling, multiwindow and owner-thread ABI.
- Toolkit prototype: responsive tracks/grid, splitter, tabs/popup, list virtualization, captured scroll, form state, modal, explicit file picker, guarded workspace save/restart; physical GUI tests and independent consumer.
- Production/Anvil migration is a separate gate: advanced UIA and live IME/clipboard, accessibility/manual screen-reader pass, international text, advanced docking/tab reorder, app-specific persistence and crash recovery, sustained stress, security and actual equivalent Anvil workload. No changes to Anvil in this cycle.

The Tauri benchmark fixture in `qa/tauri-compare` is isolated from the library: the KovaUI package has no WebView or Rust dependency. See benchmark notes for matched scenario and limitations.
