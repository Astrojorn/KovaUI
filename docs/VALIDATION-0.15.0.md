# KovaUI 0.15.0 validation - local document performance

2026-12-30. Windows 11 x64, Ryzen 7 5700X (16 logical processors), Radeon RX 9060 XT, 144 DPI; Kova 0.3.3 (28519f4115b5), LLVM-MinGW Clang 23. No elevated runtime, no actual user data.

## Acceptance

- 55/55 Kova tests: 52 previous plus localized document undo/redo including structural/style changes, bounded history with redo invalidation, and exact encoding/chunk/search checks. Release build passed.
- Hardware GPU, image, window, text cache, ten pixel-equivalence cases, recovery, frame scheduling, wrap, styled layout, accessibility queue and input codec passed. Isolated clipboard still unavailable (Win32 5); interactive clipboard untouched.
- Prior GUI regressions: gallery, widgets, editor, canvas, windows/UIA, multiline, wrapped/read-only, text automation, rich editor and v0.14 document persistence: pass. External package consumer built and exited 0.
- Actual 1 MiB / 256-block GUI smoke passed in both allocator profiles: wheel scroll to last visible block, virtual navigator with 7 visible rows at start/end and 21 UIA descendants; case-sensitive search wrapping to block 1 then block 2; replace one byte, commit on block switch; document undo/redo, streamed atomic save, process restart restoring changed block while first block remained intact.
- File save and load compare exact canonical bytes against buffered output in each of three model-profile runs.

## Matched CPU model and serialization profile

Synthetic document 1,048,576 UTF-8 bytes, 256 blocks of 4096 bytes each; 64 replacements of one character in distinct blocks. Reference strategy is explicitly simulated full-file serialization after each identical local edit, not a claim about actual v0.14 behavior. Local strategy records only changed blocks with bounded payload. Final encoded bytes equal in every run. Three fresh process runs; elapsed microseconds, medians below.

| Operation | Median, 3 runs |
|---|---:|
| Local edits + full serialized snapshot after each edit (reference) | 81.383 ms |
| Local edits + bounded delta history | 8.080 ms |
| Buffered atomic save (one full encoded String) | 6.470 ms |
| Streamed atomic save (header + one encoded block at a time) | 9.322 ms |

Reference cumulatively materialized 67,355,392 serialized bytes across 64 edits; local history retained 524,288 payload bytes (32 full-sized before/after block entries, older entries evicted). These are different quantities, not actual allocator memory or a compression ratio. Median local elapsed time was about 10.1x faster than the explicit full-snapshot reference. This is not a measured general speedup over v0.14, whose local edits did not generate full snapshots.

A full canonical file contained 1,052,428 bytes. Maximum serialized stream chunk 4,111 bytes (about 256x smaller logical serialization buffer than the full file); the slower stream save is an explicit memory-vs-I/O trade-off on this machine. Document's owned blocks and allocator overhead are separate from serialization buffer. Save files byte-identical, reload equality passed. Raw: [run 1](benchmarks/0.15.0-document/profile-1.csv), [run 2](benchmarks/0.15.0-document/profile-2.csv), [run 3](benchmarks/0.15.0-document/profile-3.csv).

## Actual GUI process idle after large file restart

Identical final 1 MiB/256-block document with same search/selection/edit/undo/redo/save/restart; one fresh run per configuration, about 5 seconds idle after reopen. CPU normalized over all 16 logical processors. Working set is resident memory; private commitment is virtual committed memory, not actual occupied RAM. History is reset on restart, so this is not a worst-case history memory measurement.

| Profile | Window/title | CPU | Working set | Private commit | Visible navigation rows |
|---|---:|---:|---:|---:|---:|
| Default | 324 ms | 0.000% | 48.344 MiB | 65.555 MiB | 7 |
| Process-only MIMALLOC_EAGER_COMMIT=0 | 254 ms | 0.000% | 48.461 MiB | 39.273 MiB | 7 |

Low-commit run committed 26.282 MiB less (~40.1%), with virtually unchanged working set. Startup difference is not statistically meaningful from one pair. Idle observation is not leak proof. Raw: [default](benchmarks/0.15.0-document/gui-default.json), [lazy commit](benchmarks/0.15.0-document/gui-lazy-commit.json).

## Reproduce

Run `./test.ps1`; create a unique test prefix via `document_profile.exe --prefix path/to/synthetic-profile` (writes two files), then run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\qa\large-document-interaction.ps1 -Exe .\dist\v0.15.0\document.exe -Source path/to/synthetic-profile-stream.kuidoc`. Test copies fixture into ignored versioned QA directory. Never use a real document for a mutating test. Process-only low-commit optional. See [DOCUMENT.md](DOCUMENT.md).

## Limits

Active block is still bounded at 4096 UTF-8 bytes; no continuous editing or selection across blocks, no full-document rich layout or UIA, no search across block boundaries, no persisted document history. Streaming save reduces maximum serialization chunk, not whole-process memory by that ratio. Read still loads bounded file then parses blocks. Windows only; no live clipboard/IME, screen reader certification or app migration.
