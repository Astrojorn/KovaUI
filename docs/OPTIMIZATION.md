# Spatial and text optimization (0.7.0)

## Why

v0.6.0 established a repeatable baseline: in dense panning the 10,000-card scene painted approximately 70 cards per frame but tested every card against the viewport. Static labels were formatted with a small DirectWrite font-format cache, yet each DrawText call still constructed layout work. This release targets those two independent costs. It does not switch graphics APIs, introduce a web engine, change the event loop, or optimize by discarding visible content.

## Canvas spatial hierarchy

The Canvas maintains two levels of endpoint AABBs (axis-aligned bounding boxes). Each leaf holds the bounds of up to 16 adjacent insertion-order cards; each branch groups up to 16 leaves. Appending a card expands only its leaf and branch. Drag or resize refits the exact affected leaf and its branch, covering moves and shrinkage. Bounds are endpoint unions, not rounded reconstructed widths. Query traversal uses branch/leaf bounds followed by the exact original card intersection test. It allocates no temporary candidate list.

Painting visits candidate cards in the original insertion order; selection is still drawn last. Hit testing gives the active card priority, then walks the hierarchy in reverse order and performs the original exact half-open test. Culling, zoom/pan, image resources and public Canvas APIs are unchanged. `Canvas.query_stats(view)` reports branch tests, leaf tests, exact card tests and visible count on demand; normal painting does not collect profiling counters.

This is an insertion-order bounding hierarchy, not a balanced geometric R-tree. Spatially clustered insertion order (as in the benchmark) prunes well. Arbitrarily scattered/overlapping entries or giant cards can make node bounds overlap most of the viewport; query performance then approaches a linear scan, without dropping valid cards. Maximum fanout is fixed, refit is bounded by two groups of 16; root-level tests increase with scene size. Removal/reordering and persistence are not part of the current Canvas API.

## Immutable DirectWrite label layout cache

The session-wide, owner-thread-only cache contains up to 256 entries (64 sets × 4 ways), keyed by exact UTF-8 bytes/length, font size, bold flag and logical width/height. Position, target and paint color are not layout parameters: the immutable layout is drawn with the currently selected target and brush. Keys and entries are bounded to 256 UTF-8 bytes and 32,768 DIP dimensions, with least-recently-used eviction per set. Larger labels and allocation/creation failures use the previous DrawText path; invalid input is still rejected by the original guards. No quantization of text geometry or font size. TextEdit hit/selection/IME layouts retain their prior implementation.

Public diagnostics: `text_cache_stats()` (hits, misses, bypasses, evictions, entries; counts since session start or reset), `text_cache_clear()`, and `text_cache_enable(bool)` (default enabled; toggling releases entries and resets counters). Clear/toggle are rejected during an active frame. Closing the session releases CPU layouts before DirectWrite factories and clears retained key bytes. Closing one window leaves the session cache usable by other windows; no target-specific GPU resources are stored. This is a bounded entry count/key size, not a guaranteed bound on the internal memory of DirectWrite layout objects. For sensitive/dynamic label text, callers can disable/clear the cache explicitly.

## Measure

Run the complete same-scene benchmark from v0.6.0 as documented in [BENCHMARK.md](BENCHMARK.md), specifying `-Exe .\dist\v0.7.0\benchmark.exe`. It measures the app end-to-end, not algorithm speed in isolation.

The new `profile.exe` runs 600 deterministic viewport queries each over 10,000 and 100,000 grid cards, checks the exact results against a separate linear bound list, then times both paths. It also renders 100 labels per frame in a real native window, comparing the original fallback path (cache off) and cached layouts (cache on), in two opposite order pairs with 15 warmup and 150 measured frames each. The pre-EndDraw wall time includes BeginDraw and label submission and is not measured CPU execution time; total wall time also includes synchronization in EndDraw. It emits only results (CSV) after each phase. No synthetic timing result is substituted for application telemetry.

```powershell
New-Item -ItemType Directory -Path .\qa\local\profile
1..3 | ForEach-Object { .\dist\v0.7.0\profile.exe | Tee-Object -FilePath ".\qa\local\profile\run-$_.csv"; if($LASTEXITCODE){throw "Profile failed"} }
pwsh -NoProfile -File .\qa\profile-summary.ps1 -ResultDir .\qa\local\profile
```

The profile opens its own native window for the bounded render phases; it does not intercept system input or change display refresh. Timing comparisons are machine/load/driver-specific, especially under VSync. See [v0.7.0 validation](VALIDATION-0.7.0.md) for the actual results.
