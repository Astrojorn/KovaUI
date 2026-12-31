# Real application feedback — 0.34.0

## KUI-01 — clipped control text (PKMS 2)

Observed with default theme: a normal button 36 DIP tall with 12 DIP padding on all sides yielded only a 12 DIP text rectangle for a 15 DIP font. Text such as "Próximo" lost its lower glyph portion. This is a toolkit defect; fixed without modifying the app's hit geometry or general Rect.inset behavior. The widget's control_label_bounds keeps horizontal padding/reserved icon space and 2 DIP border room vertically. Rect.label_centered uses actual DirectWrite layout metrics, draws immutable cached layouts and clips to the content area. Existing top-aligned label behavior is unchanged. Both cache hits and temporary layouts follow the same positioning.

Windows 11 x64, 144 DPI, actual hardware render target; test string "ação gyp", 15 DIP. Own test HWND pixel scan: dark reference 22 px / old clipped 11 px / fixed 22 px; ink pixels 748 / 333 / 748; light 22 / 11 / 22, ink pixels 652 / 292 / 652. This is pixel coverage of the **single tested string**, not universal typography/IME certification. Pure model regression checks default light/dark themes with 32, 36, 40 and 48 DIP heights. Other scales and very short controls remain physically limited.

## KUI-02 — integrate with an existing native renderer (Órbita)

The Órbita 0.4.0 experiment needed a local backend extension to draw in its own Win32 editor. The previous KovaUI API owned each window itself. This checkpoint adds a render-only adapter.

- `host_attach(hwnd: usize)`: opaque same-thread, same-process Win32 window handle; a normal, non-layered HWND with a non-empty client area. Only one session, cannot mix owned and borrowed windows. A private window property detects stale/destroyed HWND identities.
- Draw as usual with `begin_frame`, shapes/text/images, `end_frame`. Host owns painting schedule and all input, and handles target recreation reports. Actual DPI and client size are checked on each frame; zero/minimized client releases the target without drawing.
- `host_detach()`: outside a frame, release GPU target, images, fonts, layout cache, factory and toolkit session. Does not close, rename, subclass or change the host window's DPI policy or WndProc. `close()` is safe on a borrowed window between frames and does not destroy it. `window_close`, UIA, input, clipboard, native menus/dialogs, scheduler and next_event are unavailable in this mode; host handles them. The host must detach before destroying the window and must not destroy it mid-frame; unexpected destroyed host between frames is detected; detach remains supported.
- QA uses a new synthetic window: wrong-thread/invalid/layered HWND denied, nested attachment denied, native-window APIs and clipboard denied, caller WndProc and title intact, actual resize and injected target recovery, multiple attach/detach and destroyed host, and owned-window mode afterwards. No app-specific code imported.
- This API is not an alpha-composited layered overlay, and does not change the Órbita release. The previous tested GDI winner remains recommended until an equivalent retest.

## KUI-03 — retained memory investigation (open)

Órbita v0.4.0 isolated comparison of GDI vs KovaUI v0.33 editor on a synthetic 120 FPS Direct3D fixture (3 alternating pairs; unchanged native overlay/capture). Total resident MiB 34.35 vs 54.20 with editor open; private commit 48.63 vs 79.31; after close commit 43.61 vs 66.22 (paired median difference 22.52 MiB). Open 17.6 vs 81.7 ms. CPU cycles during interaction 33.31 vs 29.25 million/s. FPS accuracy was essentially unchanged. The extra private commit is not proof of live heap leakage: allocator, graphics driver and loaded libraries may retain address space after resources are released. The comparison did not measure full replacement of the overlay. Host attach/detach makes lifetime auditable; **this version does not demonstrate lower residual memory**. Next: long-run isolated allocation trace and matched A/B with the documented process-local mimalloc eager-commit profile, then optimize verified hotspots.

## KUI-04 — cancelable close request (implemented in 0.35)

PKMS 2 identified that the toolkit traditionally destroys its owned HWND on WM_CLOSE before delivering EVENT_CLOSE. This was legacy behavior, not a new regression. The application can now opt in:

1. Open an owned window, retain the nonzero window ID, and call `window_defer_close(id, true)` outside a drawing frame.
2. On `next_window_event()` with `EVENT_CLOSE_REQUEST` (18), the window remains live; `window` is its stable ID and `event.value` is a positive serial. Repeated WM_CLOSE while this request is pending is coalesced.
3. Validate/save the application's own data or display a modal. Call `window_resolve_close(id, u32(serial), false)` to cancel (window and draft remain), or true once safe to destroy. The application owns the draft and save. A stale serial, wrong ID, or action during drawing is rejected without mutation. You may leave the request pending while the app awaits a decision.
4. Default owned-window behavior is unchanged unless explicitly enabled; intentional `close_window(id)` and `close()` remain force-close operations, revoking the request. Borrowed render-only windows never receive toolkit close requests. Do not disable deferral while pending; resolve first.

Native QA on two independently owned windows: repeated close, serial freshness, wrong window, draw guard, cancel/render, accept, last-window forced close and default legacy path all passed. This is the reusable toolkit primitive; the pilot must still integrate its own draft/recovery policy.

All changes are upstream in KovaUI; no original app data was modified. Report new reusable defects with a minimal reproduction, current version, observed result, independent test and app-specific vs toolkit distinction. Keep pilot dependencies pinned until a new checkpoint is verified.
