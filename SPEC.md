# KovaUI technical specification

Goal: independent native UI library in Kova, starting with a narrowly scoped Windows x64 preview. Pure Kova geometry and public state API; native C boundary for window messages, Direct2D and DirectWrite. No embedded web engine, background service or network.

Version 0.1.0 acceptance: build on Kova 0.3.3; hardware render target, text, rounded shapes, click, wheel and keyboard interaction; 10,000-item fixed-height virtual list; close releases window/GPU and permits reopen; deterministic geometry tests; runnable gallery and docs. Scope does not include a full replacement of any existing app, UI Automation or rich editing, and there is no migration of Anvil Space or Astro Overlay.

Rendering contract: draw on WM_PAINT after invalidation, no animation/timer loop. The host owns D2D/DirectWrite COM objects; release target on device loss and request redraw. Coordinates are DIP; no user input passed to shell. Bound text size and clip depth. Use explicit status codes, no software fallback in preview. Call native API only from opening thread.

Benchmark: report CPU, memory and elapsed time with conditions; don't equate executable size to resident RAM or assume performance across platforms. See docs/VALIDATION.md.

Version 0.2.0 acceptance: deterministic fixed/weighted automatic layout, reusable Kova components and themes, stable focus IDs, click and keyboard action routing, real gallery and external consumer import. Preserve GPU-only native backend, one-window limit, original API and v0.1.0 artifacts. No text editing, IME, UIA or canvas migration in this step.

Version 0.3.0 acceptance: bounded single-line Kova edit state with UTF-8 grapheme boundaries, selection, undo/redo, DirectWrite hit testing and native input; explicit clipboard and experimental IME support with limitations documented. Native GUI and prior regression tests, separate consumer, no clipboard mutation during automated tests. No rich editing, canvas, UIA or other application migration.

Version 0.4.0 acceptance: native Kova canvas camera, bounded zoom and pan, pointer capture, selection, card drag/resize, visible-world culling, WIC image data decoding and shared Direct2D bitmap handles with CPU backing limits. Test 10,000 synthetic cards, actual UI interaction, GPU/image resource cleanup, previous regressions and external consumer. No application migration, UIA, persistence or full spatial index in this step.

Version 0.5.0 acceptance: up to eight top-level native windows, independent render targets and event routing, session-shared CPU image resources and per-target GPU bitmaps; native menu commands and basic UI Automation semantics (buttons, checkbox/toggle, field names/focus). Validate with a separate Windows UI Automation client, all previous regressions, bounded/stale IDs, close/reopen, and resource cleanup. Full editor accessibility, screen reader validation, persistent menus/dynamic menus and other-platform backends remain outside this preview.

Version 0.6.0 acceptance: independent Kova performance benchmark for a deterministic 10,000-card scene, normal/dense pan; bounded warmup and load, repeated fresh-process startup, idle and cooldown, software event-to-EndDraw and external post-to-ack latency, process CPU/memory and optional local Argus GPU/VRAM metrics. Preserve raw frame/resource/latency samples and hardware metadata. Report submission rates, not display FPS; no unmeasured cross-framework comparisons or changes to other apps.

Version 0.7.0 acceptance: insertion-order hierarchical AABB culling with exact results, bounded incremental movement/resize refit and reverse hit-test; immutable bounded DirectWrite label layouts by exact geometry/text/format keys with safe fallback and session cleanup; reference-oracle and cache lifecycle tests, isolated profile (10k/100k scenes and bypass/cache text) and matched before/after benchmark. Retain existing APIs, visual behavior and event loop, no claims beyond measured conditions.

Version 0.8.0 acceptance: investigate pre-load private commit via controlled cache-on/off samples, expose and bound native resource lifecycle, skip redundant resize, release minimized targets and lazily recover, test exact cleanup and target recreation through real window operations and separately injected EndDraw result. 120-second event-driven multi-window resource churn and external process telemetry; preserve all prior APIs, hardware-only renderer, and documented limits. No claim of real device removal or proof of zero leaks.
