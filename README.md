# KovaUI

A small experimental native desktop UI toolkit for the [Kova language](https://github.com/kovalang-org/kova). Kova owns geometry, event handling and application state; a platform adapter draws directly through Windows Direct2D and DirectWrite. No Chromium, WebView, Electron or browser runtime.

**v0.36.0 - technical preview.** Windows 11 x64; historical validation used Kova 0.3.3, and this checkpoint was rebuilt with 0.4.0. This is a foundation, not a complete GPUI or Blood UI replacement.

**Public source checkpoint KUI-35:** one-shot transient notices and guarded native integer sliders with UIA RangeValue. This source was independently rebuilt with Kova 0.4.0: 175/175 release tests, hidden provider/event fixtures, and all example builds passed. No visible GUI or global clipboard test. See the [slider contract](docs/RANGE-SLIDER.md), [technical dashboard (PT-BR)](painel-tecnico/index.html), [development status](docs/DESENVOLVIMENTO.md), and [current validation](docs/VALIDATION-UNRELEASED.md). The most recent downloadable tagged release remains v0.33.0; this checkpoint is source only, without a new packaged binary or tag.

## Try the examples

v0.34–0.36 integrate findings from two real applications: [host window rendering, centered control text, cancelable close and dynamic image uploads](docs/UPSTREAM-PILOTS.md). The 0.33 measured Tauri comparison remains historical; no new performance claim.

Run `dist/v0.36.0/toolkit.exe` for the native Windows workbench (tabs, splitter, 10k rows, forms and workspace settings); `primitives.exe` for 2D composition and `compare.exe` for the matched benchmark. See the [toolkit API](docs/TOOLKIT.md) and [measured Tauri comparison](docs/TAURI-COMPARISON.md). The Tauri fixture is separate from KovaUI and not bundled.

Build locally to try the Windows toolkit workbench (v0.26–0.32: 2D graphics, composition, grid, split panes, tab stacks, virtual tables, form controls, modal and native file dialogs/workspace), v0.25 atomic bulk replace, v0.24 selected replacement, v0.23 native global find, v0.22 global search model, v0.21 compressed structural history, v0.20 structured rich clipboard, v0.19 global rich formatting and compact style-only history, v0.18 global visual vertical navigation and captured edge autoscroll, v0.17 continuous virtual block viewport and cross-block pointer selection, v0.16 global segmented document selection and transactional editing, v0.15 virtual block navigation, local document history and streaming save, v0.14 documents up to 1 MiB with styled block persistence, v0.13 rich text and Unicode word editing, v0.12 UIA text geometry, selection and scroll actions, text/selection notifications, v0.11 automatic wrapping, drag selection and opt-in read-only UIA text ranges, v0.10 native multiline editing and opt-in accessible text values, v0.9 scene reservation and frame scheduling, v0.8 resource controls and stability QA, the v0.7 spatial hierarchy and text-layout cache, run the v0.6 native performance benchmark and try the v0.5 multiple-window and accessible UI demo, v0.4 canvas, v0.3 native editor, v0.2 component gallery or v0.1 virtual-list gallery. The canvas has 10,000 cards, zoom anchored at the cursor, pan, selection, drag/resize and native bitmap drawing. The 10,000-item list draws only visible rows (plus at most one overscan row). The idle event loop waits for Windows messages instead of drawing every display refresh.

- Scroll the list with the wheel; click a row to select it.
- Up/Down, Home/End select rows; Esc closes the window.

## Build

Requirements: Windows 11 x64, Kova **0.3.3**, Clang for Windows (tested with LLVM-MinGW 20261215 UCRT x86_64, Clang 23), and Windows Direct2D/DirectWrite-compatible GPU drivers.

With Kova and LLVM-MinGW binaries in PATH:

```powershell
.\build.ps1
.\dist\v0.36.0\windows.exe
.\test.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\qa\multiline-interaction.ps1 -Exe .\dist\v0.36.0\multiline.exe
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\qa\wrapped-interaction.ps1 -Exe .\dist\v0.36.0\multiline.exe
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\qa\text-automation.ps1 -Exe .\dist\v0.36.0\multiline.exe
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\qa\rich-interaction.ps1 -Exe .\dist\v0.36.0\multiline.exe
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\qa\windows-interaction.ps1 -Exe .\dist\v0.36.0\windows.exe
pwsh -NoProfile -File .\qa\benchmark.ps1 -Exe .\dist\v0.36.0\benchmark.exe
pwsh -NoProfile -File .\qa\stability.ps1
```

For the opt-in low-commit profile, run `pwsh -NoProfile -File .\qa\launch-low-memory.ps1 -Exe .\dist\v0.36.0\canvas.exe`.

Alternatively set `KOVA_EXE` and `KOVA_CLANG_BIN` to existing tool locations. No toolchain is bundled and no installation or elevated runtime is needed.

The build generates `document.exe` (continuous virtual rich document editor with global selection), `document_profile.exe` (document edit/save benchmark), `stability.exe` (bounded multi-window soak), `profile.exe` (isolated canvas/text profiling), `text_cache_smoke.exe` (cache lifecycle test), `benchmark.exe` (deterministic performance test), `windows.exe` (two-window and UIA demo), `window_smoke.exe` (window lifecycle test), `dist/v0.36.0/canvas.exe` (canvas gallery), `multiline.exe` (rich, wrapped and accessible document demo), `editor.exe` (single-line editor), `widgets.exe` (component gallery), `gallery.exe` (virtual list gallery), `image_smoke.exe` (image test) and `smoke.exe` (GPU test) in the versioned build directory. Kova programs can import the package as `kovaui`. For development in a second local package, add `kovaui = { path = "../KovaUI" }` under `[deps]` using the actual relative path.

## Architecture

- src/core.kova: drawing API, geometry, row virtualization and events.
- src/layout.kova: weighted rows and columns with fixed/flexible slots.
- src/widgets.kova: reusable components, customizable themes and stable keyboard focus.
- `cmd/widgets`: interactive demo of the component API.
- `src/editor.kova`: grapheme-aware single/multiline/wrapped text model, selection and bounded undo/redo.
- `src/editor_native.kova`: native editor event/drawing integration, clipboard and experimental IME.
- `cmd/editor`: native text field demo; `cmd/multiline`: wrapped editor and opt-in UIA document demo.
- `src/canvas.kova`: camera, card scene, pointer-driven selection/pan/drag/resize and culling math.
- `src/canvas_native.kova`: native image handles and culling-based drawing.
- `cmd/canvas`: 10,000-card interactive gallery; `cmd/image_smoke`: image decode/lifetime test.
- `native/win32.c`: thread-confined platform adapter, Win32 message loop, hardware Direct2D HWND target, cached DirectWrite formats, UTF-8 to UTF-16 conversion and GPU-resource cleanup.
- `cmd/gallery`: minimal interactive demo.
- `cmd/smoke`: hardware target creation, rendering, shutdown and reopen test.
- `qa/interaction.ps1`: isolated automated GUI interaction and idle resource sample.

See [allocation profiling and frame scheduling](docs/PROFILING.md), [resource lifetime and stability](docs/RESOURCES.md), [optimization and profiling](docs/OPTIMIZATION.md), [benchmark methodology and runner](docs/BENCHMARK.md), [windows, menus and accessibility](docs/WINDOWS.md), [drawing API](docs/API.md), [components and layout](docs/COMPONENTS.md), [native editor](docs/EDITOR.md), [canvas and images](docs/CANVAS.md), and [documents](docs/DOCUMENT.md) and [v0.33.0 validation](docs/VALIDATION-0.33.0.md), [native graphics](docs/GRAPHICS.md), [Windows toolkit](docs/TOOLKIT.md), [KovaUI × Tauri measured comparison](docs/TAURI-COMPARISON.md) and the [development history, comparisons and roadmap (PT-BR)](docs/ROADMAP.md).

## Example

```kova
import kovaui

fn main() u8 {
    if !kovaui::open("Hello KovaUI", 560, 320) {
        return 2
    }
    for {
        let e = kovaui::next_event()
        if e.kind == kovaui::EVENT_CLOSE {
            break
        }
        if e.kind == kovaui::EVENT_DRAW {
            if !kovaui::begin_frame(0x101419) {
                kovaui::close()
                return 3
            }
            kovaui::Rect.new(24, 28, 340, 68).fill(10, 0x263b37)
            kovaui::Rect.new(40, 42, 300, 40).label("Hello, native UI", 23, 0xe8edf2, true)
            if kovaui::end_frame() < 0 {
                kovaui::close()
                return 4
            }
        }
    }
    kovaui::close()
    return 0
}
```

## Current scope and roadmap

The preview supports up to eight native windows and is message-driven, with immediate construction of Kova widgets. It supports the original drawing primitives and virtual lists plus automatic weighted rows/columns, label, panel, button, checkbox, toggle, divider, progress indicator, customizable themes, stable focus, keyboard activation and action routing. A single-line or explicit multiline Unicode editor, grapheme-safe caret/selection, bounded undo/redo, explicit clipboard operations and experimental IMM32 integration are now implemented. Live clipboard and IME validation remain outstanding. The v0.4 canvas supports a bounded camera with cursor-anchored zoom, native pointer capture, card selection/drag/resize, viewport culling, RGBA/WIC image decoding and cached GPU bitmaps. Unreleased opt-in Canvas multi-selection adds marquee, Shift/Ctrl selection, stable IDs and explicit group drag; a reusable visibility buffer exposes exact painter-order card IDs/indices for external renderers without per-frame allocation. Basic UI Automation supports interactive controls, explicit static Text/LiveRegion labels/status, opt-in committed text values and TextPattern document ranges, visible ranges, physical bounds, point hit testing, selection and scrolling when the consumer explicitly opts into the drawn view. The wrapped editor reflows to the viewport and supports pointer drag selection. Basic bold/italic/underline runs, word navigation and undoable formatting are available in rich mode. An unreleased independent styled-span renderer supports additional strike/code/foreground and synchronized UTF-8 grapheme geometry in reusable native layouts; advanced rich text, full UIA conformance including remaining attributes and visual-line units, a general layout tree, persistent canvas format, external drag/drop and non-Windows backends are not implemented. Native platform FFI is not memory-safe by itself. As the Kova compiler and API are still evolving, do not rely on stable ABI or production readiness.

Next: larger active text blocks or continuous cross-block editing, richer interchange and broader accessibility/IME validation. Windows hardware acceleration is required; the preview does not silently switch to software rendering.

## License

MIT. Independent project; not affiliated with Kova or Blood.

- Raster copy integration: [local-first PNG clipboard and WIC pixel crop](docs/RASTER-CLIPBOARD.md).
