# Validation 0.28.0

101/101 release unit tests, native build, actual app-shell GUI UIA buttons Narrower/Wider, divider capture drag, resize below min constraints then restore, clean close. Ratio 320 → 370 → 320 → 389; idle 3.002 s CPU 0.00% measured; total working set 44.879 MiB/private commit 66.238 MiB. [Raw sample](benchmarks/0.28.0-toolkit/gui-layout.json). Weighted min/preferred/max, capped redistribution, bounded grid spans, impossible min sizes explicitly compress and never overflow. No production Anvil changes.
