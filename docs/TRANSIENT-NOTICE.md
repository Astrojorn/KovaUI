# Event-driven transient notice

TransientNotice.new() keeps a monotonic deadline for one visible notification. Observe a new message with monotonic milliseconds and duration (1–60000). Re-observing the same text on every paint does not extend the deadline. Empty messages clear the visible notice; explicit clear() permits a later repeated message. Call visible(now) and remaining_ms(now) during layout, combine that remaining delay with the host's other one-shot schedule_frame needs, and stop scheduling when zero. This is a pure presentation timer, not a native notification service, alert/polling thread, permissions API or persistent log.

Example: Anvil uses 3200 ms ephemeral toast; the port can now expire a message without a permanent status ribbon or idle draw loop. A host owns message semantics, alerts, accessibility text, and whether to retain diagnostic/error state separately. No clock read or HWND inside this helper.

Validation: selected field/timer model test 1/1, check. Invalid durations/overflow and unchanged-paint behavior tested; no GUI or benchmark rerun.