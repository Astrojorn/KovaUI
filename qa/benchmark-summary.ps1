param([Parameter(Mandatory=$true)][string]$ResultDir,[string]$OutputPath)
$ErrorActionPreference='Stop'
[Threading.Thread]::CurrentThread.CurrentCulture=[Globalization.CultureInfo]::InvariantCulture
$d=(Resolve-Path -LiteralPath $ResultDir).Path
$s=Get-Content (Join-Path $d 'summary.json') -Raw|ConvertFrom-Json
$r=Import-Csv (Join-Path $d 'resources.csv')
$l=Import-Csv (Join-Path $d 'latency.csv')
$f=Import-Csv (Join-Path $d 'frames.csv')
function Values($a){@($a|Where-Object { $null -ne $_ -and "$_" -ne '' }|ForEach-Object { [double]$_ })}
function Q($a,[double]$p){$v=@(Values $a|Sort-Object);if($v.Count){return [math]::Round($v[[Math]::Max(0,[int][Math]::Ceiling($p*$v.Count)-1)],4)};return $null}
function Avg($a){$v=@(Values $a);if($v.Count){return [math]::Round(($v|Measure-Object -Average).Average,4)};return $null}
function Peak($a){$v=@(Values $a);if($v.Count){return [math]::Round(($v|Measure-Object -Maximum).Maximum,4)};return $null}
if((Q @(4,1,3,2) .5) -ne 2 -or $null -ne (Avg @('',$null))){throw 'Statistics self-check failed'}
if($s.schema -ne 1 -or $s.runs.Count -ne $s.repeats -or $l.Count -ne $s.repeats*$s.latencySamples){throw 'Invalid summary or latency counts'}
$report=[ordered]@{machine=$s.machine;geometry=@($s.runs|Select-Object run,dpi,clientWidth,clientHeight);exeSha256=$s.exeSha256;exeBytes=$s.exeBytes;argusVersion=$s.argusVersion;argusFailedSamples=$s.argusFailedSamples;paced60=$s.paced60;lazyCommit=$s.lazyCommit;windowsGpuCounters=$s.windowsGpuCounters;windowsGpuFailedSamples=$s.windowsGpuFailedSamples;startupExternalMs=@($s.runs.startupExternalMs);startupInternalMs=@($s.runs.startupInternalMs);frames=$f.Count;latency=@{n=$l.Count;internalP50Ms=(Q ($l|ForEach-Object {[double]$_.eventToEndDrawUs/1000}) .5);internalP95Ms=(Q ($l|ForEach-Object {[double]$_.eventToEndDrawUs/1000}) .95);internalMaxMs=(Peak ($l|ForEach-Object {[double]$_.eventToEndDrawUs/1000}));externalP50Ms=(Q $l.postToTitleMs .5);externalP95Ms=(Q $l.postToTitleMs .95);externalMaxMs=(Peak $l.postToTitleMs)};scenarios=[ordered]@{}}
foreach($phase in 'idle','normal','dense','cooldown'){
 $rows=@($r|Where-Object phase -eq $phase)
 if(!$rows.Count){throw "Missing samples for $phase"}
 $cpu=($rows|ForEach-Object {[double]$_.cpuSeconds}|Measure-Object -Sum).Sum
 $elapsed=($rows|ForEach-Object {[double]$_.intervalSeconds}|Measure-Object -Sum).Sum
 if($elapsed -le 0 -or $s.machine.logicalProcessors -le 0){throw 'Invalid time or CPU topology'}
 $m=[ordered]@{resourceSamples=$rows.Count;foregroundSamples=@($rows|Where-Object foreground -eq 'True').Count;cpuTotalPercent=[math]::Round($cpu/$elapsed/$s.machine.logicalProcessors*100,5);privateResidentMiB=(Avg $rows.privateResidentMiB);privateResidentPeakMiB=(Peak $rows.privateResidentMiB);workingSetMiB=(Avg $rows.workingSetMiB);workingSetPeakMiB=(Peak $rows.workingSetMiB);privateCommitMiB=(Avg $rows.privateCommitMiB);gpuPercent=(Avg $rows.gpuPercent);gpuPeakPercent=(Peak $rows.gpuPercent);gpuDedicatedMiB=(Avg $rows.gpuDedicatedMiB);gpuDedicatedPeakMiB=(Peak $rows.gpuDedicatedMiB);gpuSharedMiB=(Avg $rows.gpuSharedMiB);windowsEngineMaxPercent=(Avg $rows.windowsEngineMax);windowsEngineSumPercent=(Avg $rows.windowsEngineSum);windows3DMaxPercent=(Avg $rows.windows3DMax);windowsDedicatedMiB=(Avg $rows.windowsDedicatedMiB);windowsSharedMiB=(Avg $rows.windowsSharedMiB);windowsCommittedMiB=(Avg $rows.windowsCommittedMiB);windowsQueryMs=(Avg $rows.windowsQueryMs)}
 if($phase -in 'normal','dense'){
  $mode=if($phase -eq 'normal'){1}else{2}
  $ff=@($f|Where-Object mode -eq $mode)
  $rr=@($s.runs|ForEach-Object {$_.phases.$phase})
  if($ff.Count -ne ($rr|Measure-Object frames -Sum).Sum){throw "Frame count mismatch for $phase"}
  $interval=@($ff|ForEach-Object {[double]$_.intervalUs/1000})
  $draw=@($ff|ForEach-Object {[double]$_.drawUs/1000})
  $m.frames=$ff.Count;$m.submissionsPerSecond=@($rr.submittedFramesPerSecond)
  $m.visibleMean=Avg $ff.visible;$m.visiblePeak=Peak $ff.visible;$m.imagesMean=Avg $ff.images
  $m.drawP50Ms=Q $draw .5;$m.drawP95Ms=Q $draw .95;$m.drawP99Ms=Q $draw .99
  $m.intervalP50Ms=Q $interval .5;$m.intervalP95Ms=Q $interval .95;$m.intervalP99Ms=Q $interval .99;$m.intervalMaxMs=Peak $interval
  $m.intervalsOver10Ms=@($interval|Where-Object {$_ -gt 10}).Count
 }
 $report.scenarios[$phase]=$m
}
$json=$report|ConvertTo-Json -Depth 10
if($OutputPath){if(Test-Path -LiteralPath $OutputPath){throw 'Output already exists'};[IO.File]::WriteAllText([IO.Path]::GetFullPath($OutputPath),$json)}
$json
