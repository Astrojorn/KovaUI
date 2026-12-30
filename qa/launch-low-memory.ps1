[CmdletBinding()]
param(
 [Parameter(Mandatory=$true)][string]$Exe,
 [string[]]$Arguments=@(),
 [switch]$Wait
)
$ErrorActionPreference='Stop'
$path=(Resolve-Path -LiteralPath $Exe).Path
if([IO.Path]::GetExtension($path) -ne '.exe' -or !(Test-Path -LiteralPath $path -PathType Leaf)){throw 'Select a KovaUI executable'}
$psi=[Diagnostics.ProcessStartInfo]::new()
$psi.FileName=$path
$psi.WorkingDirectory=[IO.Path]::GetDirectoryName($path)
$psi.UseShellExecute=$false
$psi.CreateNoWindow=$false
foreach($a in $Arguments){$psi.ArgumentList.Add($a)}
# This option is applied to this child process only. No registry, system or user environment changes.
$psi.Environment['MIMALLOC_EAGER_COMMIT']='0'
$p=[Diagnostics.Process]::Start($psi)
try{
 if($Wait){$p.WaitForExit();exit $p.ExitCode}
 [pscustomobject]@{processId=$p.Id;profile='mimalloc_lazy_commit'}
}finally{$p.Dispose()}
