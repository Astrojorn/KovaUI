# Resource lifetime and stability (0.8.0)

## APIs

- `resource_stats()`: owning-thread snapshot of live native windows, hardware targets, GPU bitmap objects, CPU image handles, cached font/layout counts, logical CPU/GPU image bytes, target creations/losses, explicit resets, minimized releases, resize calls/skips/failures and trims. The GPU image-byte value counts the original pixel byte sizes of current bitmap copies, not driver/compositor VRAM or rendered surface size. All counters are session-scoped; invalid/closed sessions and other threads report zero.
- `trim_resources()`: between frames, clears the shared label and font caches, per-window styled-span brush palettes, and all per-window GPU image bitmap copies. Existing CPU pixels, image IDs, explicit span layout handles, windows, hardware render targets, menus and application state remain. Next use recreates bitmap/label resources lazily. Clear the caches explicitly only when suitable, not every frame; this trades an upcoming cache miss for reclaiming resources. It does not force Windows to purge the process working set or guarantee immediate process private-commit reduction.
- `reset_window_graphics(window_id)`: between frames, discard that live window's hardware target/brush/bitmap copies, invalidate visible windows and recreate lazily in the next frame. Closing or resetting a window does not release shared CPU images or reset other windows. Reject stale IDs, another thread or a frame in progress.

## Automatic behavior

Minimizing a window releases that window's GPU target and bitmap copies. Restoration requests a fresh draw and creates a hardware target lazily. Resize notifications for the current target size skip redundant Resize calls; a real resize updates the tracked dimensions or drops the target on failure. Changes during a draw defer target reset until EndDraw completes. Queued paint events for hidden/minimized windows are discarded rather than delivered as impossible frames. EndDraw pins the COM target while the call runs and avoids ending the same transaction twice during reentrant window destruction. D2DERR_RECREATE_TARGET releases the failed target, preserves shared CPU image resources, requests redraw and returns 0 as before; other failed HRESULTs remain fatal. No software renderer, system cache manipulation, driver changes, or new background timer.

## Diagnostic tools

The memory investigation compares cache-on/off native probe phases (before/after window, first draw, idle, 30 redraws, cache clear and close), sampling own-process private commit, working set, virtual commitment categories and handle/GDI counts. The optional v0.8-specific stages additionally allocate one 1024×1024 test image (4 MiB CPU pixels), draw it, trim, rebuild, minimize/restore and release. The logical GPU copy counters are separate from real VRAM. VirtualQuery regions and process private commit measure different accounting views; do not equate them.

To build and run the isolated probe with the same native adapter, from the repository:

```powershell
clang.exe -std=c17 -O2 -Wall -Wextra -DKUI_PROBE_RESOURCES qa/memory-probe.c native/win32.c native/accessibility.c -o dist/v0.8.0/memory-probe.exe -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lwindowscodecs -luiautomationcore -loleaut32 -lpsapi
.\dist\v0.8.0\memory-probe.exe off
.\dist\v0.8.0\memory-probe.exe on
```

For portable use, run the supplied diagnostic executable as `KovaUI-memory-probe.exe off` or `KovaUI-memory-probe.exe on`. The original v0.7 native probe did not define KUI_PROBE_RESOURCES and ran identical baseline stages. `qa/benchmark-memory.ps1` exercises the same v0.8 10,000-card benchmark binary with `--no-text-cache` and default cache, sampling initial idle, sending 30 window-local synthetic inputs, then sampling idle again. The matched end-to-end [benchmark](BENCHMARK.md) remains available unchanged by default.

## Stability QA

```powershell
pwsh -NoProfile -File .\qa\stability.ps1
```

This runs a bounded 120-second soak with two native windows, session-shared image and repeated transient images, target resets, window close/reopen and cache trims, checking exact object counts during every cycle and after final cleanup. An external sampler records process working set, private commit, CPU, handles and GDI/USER objects every approximately two seconds. It writes internal resource CSV, process CSV and summary JSON. For portable use, pass `-Exe .\KovaUI-stability.exe`. It opens visible test windows only and does not interact with unrelated processes.

`test.ps1` also builds a dedicated native QA binary with KUI_TEST_FAULTS, verifies real minimization/restoration/resize, close/reopen, shared image survival and the EndDraw recreation branch by substituting D2DERR_RECREATE_TARGET after a successful real hardware EndDraw. Production builds exclude the fault hook. This exercises cleanup and actual target recreation after a simulated result, not real GPU device removal or driver failure. See [validation](VALIDATION-0.8.0.md) for measured limits.

Unreleased styled-span layout handles are caller-owned CPU DirectWrite resources, bounded to 64 live handles and 4096 UTF-8 bytes / 256 runs each. Explicit release occurs outside active drawing, and session close frees remaining layouts/mapping/scratch. `resource_stats().layouts` includes both old label-cache entries and active explicit span handles; `text_cache_stats()` continues to describe the original label cache only. Per-target eight-brush span palettes are released by trim/target loss/close; temporary drawing effects are removed before returning from a span draw.
