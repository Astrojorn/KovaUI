param([string]$Kova=$env:KOVA_EXE,[string]$ClangBin=$env:KOVA_CLANG_BIN,[switch]$SkipGpu)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
if(!$Kova){$Kova=(Get-Command kova -ErrorAction Stop).Source}
if($ClangBin){$env:Path="$ClangBin;$env:Path"}
& $Kova test --release
if($LASTEXITCODE){throw 'Unit tests failed'}
# Optional key lifecycle, inactive HWNDs, no focus or global keyboard input.
$keyLifecycleDir=Join-Path $PSScriptRoot 'dist/v0.36.0'
New-Item -ItemType Directory -Force -Path $keyLifecycleDir | Out-Null
& clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/key-lifecycle-test.c" "$PSScriptRoot/native/accessibility.c" -o "$keyLifecycleDir/key-lifecycle-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
if($LASTEXITCODE){throw 'Key lifecycle QA compilation failed'}
& "$keyLifecycleDir/key-lifecycle-test.exe"
if($LASTEXITCODE){throw 'Key lifecycle QA failed'}
# Cursor shape is per owned window. Hidden fixture validates state and rejects borrowed renderer.
& clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/cursor-shape-test.c" "$PSScriptRoot/native/accessibility.c" -o "$keyLifecycleDir/cursor-shape-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
if($LASTEXITCODE){throw 'Cursor shape QA compilation failed'}
& "$keyLifecycleDir/cursor-shape-test.exe"
if($LASTEXITCODE){throw 'Cursor shape QA failed'}
# Native modifier sampler uses only a hidden noninteractive HWND and message-thread keyboard state.
$modifierDir=Join-Path $PSScriptRoot 'dist/v0.36.0'
New-Item -ItemType Directory -Force -Path $modifierDir | Out-Null
& clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/modifier-bits-test.c" "$PSScriptRoot/native/accessibility.c" -o "$modifierDir/modifier-bits-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
if($LASTEXITCODE){throw 'Modifier sampler QA compile failed'}
& "$modifierDir/modifier-bits-test.exe"
if($LASTEXITCODE){throw "Modifier sampler QA failed: $LASTEXITCODE"}
# Hidden-window wheel message fixture, no visible window or global input.
& clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/wheel-horizontal-test.c" "$PSScriptRoot/native/accessibility.c" -o "$modifierDir/wheel-horizontal-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
if($LASTEXITCODE){throw 'Horizontal wheel QA compile failed'}
& "$modifierDir/wheel-horizontal-test.exe"
if($LASTEXITCODE){throw "Horizontal wheel QA failed: $LASTEXITCODE"}
& clang.exe -std=c17 -Wall -Wextra -Werror -O2 "$PSScriptRoot/qa/rich-access-geometry-test.c" "$PSScriptRoot/qa/rich-access-layout-fixture.c" -o "$PSScriptRoot/dist/v0.36.0/rich-access-geometry-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
if($LASTEXITCODE){throw 'Rich access geometry QA compilation failed'}
& "$PSScriptRoot/dist/v0.36.0/rich-access-geometry-test.exe"
if($LASTEXITCODE){throw "Rich access geometry hidden QA failed: $LASTEXITCODE"}
& clang.exe -std=c17 -Wall -Wextra -Werror -O2 "$PSScriptRoot/qa/menu-accessibility-test.c" -o "$PSScriptRoot/dist/v0.36.0/menu-accessibility-test.exe" -ldwrite -ldxguid -lole32 -luser32 -luiautomationcore -loleaut32
if($LASTEXITCODE){throw 'Menu UIA QA compilation failed'}
& "$PSScriptRoot/dist/v0.36.0/menu-accessibility-test.exe"
if($LASTEXITCODE){throw "Menu UIA hidden QA failed: $LASTEXITCODE"}
# Headless real raster codec; denied Windows write only (no global clipboard access).
& clang.exe -std=c17 -O2 -Wall -Wextra -Werror "$PSScriptRoot/qa/raster-codec-test.c" "$PSScriptRoot/native/raster_clipboard_win.c" -o "$PSScriptRoot/dist/v0.36.0/raster-codec-test.exe" -lwindowscodecs -lole32 -loleaut32 -luser32 -luuid
if($LASTEXITCODE){throw 'Raster codec QA compile failed'}
& "$PSScriptRoot/dist/v0.36.0/raster-codec-test.exe"
if($LASTEXITCODE){throw 'Raster codec pixel QA failed'}
if(!$SkipGpu){
  & "$PSScriptRoot/build.ps1" -Kova $Kova -ClangBin $ClangBin
  & "$PSScriptRoot/dist/v0.36.0/smoke.exe"
  if($LASTEXITCODE){throw "GPU smoke failed: $LASTEXITCODE"}
  Write-Host 'GPU smoke passed'
  & "$PSScriptRoot/dist/v0.36.0/image_smoke.exe"
  if($LASTEXITCODE){throw "Image smoke failed: $LASTEXITCODE"}
  Write-Host 'Image smoke passed'
  & "$PSScriptRoot/dist/v0.36.0/window_smoke.exe"
  if($LASTEXITCODE){throw "Window smoke failed: $LASTEXITCODE"}
  Write-Host 'Window smoke passed'
  & "$PSScriptRoot/dist/v0.36.0/text_cache_smoke.exe"
  if($LASTEXITCODE){throw "Text cache smoke failed: $LASTEXITCODE"}
  Write-Host 'Text cache smoke passed'
  & clang.exe -std=c17 -Wall -Wextra -O2 "$PSScriptRoot/qa/text-equivalence.c" -o "$PSScriptRoot/dist/v0.36.0/text-equivalence.exe" -ld2d1 -ldwrite -lwindowscodecs -lole32 -ldxguid
  if($LASTEXITCODE){throw 'Text equivalence compilation failed'}
  & "$PSScriptRoot/dist/v0.36.0/text-equivalence.exe"
  if($LASTEXITCODE){throw "Text equivalence failed: $LASTEXITCODE"}
  Write-Host 'Text pixel equivalence passed'
  & clang.exe -std=c17 -Wall -Wextra -O2 "$PSScriptRoot/qa/text-block-center-test.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/text-block-center-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Centered text block QA compilation failed'}
  & "$PSScriptRoot/dist/v0.36.0/text-block-center-test.exe"
  if($LASTEXITCODE){throw 'Centered text block QA failed'}
  Write-Host 'Centered text block pixel QA passed'
  & clang.exe -std=c17 -Wall -Wextra -O2 "$PSScriptRoot/qa/compact-label-test.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/compact-label-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Compact static label QA compilation failed'}
  & "$PSScriptRoot/dist/v0.36.0/compact-label-test.exe"
  if($LASTEXITCODE){throw 'Compact static label QA failed'}
  Write-Host 'Compact static labels passed'
  & clang.exe -std=c17 -Wall -Wextra -O2 "$PSScriptRoot/qa/rich-spans-test.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/rich-spans-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Rich spans QA compilation failed'}
  & "$PSScriptRoot/dist/v0.36.0/rich-spans-test.exe"
  if($LASTEXITCODE){throw 'Rich spans QA failed'}
  Write-Host 'Rich spans offscreen geometry and pixels passed'
  & clang.exe -std=c17 -Wall -Wextra -O2 "$PSScriptRoot/qa/span-decoration-test.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/span-decoration-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Span decoration QA compilation failed'}
  & "$PSScriptRoot/dist/v0.36.0/span-decoration-test.exe"
  if($LASTEXITCODE){throw 'Span decoration offscreen QA failed'}
  Push-Location "$PSScriptRoot/qa/paragraph-span-consumer"
  try {
    & $Kova build --release
    if($LASTEXITCODE){throw 'Paragraph span consumer QA build failed'}
    & "$PSScriptRoot/qa/paragraph-span-consumer/kova-out/release/paragraph_span_consumer.exe"
    if($LASTEXITCODE){throw "Paragraph span hidden consumer QA failed: $LASTEXITCODE"}
  } finally { Pop-Location }
  Write-Host 'Span backgrounds and mixed paragraph geometry passed (offscreen/hidden consumer)'
  & clang.exe -std=c17 -O2 -Wall -Wextra -DKUI_TEST_FAULTS "$PSScriptRoot/qa/recovery-test.c" "$PSScriptRoot/native/win32.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/recovery-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Recovery QA compilation failed'}
  & "$PSScriptRoot/dist/v0.36.0/recovery-test.exe"
  if($LASTEXITCODE){throw "Recovery QA failed: $LASTEXITCODE"}
  Write-Host 'Recovery QA passed'
  & clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/frame-schedule-test.c" "$PSScriptRoot/native/win32.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/frame-schedule-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Schedule QA compile failed'}
  & "$PSScriptRoot/dist/v0.36.0/frame-schedule-test.exe"
  if($LASTEXITCODE){throw "Schedule QA failed $LASTEXITCODE"}
  Write-Host 'Frame scheduler QA passed'
  & clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/pointer-hover-test.c" "$PSScriptRoot/native/win32.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/pointer-hover-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Pointer hover QA compile failed'}
  & "$PSScriptRoot/dist/v0.36.0/pointer-hover-test.exe"
  if($LASTEXITCODE){throw 'Pointer hover QA failed'}
  Write-Host 'Pointer hover QA passed'
  & clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/double-click-test.c" "$PSScriptRoot/native/win32.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/double-click-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Double click QA compile failed'}
  & "$PSScriptRoot/dist/v0.36.0/double-click-test.exe"
  if($LASTEXITCODE){throw 'Double click QA failed'}
  Write-Host 'Double click QA passed'
  & clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/wrap-test.c" "$PSScriptRoot/native/win32.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/wrap-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Wrap QA compile failed'}
  & "$PSScriptRoot/dist/v0.36.0/wrap-test.exe"
  if($LASTEXITCODE){throw 'Wrap QA failed'}
  Write-Host 'Wrapped editor QA passed'
  & clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/accessibility-action-test.c" -o "$PSScriptRoot/dist/v0.36.0/accessibility-action-test.exe" -ldwrite -lole32 -luser32 -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Accessibility action QA compile failed'}
  & "$PSScriptRoot/dist/v0.36.0/accessibility-action-test.exe"
  if($LASTEXITCODE){throw 'Accessibility action QA failed'}
  & clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/static-text-provider-test.c" -o "$PSScriptRoot/dist/v0.36.0/static-text-provider-test.exe" -ldwrite -lole32 -luser32 -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Static text provider QA compile failed'}
  & "$PSScriptRoot/dist/v0.36.0/static-text-provider-test.exe"
  if($LASTEXITCODE){throw 'Static text provider QA failed'}
  Write-Host 'Static Text/LiveRegion provider QA passed'
  & clang.exe -std=c17 -O2 -Wall -Wextra -Werror "$PSScriptRoot/qa/range-slider-provider-test.c" -o "$PSScriptRoot/dist/v0.36.0/range-slider-provider-test.exe" -ldwrite -lole32 -luser32 -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'RangeValue provider QA compile failed'}
  & "$PSScriptRoot/dist/v0.36.0/range-slider-provider-test.exe"
  if($LASTEXITCODE){throw 'RangeValue provider QA failed'}
  & clang.exe -std=c17 -O2 -Wall -Wextra -Werror "$PSScriptRoot/qa/range-slider-event-test.c" -o "$PSScriptRoot/dist/v0.36.0/range-slider-event-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'RangeValue event QA compile failed'}
  & "$PSScriptRoot/dist/v0.36.0/range-slider-event-test.exe"
  if($LASTEXITCODE){throw 'RangeValue event QA failed'}
  & clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/input-codec-test.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/input-codec-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Input codec QA compile failed'}
  & "$PSScriptRoot/dist/v0.36.0/input-codec-test.exe"
  if($LASTEXITCODE){throw 'Input codec QA failed'}
  & clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/styled-layout-test.c" "$PSScriptRoot/native/win32.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/styled-layout-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Styled layout QA compile failed'}
  & "$PSScriptRoot/dist/v0.36.0/styled-layout-test.exe"
  if($LASTEXITCODE){throw 'Styled layout QA failed'}
  & clang.exe -std=c17 -O2 -Wall -Wextra -DKUI_TEST_FAULTS "$PSScriptRoot/qa/primitive-test.c" "$PSScriptRoot/native/win32.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/primitive-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Primitive QA compile failed'}
  & "$PSScriptRoot/dist/v0.36.0/primitive-test.exe"
  if($LASTEXITCODE){throw 'Primitive QA failed'}
  & clang.exe -std=c17 -O2 -Wall -Wextra -DKUI_TEST_FAULTS "$PSScriptRoot/qa/host-test.c" "$PSScriptRoot/native/win32.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/host-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Host QA compilation failed'}
  & "$PSScriptRoot/dist/v0.36.0/host-test.exe"
  if($LASTEXITCODE){throw "Host or control text QA failed: $LASTEXITCODE"}
  Write-Host 'Host window and control text QA passed'
  & clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/close-request-test.c" "$PSScriptRoot/native/win32.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/close-request-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Close request QA compile failed'}
  & "$PSScriptRoot/dist/v0.36.0/close-request-test.exe"
  if($LASTEXITCODE){throw "Close request QA failed: $LASTEXITCODE"}
  & clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/dynamic-image-test.c" "$PSScriptRoot/native/win32.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/dynamic-image-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Dynamic image QA compile failed'}
  & "$PSScriptRoot/dist/v0.36.0/dynamic-image-test.exe"
  if($LASTEXITCODE){throw "Dynamic image QA failed: $LASTEXITCODE"}
  & clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/clipboard-isolated-test.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.36.0/clipboard-isolated-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lcomdlg32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Isolated clipboard QA compile failed'}
  & "$PSScriptRoot/dist/v0.36.0/clipboard-isolated-test.exe"
  if($LASTEXITCODE -eq 77){Write-Host 'Isolated clipboard unavailable; codec QA remains valid; interactive clipboard untouched';$global:LASTEXITCODE=0}
  elseif($LASTEXITCODE){throw 'Isolated clipboard QA failed'}
}
