# Raster clipboard (Windows, local-first)

This increment supplies actual PNG bytes for raster copy workflows; it is independent of the
text/document clipboard, a window/renderer, a source filename, and a filesystem.

## API

- RasterCrop.full() selects the entire source image. RasterCrop.new(x,y,width,height) accepts
  nonempty integer **source-pixel** rectangles. Invalid or out-of-image bounds are rejected,
  never clipped silently.
- raster_png_crop(encoded,crop) decodes a WIC-supported image first frame, clips and encodes
  a canonical straight-alpha PNG. raster_png_rgba(width,height,rgba,crop) accepts tightly packed
  straight RGBA and returns the same packet type. The result is RasterCodecResult with
  status and optional packet (RasterPng). Packet width(), height(), size_bytes() and
  png_bytes() expose dimensions and a copy of the bytes.
- RasterClipboard.new() defaults to process-local memory. RasterClipboard.local(limit)
  selects a smaller byte budget. write(packet,authorized) or capture(encoded,crop,authorized)
  records a canonical PNG only; read(authorized) returns a copy, clear_local(authorized)
  releases it, and generation() identifies successful local changes. Invalid, unauthorized,
  and over-limit attempts preserve the previous packet.
- export_windows(authorized) is a separate deliberate host operation, never performed by
  local copy, read, mode switch, preview, startup or teardown. On a confirmed user action the
  adapter validates/canonicalizes PNG again, checks the foreground HWND belongs to the
  calling process and GUI thread, and publishes the conventional registered Windows **PNG**
  clipboard format. Native denied calls return before global access. As normal Windows copy
  semantics, export replaces previous formats; no lossy restore attempt is made. An uncertain
  write is reported as write-unverified. No global clipboard read/clear/restore API exists
  in this increment. Some older applications require CF_DIB/CF_DIBV5 and will not consume
  PNG-only system clipboard; local PNG works regardless.

Example (host owns file access, crop geometry, action authorization, and paste semantics):

~~~kova
var clipboard = RasterClipboard.new()
let crop = RasterCrop.full()
let copied: RasterClipboardStatus = clipboard->capture(authorized_bytes, crop, true)
if copied.status == "ok" {
    let local: ?RasterPng = clipboard.read(true)
    // Host can paste local.png_bytes() into its authorized content store.
}
~~~

## Bounds and performance

Source width/height are capped at 4096, source RGBA at 64 MiB, WIC encoded input and emitted
PNG at 16 MiB (matching KovaUI image_decode input cap). Over-limit encoded output is
rejected after encoding, without installing a local packet. Format/pixel decoding may use
bounded WIC transient buffers and a memory stream; the local retained packet is at most
16 MiB. No periodic work or polling. First-frame only; no animation playback, EXIF metadata
preservation, resize/filtering, lossy conversion, or arbitrary URI/file opening.

## Validation

- Native C17 compile with -Wall -Wextra -Werror.
- Two Kova release focal tests: canonical local PNG, generation, invalid crop/input
  preserving prior packet, quota, and native denied system write.
- Headless qa/raster-codec-test.c independently decodes generated PNG to compare exact
  straight RGBA bytes for opaque/semitransparent pixels and a 2x2 -> 1x2 crop; also
  checks overflow bounds and denied native ABI. No HWND was created, and no authorized
  Windows clipboard operation was executed. Windows publication behavior remains
  unverified interactively; host opt-in testing can be done separately.
### Headless encoded dimensions
Use raster_image_info(encoded) -> RasterImageInfo(status, width, height) for first-frame source pixel dimensions before choosing an integer crop. Validated bounds match the codec (input <=16 MiB, each side <=4096, 64 MiB RGBA extent). WIC opens the memory stream and asks frame GetSize; no explicit pixel buffer, encoder, renderer slot, HWND, global clipboard, URI or filesystem path. WIC-internal work remains codec-dependent. Invalid/over-limit input returns invalid-image and zero dimensions; unavailable WIC returns codec-unavailable. Metadata success does not validate complete compressed pixel data and must never authorize asset publication by itself: decode/crop still required. Headless PNG/BMP and invalid dimension/oversized input native fixture; Kova focal metadata test.

### Bounded gallery thumbnail
raster_png_thumbnail(encoded, max_width, max_height) returns a canonical first-frame PNG with whole-source aspect fit, no crop or upscaling. Each requested edge is 1..256 (source limits unchanged: 4096 per edge, 16 MiB input, 64 MiB source RGBA extent). Real WIC Fant scaler runs only when needed; opaque/straight-alpha packet semantics remain. No renderer slot, HWND or OS clipboard. Host may install this small packet into its normal image cache; release it on page switch, do not decode full assets into gallery grid slots. Codec-dependent internal allocations and transient WIC source decode remain; no throughput guarantee. Metadata/thumbnail are preview only, source publication still uses original guarded validated bytes. Native solid-color 4x2 -> 2x1 independently verified, no-upscale 2x2 retains exact alpha; oversized request denied.
