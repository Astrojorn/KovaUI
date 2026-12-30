# KovaUI

A small experimental native desktop UI toolkit for the [Kova language](https://github.com/kovalang-org/kova). Kova owns geometry, event handling and application state; a platform adapter draws directly through Windows Direct2D and DirectWrite. No Chromium, WebView, Electron or browser runtime.

**v0.1.0 — technical preview.** Windows 11 x64, Kova 0.3.3. This is a foundation, not a complete GPUI or Blood UI replacement.

## Try the gallery

Download the Windows x64 gallery from the release, or build it locally. It demonstrates a clickable accent control, keyboard selection and a 10,000-item list that draws only visible rows (plus at most one overscan row). The idle event loop waits for Windows messages, rather than drawing every display refresh.

- Scroll the list with the wheel; click a row to select it.
- Up/Down, Home/End select rows; Esc closes the window.

## Build

Requirements: Windows 11 x64, Kova **0.3.3**, Clang for Windows (tested with LLVM-MinGW 20261215 UCRT x86_64, Clang 23), and Windows Direct2D/DirectWrite-compatible GPU drivers.

With Kova and LLVM-MinGW binaries in PATH:

```powershell
.\build.ps1
.\dist\gallery.exe
.\test.ps1
.\qa\interaction.ps1
```

Alternatively set `KOVA_EXE` and `KOVA_CLANG_BIN` to existing tool locations. No toolchain is bundled and no installation or elevated runtime is needed.

The build generates `dist/gallery.exe` (GUI) and `dist/smoke.exe` (GPU test). Kova programs can import the package as `kovaui`. For development in a second local package, add `kovaui = { path = "../KovaUI" }` under `[deps]` using the actual relative path.

## Architecture

- `src/core.kova`: library API, rectangle and viewport math, row virtualization, event model.
- `native/win32.c`: thread-confined platform adapter, Win32 message loop, hardware Direct2D HWND target, cached DirectWrite formats, UTF-8 to UTF-16 conversion and GPU-resource cleanup.
- `cmd/gallery`: minimal interactive demo.
- `cmd/smoke`: hardware target creation, rendering, shutdown and reopen test.
- `qa/interaction.ps1`: isolated automated GUI interaction and idle resource sample.

See [API](docs/API.md) and [validation](docs/VALIDATION.md).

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

The preview is single-window and immediate-mode drawing over a message-driven loop. It currently supports rectangles, rounded rectangles, clipped text, hit testing, DPI-aware coordinates, basic click/key/wheel events and fixed-height virtual lists. No text editor, IME, accessible component tree, clipboard, images, gradients, layout tree, drag/drop, multiple windows or non-Windows backend is implemented. Native platform FFI is not memory-safe by itself. As the Kova compiler and API are still evolving, do not rely on stable ABI or production readiness.

Next: reusable widget state/focus, layout, image primitives, UI Automation, text editing/IME, profiling against fixed workloads, then additional platforms. Windows hardware acceleration is required; the preview does not silently switch to software rendering.

## License

MIT. Independent project; not affiliated with Kova or Blood.
