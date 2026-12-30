param([string]$Kova=$env:KOVA_EXE,[string]$ClangBin=$env:KOVA_CLANG_BIN,[switch]$SkipGpu)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
if(!$Kova){$Kova=(Get-Command kova -ErrorAction Stop).Source}
if($ClangBin){$env:Path="$ClangBin;$env:Path"}
& $Kova test --release
if($LASTEXITCODE){throw 'Unit tests failed'}
if(!$SkipGpu){
  & "$PSScriptRoot/build.ps1" -Kova $Kova -ClangBin $ClangBin
  & "$PSScriptRoot/dist/v0.7.0/smoke.exe"
  if($LASTEXITCODE){throw "GPU smoke failed: $LASTEXITCODE"}
  Write-Host 'GPU smoke passed'
  & "$PSScriptRoot/dist/v0.7.0/image_smoke.exe"
  if($LASTEXITCODE){throw "Image smoke failed: $LASTEXITCODE"}
  Write-Host 'Image smoke passed'
  & "$PSScriptRoot/dist/v0.7.0/window_smoke.exe"
  if($LASTEXITCODE){throw "Window smoke failed: $LASTEXITCODE"}
  Write-Host 'Window smoke passed'
  & "$PSScriptRoot/dist/v0.7.0/text_cache_smoke.exe"
  if($LASTEXITCODE){throw "Text cache smoke failed: $LASTEXITCODE"}
  Write-Host 'Text cache smoke passed'
  & clang.exe -std=c17 -Wall -Wextra -O2 "$PSScriptRoot/qa/text-equivalence.c" -o "$PSScriptRoot/dist/v0.7.0/text-equivalence.exe" -ld2d1 -ldwrite -lwindowscodecs -lole32 -ldxguid
  if($LASTEXITCODE){throw 'Text equivalence compilation failed'}
  & "$PSScriptRoot/dist/v0.7.0/text-equivalence.exe"
  if($LASTEXITCODE){throw "Text equivalence failed: $LASTEXITCODE"}
  Write-Host 'Text pixel equivalence passed'
}
