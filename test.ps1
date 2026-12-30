param([string]$Kova=$env:KOVA_EXE,[string]$ClangBin=$env:KOVA_CLANG_BIN,[switch]$SkipGpu)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
if(!$Kova){$Kova=(Get-Command kova -ErrorAction Stop).Source}
if($ClangBin){$env:Path="$ClangBin;$env:Path"}
& $Kova test --release
if($LASTEXITCODE){throw 'Unit tests failed'}
if(!$SkipGpu){
  & "$PSScriptRoot/build.ps1" -Kova $Kova -ClangBin $ClangBin
  & "$PSScriptRoot/dist/v0.12.0/smoke.exe"
  if($LASTEXITCODE){throw "GPU smoke failed: $LASTEXITCODE"}
  Write-Host 'GPU smoke passed'
  & "$PSScriptRoot/dist/v0.12.0/image_smoke.exe"
  if($LASTEXITCODE){throw "Image smoke failed: $LASTEXITCODE"}
  Write-Host 'Image smoke passed'
  & "$PSScriptRoot/dist/v0.12.0/window_smoke.exe"
  if($LASTEXITCODE){throw "Window smoke failed: $LASTEXITCODE"}
  Write-Host 'Window smoke passed'
  & "$PSScriptRoot/dist/v0.12.0/text_cache_smoke.exe"
  if($LASTEXITCODE){throw "Text cache smoke failed: $LASTEXITCODE"}
  Write-Host 'Text cache smoke passed'
  & clang.exe -std=c17 -Wall -Wextra -O2 "$PSScriptRoot/qa/text-equivalence.c" -o "$PSScriptRoot/dist/v0.12.0/text-equivalence.exe" -ld2d1 -ldwrite -lwindowscodecs -lole32 -ldxguid
  if($LASTEXITCODE){throw 'Text equivalence compilation failed'}
  & "$PSScriptRoot/dist/v0.12.0/text-equivalence.exe"
  if($LASTEXITCODE){throw "Text equivalence failed: $LASTEXITCODE"}
  Write-Host 'Text pixel equivalence passed'
  & clang.exe -std=c17 -O2 -Wall -Wextra -DKUI_TEST_FAULTS "$PSScriptRoot/qa/recovery-test.c" "$PSScriptRoot/native/win32.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.12.0/recovery-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Recovery QA compilation failed'}
  & "$PSScriptRoot/dist/v0.12.0/recovery-test.exe"
  if($LASTEXITCODE){throw "Recovery QA failed: $LASTEXITCODE"}
  Write-Host 'Recovery QA passed'
  & clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/frame-schedule-test.c" "$PSScriptRoot/native/win32.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.12.0/frame-schedule-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Schedule QA compile failed'}
  & "$PSScriptRoot/dist/v0.12.0/frame-schedule-test.exe"
  if($LASTEXITCODE){throw "Schedule QA failed $LASTEXITCODE"}
  Write-Host 'Frame scheduler QA passed'
  & clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/wrap-test.c" "$PSScriptRoot/native/win32.c" "$PSScriptRoot/native/accessibility.c" -o "$PSScriptRoot/dist/v0.12.0/wrap-test.exe" -ld2d1 -ldwrite -ldxguid -lole32 -luser32 -lgdi32 -limm32 -lwindowscodecs -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Wrap QA compile failed'}
  & "$PSScriptRoot/dist/v0.12.0/wrap-test.exe"
  if($LASTEXITCODE){throw 'Wrap QA failed'}
  Write-Host 'Wrapped editor QA passed'
  & clang.exe -std=c17 -O2 -Wall -Wextra "$PSScriptRoot/qa/accessibility-action-test.c" -o "$PSScriptRoot/dist/v0.12.0/accessibility-action-test.exe" -ldwrite -lole32 -luser32 -luiautomationcore -loleaut32
  if($LASTEXITCODE){throw 'Accessibility action QA compile failed'}
  & "$PSScriptRoot/dist/v0.12.0/accessibility-action-test.exe"
  if($LASTEXITCODE){throw 'Accessibility action QA failed'}
}
