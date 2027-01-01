# Validation - unreleased local checkpoint (0.36.0 source, KUI-33 5fabb60; integrated source and branch/focal release evidence)

2026-12-31, Windows x64, Kova 0.3.3, LLVM-MinGW. This is the source checkpoint after the 0.36.0 local package, **not a new version/release**, nor a rerun of all native/interactive examples. No publish, no real clipboard, no visible GUI opened. Earlier KUI-18 revalidation used a fresh ignored test-output directory; KUI-19 used its separate source worktree, preserving release artifacts.

## Model and native QA

| Change | Local source commit | Recorded model suite |
|---|---|---:|
| KUI-15 reusable rich spans | 11387b08bc627a45d68485856ca2591f6206c24f | 136/136 |
| KUI-16 static UIA Text + LiveRegion | 0cd029caf1988d8841a469233ec5f7be7accd07a | 138/138 |
| KUI-17 compact label/status | bf227b4ee2f6b5c7c56bf493d4067da2c656a66f | 140/140 |
| KUI-18 additive Alt and single cancel rollback | 8db86fc55d1344154f371a6226ed95ef6430bb38 | 144/144 |
| KUI-19 local-first plain clipboard | 9d0f0907dec5b0deedbbb2bb90753a86fccb2da0 | 148/148 |
| KUI-20 direct camera and horizontal wheel | 9b80147237628166b32e7bc1816959ad4774f256 | 152/152 release (branch + main) |
| KUI-21 key lifecycle opt-in | b2d8b14950de4e8bc66dffbff19b30c3d4219717 | 152 baseline, check branch |
| KUI-22 native span backgrounds/mixed paragraphs | 12a3d85caf9b54c62da714dc0bb3862f4ecccb56 | 155/155 release (branch) |
| KUI-23 native Tab/SelectionItem + blur | 6d2b211c2206d294d69c5468716d128bab6334b8 | 2/2 focal release of 157 registered (branch; not full suite) |
| KUI-24 actual rich UIA geometry | 9f08c33312ab673bffac7e31b3f0a9a0c8787e6e | 2/2 focal release branch; 159 registered integrated |
| KUI-25 List/ListItem multiselection | 76b66a35bd796be73b1e2f9e7a0cb7c1b00c13be | 1/1 focal release of 158 branch tests; 160 registered integrated (159 +1) |
| KUI-26 native Menu/MenuItem | c690998d2d5acce4975aaa3512300baae7f3797f | 2/2 focal release of 162 registered (160 +2); branch, not full suite |
| KUI-27 native OverlayScope | 17541566d4c859c1cf8e80d1eda1295d0062ecfe | 3/3 focal release of 165 registered (162 +3); branch, not full suite |
| KUI-28 native cursor shape per window | 6e177496caf2a3851efeb35cb3c5414ae4c345d0 | native hidden focal + check; no new model / prior KUI-27 3/3 not rerun |
| KUI-29 ActionIdSequence | 2a56b55c6bcf98d9293956e3112f602ad5a15895 | 2/2 focal of 167 registered; check, no new native suite |
| KUI-30 RasterClipboard | 89f55ee | 2/2 focal of 169 registered; C17 headless WIC |
| KUI-31 styled paragraphs | fa34c61 | two focused native hidden groups, no model rerun |
| KUI-32 raster_image_info | ca75657 | 1/1 focal of 170 registered; existing WIC fixture extended |
| KUI-33 raster_png_thumbnail | 5fabb60 | 1/1 focal of 171 registered; existing WIC fixture extended |

Earlier native/model revalidation at 8db86fc (not rerun at KUI-19):
- Kova release model suite: 144/144, exit 0.
- Native rich spans WIC/DirectWrite **offscreen**: red 106, green 71, blue 258, default ink 931; three wrapped lines and three selection rectangles in its synthetic string. B/I/underline/strike/monospace/foreground, grapheme mapping, caret/hit/selection, wrapping/gpu-independent handles, rectangular clip, per-target palette reuse/eviction and legacy cache isolation pass. Pixels are fixture ink counts, not speed or general font fidelity.
- Native compact static label WIC/DirectWrite **offscreen** (14-DIP font, 18-DIP row): 96 DPI legacy 349 → compact 638, reference 638 ink pixels; 144 DPI legacy 791 → compact 1317, reference 1337 (98.5%). Measured line 18.62 DIP, so recommend row >=19 DIP (or more for padding); physical 14-pt font is 18.667 DIP, line 24.83 DIP, clipped in 18 by design. Do not promise arbitrary short rows fit.
- Static Text/LiveRegion **headless provider**: role/name/focus/pattern/privacy/runtime IDs and 128-node bound, 129 Name, 130 live and 257 setting events across targeted changes plus full snapshot stress; duplicate/init/revoke silent, exit 0. These stress counters differ from prior external COM test (2 Name and 2 LiveRegion events for two user-visible changes with zero duplicate Name events), which **was not rerun now**.
- Native modifier test: all 8 additive Shift/Ctrl/Alt combinations, queue from owning message thread, hidden noninteractive HWND, thread keyboard state restored; no global input.
- Legacy text pixel equivalence: 10/10 cases, zero differing bytes.

Sources: qa/rich-spans-test.c, qa/compact-label-test.c, qa/static-text-provider-test.c, qa/modifier-bits-test.c, qa/text-equivalence.c and test.ps1 (full suite can open GUI, not executed here). See [API](API.md), [Editor](EDITOR.md), [Windows](WINDOWS.md), [Modifiers/cancel rollback](windows-modifiers-cancel.md), [Components](COMPONENTS.md) and [pilot reports](UPSTREAM-PILOTS.md).


Revalidation of KUI-19 (implementation source 3babb1e, integrated 9d0f090):
- Kova check and 148/148 tests in debug and release; four new local transport/authorization tests, including ABI denial with authorized=0 before any Win32 clipboard call.
- C17 Clang `-Wall -Wextra -Werror` compilation of native/plain_clipboard_win.c passed. Local Unicode/CRLF, strict UTF-8/limits, sequence and explicit clear are tested. No authorized global clipboard read/write, no visible window and no real clipboard access.
- CF_UNICODETEXT opt-in requires foreground own-process PID/handle and explicit consumer command. Bounds 64 KiB default / 1 MiB max; no legacy editor change or app-specific marker. `write-unverified` covers uncertain publication. Authorized system operations, delayed rendering and contention remain unverified; isolate an independent synthetic desktop for future QA. No new performance claim. [API/limits](PLAIN-CLIPBOARD.md).

KUI-20 branch evidence (integrated main model rerun after benchmark: kova check and kova test --release 152/152, exit 0; native/19-example checks remain branch evidence):
- Kova check and 152/152 release model tests (+4). 19 executables compiled in release, none launched.
- Synthetic 4096-card scene direct endpoint (x=220.034843, y=110.452962, zoom=.104529617), viewport origin and fit padding checked f32 against independent f64 oracle; visible IDs compared with linear scan. Geometry/selection/rollback state, idle guard, legacy floor/limits and signed wheel calibration covered.
- Native hidden, noninteracting owned HWND wheel regression at simulated 96/144 DPI: signed fractional horizontal events, vertical compatibility, opt-in, per-window purge, invalid ID/argument and draw guard; existing eight modifier masks also passed. No visible GUI, hardware/user input or clipboard access.
- Host still decides camera policy and wheel calibration. No app parity or performance claim, nor confirmed physical/matched WebView2 input. [API/evidence](direct-camera.md).

KUI-21/22 branch/focal evidence (combined integrated main kova check exit 0 at 09:06 BRT; full 155-test release suite not repeated by request):
- KUI-21 native hidden two-window fixture `qa/key-lifecycle-test.c`: branch 5f1f18a check and 14/14 native checks for KEY_UP/CANCEL, additive repeat, focus/hide/cancel and disable purge, invalid/active draw guard. No global input/focus changes; no new Kova model test. [Contract](KEY-LIFECYCLE.md).
- KUI-22 implementation branch 72877a8: check and 155/155 release (+3), actual offscreen WIC span decoration background red441/blue1345, selection278/glyph225, clip745, native caret x0/3.99/7.98, legacy rich WIC unaffected. External Kova hidden borrowed consumer release build + exit0: mixed align, empty/wrap, global byte/y caret/hit/selection and 63-slot exhaustion rollback. No visible GUI, clipboard or physical input. [Contract](SPAN-DECORATION.md).
- 48 mixed LF paragraphs / 64 shared native slots and 4096 bytes bound. Geometry is real but rich TextPattern geometry/screen mapping/provider integration is a separate pending consumer task. No app parity, performance or production/accessibility claim.
## Limits and next checks

The standalone native 0.33 fixture comparison remains historical; app measurements from PKMS 2 are independent workloads. No new toolkit-wide FPS, CPU/GPU, VRAM, build-time or memory superiority claim. Real screen-reader announcements, styled editor IME/clipboard, live multi-DPI native UI, high-load interaction and sustained soak still need dedicated matching procedures. The native APIs remain opt-in with legacy defaults; lossless Markdown, revision/undo, snap/save, focus routing and non-sensitive UIA exposure are consumer responsibilities. Windows x64 only in these results; do not assert other targets or production readiness.

- KUI-23 implementation branch b093dec: Kova check, widgets release build, 2/2 focal tests of 157 registered, hidden synthetic HWND COM roles/parent/siblings/selection/immutable requests/blur/disabled and stale rejection, and prior native TextPattern action regression. Main source 6d2b211 integrated; KUI-22 previous full 155/155 not re-run. PKMS adoption 7073170 has check/build only. External UIA client and Narrator/visible replay remain pending. [Contract](tab-selection-accessibility.md).

- KUI-24 branch bcb6bfd: Kova check, 2/2 focal release tests (157 registered on its branch base, 159 integrated KUI-24); C17 Werror real decorated mixed native hidden provider and legacy action regression. Hidden visibility behavior empty/unsupported; viewport visibility simulated only in pure geometry helpers. Source/UTF16/caret/clip/hit/visible/reuse/current layout action identity/text-only fallback verified. Main 9f08c33 Kova check exit0; full release suite not repeated. Consumer PKMS 18d9017 focal 14/14, desktop build and hidden borrowed actual editor geometry fixture exit0, no external provider in borrowed host. No visible GUI, external UIA client/Narrator or real user data. Historical 155/155 KUI-22 unchanged. [Contract](RICH-ACCESS-GEOMETRY.md).

- KUI-25 branch ab16eba: Kova check, widgets release build, 1/1 focal model of 158 registered, hidden synthetic COM List/ListItem provider, real Selection SAFEARRAY, replace/add/remove, selected/focused separation, stale/disabled/no Invoke. Added one to prior integrated 159 registered tests (160 total, full suite not repeated). Main source 76b66a3 integrated. PKMS ce35054 adopted real visible cards with L1 culling/project/clip and remaining chrome budget, selection typed events and stable identity/revision guard; desktop check/build only. No real workspace, visible UI, external UIA client/Narrator or measured overhead. [Contract](canvas-selection-accessibility.md).

- KUI-26 branch 74ceb03: `kova check`, 2/2 focused release tests, native C17 `-Wall -Wextra -Werror` hidden HWND COM provider with real Menu/MenuItem hierarchy, Invoke/ExpandCollapse, session runtime identity, focus, immutable requests, disabled/incomplete/stale/reopen rejection, and prior hidden Tab/List regressions. Source integrated c690998; prior full 155/155 KUI-22 unchanged. PKMS cb0d092 scoped app adoption check/release build and 14/15 first focused run plus remaining pass after fixture relayout correction, 15/15 observed rather than a full rerun. No visible GUI, external UIA client/Narrator or real user data. [Contract](MENU-ACCESSIBILITY.md).

- KUI-27 branch de77fb6: Kova check and 3/3 focal release tests (finite/clamped anchored geometry, real Ui registry isolation, focus trap, dismiss and pointer release guard, actual trigger restoration; invalid geometry fails closed). Integrated source 1754156. Consumer PKMS 04ceb99 Space picker/new-Space modal check + 2/2 focal release + desktop release build; no visible GUI, external provider/Narrator, data mutation or user workspace. New scope uses actual Ui registration and existing D2D clip, no new UIA Window/Dialog provider or modal stack. Historical 14 native QA groups unchanged, no full suite rerun. [Contract](OVERLAY-SCOPE.md).

- KUI-28 integrated 6e17749: `kova check`, C17 native compile and two owned hidden HWND focal tests, ten standard system cursor handles, per-window independent requested state, invalid shape/window/borrowed refusal and reset. No visible window, focus transfer, pointer movement, global hooks or system cursor change in QA; no model suite rerun. KUI-27 3/3 focal and historical KUI-22 155/155 full remain previous evidence. Fifteen native QA groups accumulated. [Contract](CURSOR-SHAPE.md).

- KUI-30 implementation ef20830, integrated 89f55ee: Kova check and 2/2 focal release tests (169 registered; full suite not rerun); C17 Clang -Wall -Wextra -Werror; headless WIC independent decode verified exact straight RGBA alpha colors for 2x2 -> 1x2 crop, overflow/invalid bounds and denied system ABI. Local packet preserves prior state on rejection. No HWND, visible GUI, global clipboard or authorized global action. PNG-only explicit Windows export (own foreground calling thread/PID); no global read, DIB or clipboard restore. Input/output 16 MiB, source <=4096 dimensions and <=64 MiB RGBA, first-frame only. [Contract](RASTER-CLIPBOARD.md).

- KUI-31 branch bc929db, integrated fa34c61: check, release hidden borrowed paragraph consumer exit 0 (legacy, variable size/indent, actual caret/hit/selection, shared 64-slot rollback), C17 Werror hidden rich provider snapshot x-offset/cell pivot, simulated clipping and stale x/action identity passed. No new model suite, no visible GUI, external UIA/Narrator or user data. [Contract](STYLED-PARAGRAPHS.md).

- KUI-32 branch 6b6a342 integrated ca75657: Kova check, 1/1 focal release of 170 registered (not full suite), C17 Clang Werror native WIC PNG and BMP 3x2 metadata, 4097x1 rejected, malformed/overlength rejected, existing crop alpha pixel-exact and denied system ABI retained. No renderer slot, no explicit pixel buffer or encoder, no HWND/clipboard. Metadata is not decode proof; packet crop remains obligatory. PKMS consumer 028b6de 2/2 crop/paste model focals of 454, release build and headless probe EXIT0 on new marked synthetic lab: metadata-only crop 1x2, exact asset CAS, board undo, asset preserved. No real workspace, global read/write, visible GUI or new benchmark. [Contract](RASTER-CLIPBOARD.md).

- KUI-33 branch aae8162 integrated 5fabb60: Kova check, 1/1 release focal of 171 registered; C17 Clang Werror native WIC actual 4x2 -> 2x1 solid pixel-exact, 2x2 no-upscale alpha exact, oversize 257 request rejected; existing metadata PNG/BMP/crop and denied native ABI pass. Source limits unchanged, output <=256x256; WIC codec internals format-dependent, no HWND, renderer/clipboard or throughput claim. PKMS consumer 63768e3 check/release build and 2/2 focals of 470; current-Space gallery only, real 160px aspect-fit thumbnails on explicit interaction and bounded per-page resource ownership. No GUI, external clipboard or complete workspace gallery claim. [Contract](RASTER-CLIPBOARD.md).

KUI-34 d1e9a88: 1/1 selected model test of 172 registered, check. No native rerun; actual consumer dd78f93 combines deadline with existing one-shot scheduling.

- KUI-35 branch 7a8cbcf integrated 62118f6: 3/3 focused release model tests; 175 registered (172 at KUI-34 plus three), no full-suite rerun. Kova check, toolkit release build SHA256 F4388EE1533AE09C9489CDF86A0FFEE4EF3C1BBEFF0F5A9B7D38F51D13B045DB. C17 Werror actual RangeValue COM provider hidden HWND and independent typed owner-thread WM/queue/ABI take hidden A/B HWND fixtures, both pass. Snapshot/session/incarnation/current revision/descriptor/one-shot guard, quantization, disabled/read-only, keyboard/cancel. Consumer PKMS ac1c56b: actual three graph settings, two focused tests of 475, desktop build SHA256 AACB5CA430C05FC7D0E62BF3C29D9A1E5337BA463878E4A1E339AC2F344B22FE. No visible GUI, external client/Narrator, global input or benchmark. [Contract](RANGE-SLIDER.md).

- KUI-34–35 public-source candidate rebuilt on Windows x64 with verified official Kova 0.4.0 (120fb9428b39; SHA256 29A39D9240DAEC683873F980E3AF78AE8202C40531402E7E911ABF49AC1C12C1) and LLVM-MinGW Clang 23. Release check, 175/175 model tests, hidden legacy native checks, two dedicated RangeValue C17 Werror hidden fixtures and all 19 example release builds passed. No visible GUI or global clipboard. Source-only checkpoint; no replacement ZIP, publication or new tagged release was produced.
