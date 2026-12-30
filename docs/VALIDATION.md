# Validation — v0.1.0

Local test, 2026-12-30; Windows 11 x64, AMD Ryzen 7 5700X (16 logical processors), AMD Radeon RX 9060 XT, 150% DPI (144), Kova 0.3.3, LLVM-MinGW Clang 23.

- Release build succeeded.
- Unit tests: 5/5 passed (half-open hit test, inset, list range, end clamp, invalid viewport).
- GPU smoke: hardware Direct2D target creation, one successful frame, close, reopen, one successful frame, close: passed.
- GUI interaction test: actual gallery pointer selection, accent toggle, wheel scroll + selection, arrow-key selection, Escape shutdown: passed.
- Gallery initial window detected after 323 ms (50 ms polling, not first-paint time).
- Ten-second foreground idle sample after interactions: 0.00000% of total CPU capacity at reported precision, 58.770 MiB resident working set, 73.578 MiB private committed bytes. This is one short sample, not an assertion of zero actual CPU cost or a cross-framework comparison.
- The sample measures the gallery process, not the whole system, GPU memory or display compositor. GPU usage, frame latency and VRAM were not measured. A forced hardware render target succeeded.

No Linux/macOS/ARM64 test, multi-monitor migration, comprehensive accessibility testing, sustained stress test, GPU-driver reset or design-system audit performed. The software is a technical preview.

Reproduce with `test.ps1` and `qa/interaction.ps1` on a compatible Windows machine.

External-package import test: qa/consumer built and presented a hardware frame, then exited with status 0.
Final GUI executable: 177152 bytes (173 KiB); SHA-256 24ee6a0f99fa15ad220f58b2e2ca542c45889832679768f1158a19929fb83005. Static PE imports d2d1.dll, DWrite.dll, and Windows runtime components only.
