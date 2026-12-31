# Validation 0.36.0 — reusable preview bitmap and measured pilot memory

Windows 11 x64, Kova 0.3.3 (28519f4115b5), LLVM-MinGW Clang 23, 144 DPI, RX 9060 XT and Ryzen 7 5700X. Local checkpoint; no publication.

Build and test scripts exit 0. 113/113 Kova model tests. GPU image/window/cache, ten exact text equivalences, recovery, scheduling, wrapped/styled text, UIA queue, input and document clipboard codecs, primitive clip/affine/pixels, host window/centered labels and cancelable close passed. Private WindowStation unavailable Win32 5, interactive clipboard not accessed; no live IME claim.

Dynamic bitmap QA: invalid premultiplied alpha and length rejected, same CPU backing and handle, zero updates during active drawing, initial two bitmap creations for two real windows, two lazy re-uploads in-place after first update, repeated draw without extra upload, third reuse on later RGBA update, target reset recreates only that target's bitmap, trim/reload/release all pass. Actual BGRA half-alpha green composite verified on the client. No new throughput or app-wide benchmark for dynamic image code; counters establish reuse, not resource savings or performance under arbitrary load.

Pilot A/B evidence independently collected at 0.33.0 (not benchmark of new 0.36): [Orbita aggregate](benchmarks/0.36.0-pilot-memory/orbita-summary.json) 12 completed cases with 40,504 intervals and no gaps/discontinuities. PKMS 2 MCP ping [18 executions](benchmarks/0.36.0-pilot-memory/pkms-mcp-ping.csv) with child-only lazy commit parameter. See [UPSTREAM-PILOTS.md](UPSTREAM-PILOTS.md) for table and precise interpretation.
