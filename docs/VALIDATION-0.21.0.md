# Validation 0.21.0

Windows 11 x64, Kova 0.3.3, Direct2D hardware renderer. 84/84 model tests; native GPU/image/window/cache, 10 pixel equivalence cases, recovery, frame scheduling, wrap, UIA queue, input and styled DirectWrite QA passed. Private WindowStation unavailable (Win32 5); desktop clipboard untouched.

Actual GUI with local clipboard: 1 MiB of repeated text, varying block styles, exact file hash after cut/paste and two undo/redo operations. History payload 66,564 bytes total (64 KiB scenario unchanged at 262,144). Full cut 48 ms, paste 46 ms including GUI polling; idle 5 s CPU measured 0%, working set 55.707 MiB, private commit 48.277 MiB, one run. Packet-incompressible data rejected with old clipboard intact. Payload is not process RAM.

See [raw result](benchmarks/0.21.0-document/gui-compressed-history.json).
