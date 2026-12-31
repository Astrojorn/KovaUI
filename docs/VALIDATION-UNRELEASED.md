# Validation — unreleased local checkpoint (0.36.0 source, 8db86fc)

2026-12-31, Windows x64, Kova 0.3.3, LLVM-MinGW. This is the source checkpoint after the 0.36.0 local package, **not a new version/release**, nor a rerun of all native/interactive examples. No publish, no real clipboard, no visible GUI opened. Revalidation executed into a fresh ignored test-output directory, preserving release artifacts.

## Model and native QA

| Change | Local source commit | Recorded model suite |
|---|---|---:|
| KUI-15 reusable rich spans | 11387b08bc627a45d68485856ca2591f6206c24f | 136/136 |
| KUI-16 static UIA Text + LiveRegion | 0cd029caf1988d8841a469233ec5f7be7accd07a | 138/138 |
| KUI-17 compact label/status | bf227b4ee2f6b5c7c56bf493d4067da2c656a66f | 140/140 |
| KUI-18 additive Alt and single cancel rollback | 8db86fc55d1344154f371a6226ed95ef6430bb38 | 144/144 |

Revalidation at 8db86fc:
- Kova release model suite: 144/144, exit 0.
- Native rich spans WIC/DirectWrite **offscreen**: red 106, green 71, blue 258, default ink 931; three wrapped lines and three selection rectangles in its synthetic string. B/I/underline/strike/monospace/foreground, grapheme mapping, caret/hit/selection, wrapping/gpu-independent handles, rectangular clip, per-target palette reuse/eviction and legacy cache isolation pass. Pixels are fixture ink counts, not speed or general font fidelity.
- Native compact static label WIC/DirectWrite **offscreen** (14-DIP font, 18-DIP row): 96 DPI legacy 349 → compact 638, reference 638 ink pixels; 144 DPI legacy 791 → compact 1317, reference 1337 (98.5%). Measured line 18.62 DIP, so recommend row >=19 DIP (or more for padding); physical 14-pt font is 18.667 DIP, line 24.83 DIP, clipped in 18 by design. Do not promise arbitrary short rows fit.
- Static Text/LiveRegion **headless provider**: role/name/focus/pattern/privacy/runtime IDs and 128-node bound, 129 Name, 130 live and 257 setting events across targeted changes plus full snapshot stress; duplicate/init/revoke silent, exit 0. These stress counters differ from prior external COM test (2 Name and 2 LiveRegion events for two user-visible changes with zero duplicate Name events), which **was not rerun now**.
- Native modifier test: all 8 additive Shift/Ctrl/Alt combinations, queue from owning message thread, hidden noninteractive HWND, thread keyboard state restored; no global input.
- Legacy text pixel equivalence: 10/10 cases, zero differing bytes.

Sources: qa/rich-spans-test.c, qa/compact-label-test.c, qa/static-text-provider-test.c, qa/modifier-bits-test.c, qa/text-equivalence.c and test.ps1 (full suite can open GUI, not executed here). See [API](API.md), [Editor](EDITOR.md), [Windows](WINDOWS.md), [Modifiers/cancel rollback](windows-modifiers-cancel.md), [Components](COMPONENTS.md) and [pilot reports](UPSTREAM-PILOTS.md).

## Limits and next checks

The standalone native 0.33 fixture comparison remains historical; app measurements from PKMS 2 are independent workloads. No new toolkit-wide FPS, CPU/GPU, VRAM, build-time or memory superiority claim. Real screen-reader announcements, styled editor IME/clipboard, live multi-DPI native UI, high-load interaction and sustained soak still need dedicated matching procedures. The native APIs remain opt-in with legacy defaults; lossless Markdown, revision/undo, snap/save, focus routing and non-sensitive UIA exposure are consumer responsibilities. Windows x64 only in these results; do not assert other targets or production readiness.
