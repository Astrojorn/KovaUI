param([string]$Kova=$env:KOVA_EXE,[string]$ClangBin=$env:KOVA_CLANG_BIN,[switch]$SkipGpu)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
if(!$Kova){$Kova=(Get-Command kova -ErrorAction Stop).Source}
if($ClangBin){$env:Path="$ClangBin;$env:Path"}
& $Kova test --release
if($LASTEXITCODE){throw 'Unit tests failed'}
if(!$SkipGpu){
  & "$PSScriptRoot/build.ps1" -Kova $Kova -ClangBin $ClangBin
  & "$PSScriptRoot/dist/v0.6.0/smoke.exe"
  if($LASTEXITCODE){throw "GPU smoke failed: $LASTEXITCODE"}
  Write-Host 'GPU smoke passed'
  & "$PSScriptRoot/dist/v0.6.0/image_smoke.exe"
  if($LASTEXITCODE){throw "Image smoke failed: $LASTEXITCODE"}
  Write-Host 'Image smoke passed'
  & "$PSScriptRoot/dist/v0.6.0/window_smoke.exe"
  if($LASTEXITCODE){throw "Window smoke failed: $LASTEXITCODE"}
  Write-Host 'Window smoke passed'
}
