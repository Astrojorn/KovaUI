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

Not yet implemented: arbitrary scene graph, permanent z-order editing, multi-selection, persistent canvas serialization, text editing embedded in cards, clipboard integration across canvas cards, spatial indexing, touch gestures, custom GPU shaders, multi-window accessibility semantics. The remaining v0.3 IME/clipboard live tests are still outstanding. See [validation](VALIDATION-0.4.0.md).

### v0.7.0 update

The historical O(N) culling description above applies to v0.4–0.6. v0.7 uses the insertion-order two-level AABB hierarchy with exact narrow-phase visibility, refit on move/resize, and preserved selected/topmost order. See [optimization](OPTIMIZATION.md); Canvas.query_stats(view) exposes diagnostic counts.


## Dynamic previews (0.36)
Create a fixed-size image once with `image_rgba(width,height,pixels)` or `image_bgra_premultiplied(width,height,pixels)` for contiguous premultiplied BGRA. Update the exact full byte buffer with `image_update_rgba(id,pixels)` or `image_update_bgra(id,pixels)` between frames. Invalid alpha/length or active draw is rejected before CPU data changes. The image handle, bounds and CPU memory accounting remain stable. Every target uploads a new revision only when visible drawing first uses it; existing GPU bitmap is reused if CopyFromMemory succeeds, otherwise the stale bitmap is discarded and recreated from backing. A resize/target reset/trim does not discard latest CPU backing. No partial subregion write or dimension change; create a replacement when dimensions change. Optional `image_upload_stats()` tracks updates, creations, reuse uploads and failures; no throughput or memory savings are implied by counters alone.
