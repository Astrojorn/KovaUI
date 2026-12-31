# Windows pointer modifiers and single-card gesture cancellation

## Reproduction from source

The previous Win32 event sampler encoded Shift=1 and Ctrl=2 only, so the host could not distinguish Alt during movement or release. A single-select canvas move/resize accumulated bounds into the scene; POINTER_CANCEL merely reset mode, leaving those bounds. A host could then accidentally persist them as a completed drag. The legacy canvas visibility regression intentionally relied on that behavior.

## Compatibility-preserving changes

- MOD_ALT = 4 is additive; existing Shift/Ctrl bits unchanged. The Windows native adapter samples GetKeyState(VK_MENU) with Shift/Ctrl on the owning message thread when enqueueing normal events, not GetAsyncKeyState or a polling timer. Existing native system-key/menu behavior unchanged. Accessibility text event's serial field continues to use its existing event-specific encoding.
- Canvas->set_single_cancel_rollback(true) opts into fixed single-select geometry transactions. It returns false while a gesture is active. Default false preserves legacy behavior, including canceled pan retaining camera offset.
- Snapshot only the selected card ID and original Rect at press, no vector/heap allocation. Move/resize preview remains live. Cancel restores Rect and refits spatial index; source snapshot cleared on successful release. Home and transition from single to multi cancel the opted-in geometry preview. Stale left release after cancellation is ignored until fresh left down so another card cannot be accidentally selected.
- Multi-select group rollback is not altered; host remains responsible for its current transaction lifecycle. This toolkit never writes application data.
- Host integration: set option at Canvas.new construction/rebuild; on EVENT_POINTER_CANCEL do not call a save operation even if selection/camera changed. Validate transaction revision before committing genuine release. Alt should gate optional app snapping at pointer-down and every move/release, not only keydown.

## Verification

- kova check, test.ps1 -SkipGpu: 144 unit tests all pass (four added checks including move/resize restore, index hit geometry, repeated orphan releases, successful release, Home, transition, legacy behavior, pan, additive modifier operation).
- Native qa/modifier-bits-test.c: eight combinations of additive Shift/Ctrl/Alt tested using the isolated message thread keyboard state, one hidden noninteractive HWND, real native signal_event_for path and queued event fields. Restores thread state; no input injection, real keyboard or cursor motion.
- Full GUI/hardware checks are not claimed in this report; they require a separate available GUI slot. Windows x64 only, no other backend changes.
