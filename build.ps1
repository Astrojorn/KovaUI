param([string]$Kova=$env:KOVA_EXE,[string]$ClangBin=$env:KOVA_CLANG_BIN)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
if(!$Kova){$Kova=(Get-Command kova -ErrorAction Stop).Source}
if($ClangBin){$env:Path="$ClangBin;$env:Path"}
& $Kova --version
if($LASTEXITCODE){throw 'Kova unavailable'}
& $Kova build --release --out-dir=dist/v0.35.0
if($LASTEXITCODE){throw 'Kova build failed'}

$Objcopy=(Get-Command llvm-objcopy -ErrorAction Stop).Source
& $Objcopy --subsystem=windows --strip-all "$PSScriptRoot/dist/v0.35.0/gallery.exe"
if($LASTEXITCODE){throw 'GUI subsystem conversion failed'}
& $Objcopy --subsystem=windows --strip-all "$PSScriptRoot/dist/v0.35.0/widgets.exe"
if($LASTEXITCODE){throw 'Widgets GUI subsystem conversion failed'}
& $Objcopy --subsystem=windows --strip-all "$PSScriptRoot/dist/v0.35.0/editor.exe"
if($LASTEXITCODE){throw 'Editor GUI subsystem conversion failed'}
& $Objcopy --subsystem=windows --strip-all "$PSScriptRoot/dist/v0.35.0/canvas.exe"
if($LASTEXITCODE){throw 'Canvas GUI subsystem conversion failed'}
& $Objcopy --subsystem=windows --strip-all "$PSScriptRoot/dist/v0.35.0/windows.exe"
if($LASTEXITCODE){throw 'Windows GUI subsystem conversion failed'}

& $Objcopy --subsystem=windows --strip-all "$PSScriptRoot/dist/v0.35.0/multiline.exe"
if($LASTEXITCODE){throw "Multiline GUI conversion failed"}

& $Objcopy --subsystem=windows --strip-all "$PSScriptRoot/dist/v0.35.0/document.exe"
if($LASTEXITCODE){throw "Document GUI conversion failed"}

& $Objcopy --subsystem=windows --strip-all "$PSScriptRoot/dist/v0.35.0/primitives.exe"
if($LASTEXITCODE){throw 'Primitives GUI conversion failed'}

& $Objcopy --subsystem=windows --strip-all "$PSScriptRoot/dist/v0.35.0/toolkit.exe"
if($LASTEXITCODE){throw 'Toolkit GUI conversion failed'}

& $Objcopy --subsystem=windows --strip-all "$PSScriptRoot/dist/v0.35.0/compare.exe"
if($LASTEXITCODE){throw 'Comparison GUI conversion failed'}
