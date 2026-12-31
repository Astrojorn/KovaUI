param(
 [string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.9.0\stability.exe'),
 [ValidateRange(120,600)][int]$ExpectedSeconds=240,
 [string]$OutputDir=(Join-Path $PSScriptRoot ('local\stability-'+[DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss'))),
 [switch]$LazyCommit,
 [switch]$ReviewExisting
)
$ErrorActionPreference='Stop'
[Threading.Thread]::CurrentThread.CurrentCulture=[Globalization.CultureInfo]::InvariantCulture
$Exe=(Resolve-Path -LiteralPath $Exe).Path
if($ReviewExisting){if(!(Test-Path -LiteralPath $OutputDir)){throw 'Existing telemetry directory required'}}else{if(Test-Path -LiteralPath $OutputDir){throw 'Output directory already exists'};New-Item -ItemType Directory -Path $OutputDir|Out-Null}
$OutputDir=(Resolve-Path -LiteralPath $OutputDir).Path
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiSoakResource {
 [DllImport("user32.dll")] public static extern uint GetGuiResources(IntPtr h,uint flags);
}
'@
$psi=[Diagnostics.ProcessStartInfo]::new();$psi.FileName=$Exe;$psi.UseShellExecute=$false;$psi.CreateNoWindow=$true
$psi.RedirectStandardOutput=$true;$psi.RedirectStandardError=$true;if($LazyCommit){$psi.Environment["MIMALLOC_EAGER_COMMIT"]="0"}
$p=$null
$list=[Collections.Generic.List[object]]::new()
try{
 if(!$ReviewExisting){
 $clock=[Diagnostics.Stopwatch]::StartNew()
 $p=[Diagnostics.Process]::Start($psi)
 $out=$p.StandardOutput.ReadToEndAsync();$err=$p.StandardError.ReadToEndAsync()
 $prevCpu=0.0;$prevT=0.0
 while(!$p.HasExited){
  Start-Sleep -Seconds 2
  $p.Refresh();if($p.HasExited){break}
  $t=$clock.Elapsed.TotalSeconds;if($t -gt ($ExpectedSeconds+35)){throw 'Soak timeout'}
  $cpu=$p.TotalProcessorTime.TotalSeconds;$dt=$t-$prevT
  $list.Add([pscustomobject]@{elapsedSeconds=[math]::Round($t,3);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,4);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,4);handles=$p.HandleCount;gdi=[KuiSoakResource]::GetGuiResources($p.Handle,0);user=[KuiSoakResource]::GetGuiResources($p.Handle,1);cpuTotalPercent=[math]::Round(($cpu-$prevCpu)/$dt/[Environment]::ProcessorCount*100,5)})
  $prevT=$t;$prevCpu=$cpu
 }
 if(!$p.WaitForExit(2000)){throw 'Soak did not exit'}
 if(!$out.Wait(2000) -or !$err.Wait(2000)){throw 'Soak pipes did not close'}
 [IO.File]::WriteAllText((Join-Path $OutputDir 'resources.csv'),$out.Result)
 if($err.Result){[IO.File]::WriteAllText((Join-Path $OutputDir 'stderr.txt'),$err.Result)}
 $list|Export-Csv -LiteralPath (Join-Path $OutputDir 'process.csv') -NoTypeInformation -Encoding UTF8
 if($p.ExitCode -ne 0){throw "Soak exit code $($p.ExitCode)"}
 }else{$list=Import-Csv -LiteralPath (Join-Path $OutputDir 'process.csv')}
 $raw=Import-Csv -LiteralPath (Join-Path $OutputDir 'resources.csv')
 $done=@($raw|Where-Object stage -eq 'done');$closed=@($raw|Where-Object stage -eq 'closed')
 $samples=@($raw|Where-Object stage -eq 'sample')
 if($done.Count -ne 1 -or $closed.Count -ne 1 -or [long]$done[0].elapsed_ms -lt ($ExpectedSeconds*1000) -or [long]$done[0].cycle -lt 200 -or $samples.Count -lt 1){throw 'Incomplete soak'}
 # Samples are emitted after a >=1s interval on a 100ms event-driven tick,
 # not on an exact wall-clock grid. Verify actual telemetry coverage instead
 # of an arbitrary expected count that rejects normal scheduler overshoot.
 $previousTime=0L;$previousCycle=0L;$maxGap=0L
 foreach($r in @($samples)+@($done)){
  $time=[long]$r.elapsed_ms;$cycle=[long]$r.cycle;$gap=$time-$previousTime
  if($gap -le 0 -or $gap -gt 2000 -or $cycle -le $previousCycle){throw "Resource telemetry gap/order failure: $gap ms"}
  if($gap -gt $maxGap){$maxGap=$gap}
  $previousTime=$time;$previousCycle=$cycle
 }
 if($list.Count -lt 1 -or [double]$list[-1].elapsedSeconds -lt ($ExpectedSeconds-5)){throw 'Incomplete process telemetry'}
 foreach($row in @($samples)+@($done)){if([int]$row.windows -ne 2 -or [int]$row.targets -ne 2 -or [int]$row.bitmaps -ne 2 -or [int]$row.images -ne 1 -or [int]$row.fonts -gt 16 -or [int]$row.layouts -gt 256 -or [int]$row.image_cpu_bytes -ne 16384 -or [int]$row.image_gpu_bytes -ne 32768){throw 'Resource invariant violated'}}
 foreach($key in 'windows','targets','bitmaps','images','fonts','layouts','image_cpu_bytes','image_gpu_bytes'){if([long]$closed[0].$key -ne 0){throw 'Session resource cleanup failed'}}
 function Stat($rows,$field){$v=@($rows|ForEach-Object {[double]$_.$field});if(!$v.Count){return $null};$m=$v|Measure-Object -Average -Minimum -Maximum;return @{mean=[math]::Round($m.Average,4);min=$m.Minimum;max=$m.Maximum}}
 $early=@($list|Where-Object {[double]$_.elapsedSeconds -ge 10 -and [double]$_.elapsedSeconds -le 30})
 $late=@($list|Where-Object {[double]$_.elapsedSeconds -ge ($ExpectedSeconds-20)})
 $summary=[ordered]@{utc=[DateTime]::UtcNow.ToString('o');exeSha256=(Get-FileHash -LiteralPath $Exe).Hash;elapsedSeconds=[double]$done[0].elapsed_ms/1000;cycles=[long]$done[0].cycle;lazyCommit=[bool]$LazyCommit;resourceSamples=$samples.Count;maxResourceGapMs=$maxGap;reviewedExisting=[bool]$ReviewExisting;processSamples=$list.Count;targetCreations=[long]$done[0].target_creations;targetLosses=[long]$done[0].target_losses;explicitResets=[long]$done[0].explicit_resets;trimCalls=[long]$done[0].trim_calls;sessionClean=$true;workingSetMiB=@{all=(Stat $list workingSetMiB);early=(Stat $early workingSetMiB);late=(Stat $late workingSetMiB)};privateCommitMiB=@{all=(Stat $list privateCommitMiB);early=(Stat $early privateCommitMiB);late=(Stat $late privateCommitMiB)};handles=@{early=(Stat $early handles);late=(Stat $late handles);all=(Stat $list handles)};gdi=@{early=(Stat $early gdi);late=(Stat $late gdi)};user=@{early=(Stat $early user);late=(Stat $late user)};cpuTotalPercent=(Stat $list cpuTotalPercent)}
 $summary|ConvertTo-Json -Depth 8|Set-Content -LiteralPath (Join-Path $OutputDir 'summary.json') -Encoding UTF8
 $summary|ConvertTo-Json -Depth 8
}finally{if($p){if(!$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}};$p.Dispose()}}
