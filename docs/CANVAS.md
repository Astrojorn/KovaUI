# Canvas and images — KovaUI v0.4.0

This preview adds a Kova-owned canvas scene and camera, with native Win32 pointer capture and Direct2D bitmap drawing. It is an independent testbed, not a rewrite of Anvil Space.

## Camera / scene

- `Camera.new()`, `scale()`, `offset()`, `to_world(view, point)`, `to_screen(view, point)`, `project(view, rect)`, `visible_world(view)`, `pan(dx,dy)`, `zoom_at(view, point, factor)`.
- Coordinates in world space and DIPs in screen space; positive zoom from 0.125x to 4x; cursor-anchored zoom preserves the world point under normal bounded conditions. Offsets and card positions are guarded to +/- 1,000,000 to prevent extreme numeric values. This is a very large canvas, not literally infinite.
- `Canvas.new()`, `add_card(id, bounds, title, color, image_id)`, `count()`, `view_camera()`, `selected_id()`, `card_bounds(id)`, `hit_test(view, point)`, `visible_count(view)`, `home()`.
- IDs are unique nonzero u32; bounds must be finite, positive size, and in supported coordinate range. ID lookup uses a map; storage order controls drawing/hit order. The active selected card is drawn last and hit-tested first, so its resize handle remains accessible while overlapping neighbors.
- `Canvas->event(event, view)`: left press/drag on card moves it; lower-right 14 DIP handle resizes (minimum 80x48 worlds), left drag on blank or middle/right drag pans, wheel zooms at cursor, capture cancel ends interaction. Historical EVENT_CLICK still represents left release for compatibility. `EVENT_POINTER_DOWN/MOVE/UP/CANCEL` and POINTER_LEFT/MIDDLE/RIGHT are new. Return true means invalidate.
- `Canvas.draw(view, theme)` in an active frame returns CanvasStats with visible cards and successful image draws. It clips to the viewport and scans the world rectangles, submitting draw calls only for visible cards, not off-screen geometry. Culling is O(N) per requested frame, not a spatial index; no per-frame timer. Titles are hidden when too small; images share native handles.

## Images

`image_rgba(width,height,pixels)` accepts tightly packed 8-bit RGBA, and `image_decode(encoded_bytes)` uses Windows Imaging Component to decode the first frame of caller-supplied encoded image data. Returns a nonzero u32 handle on success, zero on failure. The library does not open paths, URLs or download images. For local files read their bytes in the consumer and supply them to image_decode. Tested with synthetic PNG and RGBA; other WIC codecs may work but were not tested.

`image_info(id)` yields width/height (zero on invalid handle); `Rect.image(id)` draws scaled to bounds and `Rect.image_fit(id)` preserves aspect. Bool draw result indicates successful native submission. `image_release(id)` releases explicitly; `image_memory_bytes()` counts CPU backing pixels, not VRAM. Create/decode/draw/release on the owner's thread with a window open. Cards borrow the image ID; do not release it while a card requires it. Close releases all handles and invalidates them, including after device-target loss. IDs do not get reused in the process.

Limits: 16 live images, 4096x4096 max per image, 64 MiB aggregate backing-pixel storage, 16 MiB encoded input per decode. WIC decoded pixels are premultiplied BGRA and Direct2D GPU bitmaps are created lazily; target loss discards GPU copies and recreates from CPU backing on next draw. The 64 MiB cap is not a total memory or VRAM cap (driver and temporary decoder allocations are additional). Invalid format, oversized or exhausted slots return failure.

## Gallery

Run dist/v0.4.0/canvas.exe. The scene contains 10,000 generated cards, one shared synthetic checker image; drag cards, resize with the corner handle, pan blank space or with middle/right mouse, wheel to zoom, Home resets camera, Esc closes.

Historical v0.4 limits (multi-selection is added below): arbitrary scene graph, permanent z-order editing, persistent canvas serialization, text editing embedded in cards, clipboard integration across canvas cards, spatial indexing, touch gestures, custom GPU shaders, multi-window accessibility semantics. The remaining v0.3 IME/clipboard live tests are still outstanding. See [validation](VALIDATION-0.4.0.md).

### v0.7.0 update

The historical O(N) culling description above applies to v0.4–0.6. v0.7 uses the insertion-order two-level AABB hierarchy with exact narrow-phase visibility, refit on move/resize, and preserved selected/topmost order. See [optimization](OPTIMIZATION.md); Canvas.query_stats(view) exposes diagnostic counts.


## Dynamic previews (0.36)
Create a fixed-size image once with `image_rgba(width,height,pixels)` or `image_bgra_premultiplied(width,height,pixels)` for contiguous premultiplied BGRA. Update the exact full byte buffer with `image_update_rgba(id,pixels)` or `image_update_bgra(id,pixels)` between frames. Invalid alpha/length or active draw is rejected before CPU data changes. The image handle, bounds and CPU memory accounting remain stable. Every target uploads a new revision only when visible drawing first uses it; existing GPU bitmap is reused if CopyFromMemory succeeds, otherwise the stale bitmap is discarded and recreated from backing. A resize/target reset/trim does not discard latest CPU backing. No partial subregion write or dimension change; create a replacement when dimensions change. Optional `image_upload_stats()` tracks updates, creations, reuse uploads and failures; no throughput or memory savings are implied by counters alone.

## Opt-in multi-selection and marquee (unreleased)

`Canvas.new()` still has the historical single selection, blank-space pan, drag and resize policy, with no selection-vector allocation. `Canvas.set_multi_selection(true)` opts into set selection; switching either way cancels a current gesture. Turning off retains the primary card (`selected_id()`) and drops the other memberships/storage. `multi_selection_enabled()` reports the mode; an idempotent `set_multi_selection` returns false.

- `select_card(id, operation)` changes selection only (zero with replace clears; invalid ID does not alter state). `select_at(view, p, operation)` reuses the existing hit-test. `select_rect(view, area, operation)` takes screen/DIP coordinates, clips to the viewport, converts through the camera and uses the existing spatial broad phase plus exact half-open rectangle intersection (partial intersection selects). The rectangle API requires multi mode. Operations are `CANVAS_SELECT_REPLACE`, `CANVAS_SELECT_ADD`, `CANVAS_SELECT_TOGGLE`; selection-only methods return whether membership or primary changed and reject an active gesture. Empty replace area clears; empty add/toggle does nothing.
- `selected_count()`, `selected_id_at(index)` (zero out of range), `is_selected(id)` and existing `selected_id()` are allocation-free. Enumeration is stable card insertion order, independent of primary or click order. `selected_ids()` is an explicit list snapshot if needed. `selected_world_bounds()` is the union in world coordinates (null if empty); `card_bounds(id)` and `hit_test(view, p)` keep their earlier contracts. The primary is the clicked/newly selected member or last insertion in a replacement rectangle; if removed, it falls back to the last retained member. Only the primary is painted last and prioritized for an overlap hit, preserving painter/hit-test consistency.
- Plain card click replaces selection on release; Shift adds; Ctrl toggles and takes precedence over Shift. Modifiers are captured on down. Modified card drag never moves geometry or applies a click after exceeding the threshold. Blank left drag previews a rectangle, committing selection only at release; `marquee_rect(view)` provides the clipped screen preview (null when not visible). Cancel preserves the earlier set and ignores a later orphan left release until a fresh press. Blank click clears unless modified. Middle/right still pan; wheel zoom/Home retain normal behavior. Marquee does not auto-pan or select beyond the viewport.
- A plain drag must move more than 4 DIPs to explicitly move cards in multi mode. Dragging a member moves the selected group, preserving relative positions at world bounds; dragging a nonmember selects/moves that card. Resize is available for a sole selected card via its visible corner handle. No geometry changes during click, pending marquee or modified selection gestures. Cancel terminates an established geometry drag without undoing movement already performed, as in the historical canvas.

```kova
var board = kovaui::Canvas.new()
board->set_multi_selection(true)
// Add cards, route existing pointer/key modifiers through board.event(e, view), then draw.
for i in 0..<board.selected_count() {
    let id: u32 = board.selected_id_at(i)
    // Use id for an app command, with no snapshot allocation.
}
```

Implementation allocates a byte membership flag per card only in opt-in mode, plus a stable list of selected indices. Draw membership is O(1) for visible candidates; no new per-frame allocation, hit-test scan or polling. Region commit uses the existing AABB traversal and an explicit temporary list of hit indices; additive/toggle commits rebuild the stable order from flags once (O(total cards), no geometry rescan). Group drag refits affected leaves/branches once per movement, not once per card. The gallery toggles this behavior with M; `qa/canvas-multi-interaction.ps1` uses the generated 10,000-card scene to verify actual marquee drawing, stable membership, no geometry change from selection/cancel, explicit group movement, clearing and default restoration. Unit tests cover Shift/Ctrl, world/screen coordinates, half-open bounds, 10,000 selections, new card insertion and spatial refit across branches.

## Reusable visibility enumeration for external renderers (unreleased)

The built-in Canvas renderer, `visible_count(view)` and external `visible_into(view, mut output)` now share one checked viewport and exact spatial iterator. Entire AABB nodes fully contained by the viewport can yield contiguous ranges without narrow-phase card tests. The order is the insertion Z order of intersecting cards, except the current selected primary is emitted last if visible, just as it is painted last and prioritized by hit-test. All other selected cards remain in insertion order. Rectangles are half-open: touching viewport edges alone is not visibility. `view` is screen-space DIP and the camera determines the world rectangle; translating the screen viewport alone is not a world pan.

`CanvasVisibleBuffer.new()` starts with no allocation. `buffer->reserve(max_entries)` explicitly grows the logical capacity (up to `CANVAS_VISIBLE_MAX = 1,000,000`); call during scene setup/structural changes, outside hot render loops. A smaller request retains the existing room; a larger than maximum request returns false without changing the buffer. Reserve initializes fixed slots; queries overwrite those slots by index and reset only the logical written count, while clear retains all storage. No query can grow or allocate. `capacity()` is the logical bound, not a report of allocator bytes.

`Canvas.visible_into(view, mut buffer)` returns `CanvasVisibleResult { visible, written, overflow, valid }`. `visible` is the exact total, even when truncated; `written` is how many entries are available via `buffer.len()` and `buffer.entry(i)`. Each `CanvasVisibleCard { id, index }` contains its stable ID and insertion index (zero-based). Out-of-range `entry()` returns null. The buffer contains an immutable-by-interface snapshot of references for this query; recompute after camera/selection/scene changes. No new allocation or unconditional full-scene scan is required, including overflow; dense views naturally emit every visible entry. If the buffer is insufficient, it contains the deterministic ordered **prefix**, possibly omitting the last (primary) entry. Do not mistake partial results for full rendering; use `visible` to reserve enough room outside a hot frame or use another fallback. Invalid/degenerate/nonfinite viewport or world geometry clears old entries, sets `valid=false`, and returns zero counts without mutation. An empty valid viewport query returns valid=true, zero counts.

```kova
var visible = kovaui::CanvasVisibleBuffer.new()
// Once when scene data changes; never required during ordinary frame queries.
visible->reserve(board.count())
let result = board.visible_into(view, mut visible)
if result.valid && !result.overflow {
    for i in 0..<visible.len() {
        let card: ?kovaui::CanvasVisibleCard = visible.entry(i)
        if card != null {
            // Use card.index to look up matching external scene data and paint in order.
        }
    }
}
```

`Canvas.update_card_bounds(id, bounds) bool` lets an external model synchronize a card's world geometry without rebuilding the index. It validates the same limits as `add_card`, rejects an unknown ID or an active Canvas pointer gesture, and refits the affected leaf and branch only when geometry changes. It preserves ID, insertion order, selection, camera and title/image metadata. No scene allocation is required for the update. Existing move/resize/group drag paths continue refitting automatically. The Canvas currently has no public removal/reordering API: rebuild/replace its index on structural deletion/reordering; additions preserve earlier indices.

Six deterministic Kova regression groups compare full ordered results against a separately scanned linear reference in sparse and fully dense 100/1,000/10,000 card scenes; they cover multi-selection primary order, viewport/camera zoom/pan extremes, move/resize/cancel, external bound refit, half-open edges, limits, invalid view, exact count under overflow, buffer reuse, and rounded positive extents collapsing to equal f32 endpoints exactly on viewport edges. `cmd/visibility_profile` is a headless Windows CLI: equally pre-reserved and initialized indexed/linear buffers, four deterministic view sizes, 2,000 queries per timed pass, three independent passes (median), alternating traversal order. It validates each entry against a contiguous independent linear reference before timing and checks output checksums. `index_candidate_tests` counts broad-phase candidates (an upper bound on exact tests; fully covered nodes can bypass them), not GPU time; dense scenes intentionally defeat spatial pruning. Run `dist/v0.36.0/visibility_profile.exe` after the normal build to reproduce a CSV. The tool opens no window, reads no user data, and measures only CPU visibility enumeration, not frame time or the consumer app.

### Headless comparison on Windows x64 (Kova 0.3.3, 2026-12-31)

Each time is the median microseconds per 2,000 visibility queries across four view sizes, not milliseconds per rendered frame. Two independent CLI runs used identical synthetic scene geometry, ordered output and checksum; the host load was not controlled. Candidate counts are the diagnostic sum across four views (upper bound on exact narrow-phase work). No comparison with PKMS actual workload, GPU or RAM is implied.

| Cards | Visible distribution | Index candidates / linear cards (4 views) | Run A index / linear (µs) | Run B index / linear (µs) | Observed speedup |
|---:|---|---:|---:|---:|---:|
| 100 | Sparse | 64 / 400 | 207 / 650 | 226 / 743 | 3.14–3.29x |
| 1,000 | Sparse | 256 / 4,000 | 619 / 6,158 | 551 / 7,189 | 9.95–13.05x |
| 10,000 | Sparse | 256 / 40,000 | 531 / 56,893 | 505 / 41,021 | 81.23–107.14x |
| 100 | Fully dense | 400 / 400 | 438 / 645 | 419 / 563 | 1.34–1.47x |
| 1,000 | Fully dense | 4,000 / 4,000 | 5,003 / 8,542 | 3,974 / 5,610 | 1.41–1.71x |
| 10,000 | Fully dense | 40,000 / 40,000 | 48,790 / 69,070 | 41,600 / 56,224 | 1.35–1.42x |

Sparse fixtures exploit spatial pruning; all-visible dense fixtures cannot prune cards but covered nodes avoid individual rectangle intersection checks. Arbitrarily scattered/overlapping content and partially covered nodes may yield different relative costs; the linear fallback remains a useful baseline. Reserved output size depends on the explicitly chosen maximum entries, not visibility density; neither query loop allocates.
