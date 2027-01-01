# Native Slider and RangeValue (experimental)

A caller-owned integer Slider is registered as an actual native slider rather than an Invoke/Value button. UIA publishes Slider control type, RangeValue pattern, minimum, maximum, small and large changes, value and read-only. It rejects non-finite/out-of-range input, snaps to the nearest step, and never mutates the model from the UIA provider thread. An unchanged quantized request is a no-op.

## Consumer contract

- Keep the Slider across layout frames with a stable id and nonzero session (new session for replacement/another model or window lifecycle). Use a new session on modal reopen; do not reset the Slider on redraw.
- Register with ui->slider(id, bounds, name, slider, session, enabled, readonly). For existing app-owned visuals use custom_slider; its bounds are the actual input track.
- Route each local event through ui->slider_event(id, session, mut slider, input, captured, live_enabled, live_readonly). The live flags must reflect current owner authorization, not only the prior accessibility snapshot. Route before generic interaction where appropriate; consume owned events. On changed update preview; on finished commit the model as appropriate. Capture loss/cancel rolls back a pointer gesture, including its revision.
- Native EVENT_ACCESS_RANGE (32) carries a typed one-time serial. UIA dispatch checks window, id, session, native incarnation, snapshot revision, range descriptor and old value. The consuming model checks these again against its live state; no generic Invoke fallback. Never reuse caller session ids for another owner.
- Keyboard focus supports Arrow keys, Home/End and PgUp/PgDn (10 steps); pointer drag supports captured release and rollback. Read-only and disabled state cannot mutate, including queued requests.

Integer steps only; use caller-defined scaled integers for decimal domain (e.g. zoom*100). Programmatic updates must use Slider.set_value, not reconstruct an unchanged-session model. Pending queue is bounded, no global hook or visible test input. External cross-process UIA client, screen readers, actual interactive GUI and app adoption not yet validated. UIA RangeValue is a native provider contract, not a benchmark of rendering or Tauri parity.

## Validation

- Three focused Kova release tests: model revision/quantization/cancel; actual registered keyboard/custom/read-only/stale-session behavior; overlay typed ownership.
- Hidden-own-HWND C provider fixture verifies actual IRangeValueProvider, property types, invalid/no-op input, quantization, queue-only writes, stale published/current/session/incarnation, read-only/disabled and runtime identity. No visible window or focus mutation.
- Hidden A/B HWND native event fixture proves SetValue -> WM owner-thread route -> typed EVENT_ACCESS_RANGE -> ABI one-shot guarded take, including wrong window, duplicate delivery, live model changed before publish. No actual cursor/keyboard operation.
- Both C fixtures integrated into test.ps1 for future regressions.