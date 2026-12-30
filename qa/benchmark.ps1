[CmdletBinding()]
param(
 [string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.6.0\benchmark.exe'),
 [string]$OutputDir=(Join-Path $PSScriptRoot ('local\benchmark-'+[DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss'))),
 [ValidateRange(1,5)][int]$Repeats=3,
 [ValidateRange(5,60)][int]$IdleSeconds=10,
 [ValidateRange(640,3840)][int]$Width=1280,
 [ValidateRange(480,2160)][int]$Height=800,
 [ValidateRange(10,100)][int]$LatencySamples=30,
 [string]$ArgusExe=(Join-Path $env:ProgramFiles 'Argus\argus.exe'),
 [switch]$NoArgus,
 [switch]$Paced60,
 [switch]$GpuCounters,
 [switch]$LazyCommit
)
$ErrorActionPreference='Stop'
[Threading.Thread]::CurrentThread.CurrentCulture=[Globalization.CultureInfo]::InvariantCulture
$Exe=(Resolve-Path -LiteralPath $Exe).Path
if(Test-Path -LiteralPath $OutputDir){throw 'Output directory already exists; choose a new directory'}
[void](New-Item -ItemType Directory -Path $OutputDir)
$OutputDir=(Resolve-Path -LiteralPath $OutputDir).Path
Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class KuiBench {
 [StructLayout(LayoutKind.Sequential)] public struct Rect {public int Left,Top,Right,Bottom;}
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr h,StringBuilder b,int c);
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr z,int x,int y,int w,int he,uint flags);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h,out Rect r);
 [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
 [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
 [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
 public static string Title(IntPtr h){var b=new StringBuilder(256);GetWindowText(h,b,b.Capacity);return b.ToString();}
}
'@
function Quantile($Values,[double]$q) {
 $a=@($Values|Where-Object {$null -ne $_}|Sort-Object)
 if(!$a.Count){return $null}
 return [double]$a[[Math]::Max(0,[int][Math]::Ceiling($q*$a.Count)-1)]
}
function Stats($Values,[double]$Scale=1) {
 $a=@($Values|Where-Object {$null -ne $_})
 if(!$a.Count){return $null}
 $m=$a|Measure-Object -Average -Minimum -Maximum
 return [ordered]@{n=$a.Count;mean=[math]::Round($m.Average/$Scale,4);min=[math]::Round($m.Minimum/$Scale,4);p50=[math]::Round((Quantile $a 0.50)/$Scale,4);p95=[math]::Round((Quantile $a 0.95)/$Scale,4);p99=[math]::Round((Quantile $a 0.99)/$Scale,4);max=[math]::Round($m.Maximum/$Scale,4)}
}
if((Quantile @(30,10,20,40) 0.5) -ne 20 -or (Quantile @(1,2,3,4) 0.95) -ne 4 -or $null -ne (Stats @())){throw 'statistics self-check failed'}
$script:bridge=$null
$script:rpcId=0
$script:argusVersion=$null
$script:argusFailures=0
function Rpc($Method,$Params) {
 $script:rpcId++
 $msg=@{jsonrpc='2.0';id=$script:rpcId;method=$Method;params=$Params}
 $script:bridge.StandardInput.WriteLine(($msg|ConvertTo-Json -Compress -Depth 8))
 $task=$script:bridge.StandardOutput.ReadLineAsync()
 if(!$task.Wait(2000) -or !$task.Result){throw 'Argus response timeout'}
 $r=$task.Result|ConvertFrom-Json
 if($r.id -ne $script:rpcId -or $r.error){throw 'Argus protocol response invalid'}
 return $r.result
}
function Close-Argus {
 if($script:bridge){try{$script:bridge.StandardInput.Close();if(!$script:bridge.WaitForExit(1000)){$script:bridge.Kill()}}finally{$script:bridge.Dispose();$script:bridge=$null}}
}
function Start-Argus {
 if($NoArgus -or !(Test-Path -LiteralPath $ArgusExe)){return}
 try {
  $psi=[Diagnostics.ProcessStartInfo]::new()
  $psi.FileName=(Resolve-Path -LiteralPath $ArgusExe).Path;$psi.Arguments='--mcp'
  $psi.UseShellExecute=$false;$psi.CreateNoWindow=$true;$psi.RedirectStandardInput=$true;$psi.RedirectStandardOutput=$true
  $script:bridge=[Diagnostics.Process]::Start($psi)
  $r=Rpc 'initialize' @{protocolVersion='2024-11-05';capabilities=@{};clientInfo=@{name='KovaUI-benchmark';version='0.6.0'}}
  $script:argusVersion=$r.serverInfo.version
  $script:bridge.StandardInput.WriteLine('{"jsonrpc":"2.0","method":"notifications/initialized"}')
 }catch{Write-Warning 'Argus unavailable; GPU and private resident metrics will be null.';Close-Argus}
}
function Argus-Sample([int]$ProcessId) {
 if(!$script:bridge){return $null}
 try{
  $r=Rpc 'tools/call' @{name='get_process';arguments=@{pid=$ProcessId}}
  if($r.isError){$script:argusFailures++;return $null}
  $a=$r.content[0].text|ConvertFrom-Json
  if($a.pid -and [int]$a.pid -ne $ProcessId){throw 'Unexpected Argus process'}
  if($null -eq $a.gpuPercent -and $null -eq $a.privateMemoryMiB){$script:argusFailures++;return $null}
  return $a
 }catch{
  $script:argusFailures++
  if($_.Exception.Message -match 'timeout|protocol|Unexpected Argus'){Write-Warning 'Argus bridge stopped; missing samples remain null.';Close-Argus}
  return $null
 }
}
function Wait-Title($p,[IntPtr]$h,[string]$Pattern,[int]$Timeout=8000) {
 $sw=[Diagnostics.Stopwatch]::StartNew()
 do{
  if($p.HasExited){throw "Benchmark exited before '$Pattern' (code $($p.ExitCode))"}
  $t=[KuiBench]::Title($h)
  if($t -match $Pattern){return $t}
  Start-Sleep -Milliseconds 1
 }while($sw.ElapsedMilliseconds -lt $Timeout)
 throw "Timeout '$Pattern', last title '$t'"
}
function Key([IntPtr]$h,[int]$key) {
 if(![KuiBench]::PostMessage($h,0x100,[IntPtr]$key,[IntPtr]::Zero)){throw 'PostMessage failed'}
}
$script:cimFailures=0
function Windows-GpuSample([int]$ProcessId){
 if(!$GpuCounters){return $null}
 try{
  # WQL literal underscores constrain the query to this particular PID.
  $filter="Name LIKE 'pid[_]${ProcessId}[_]%'"
  $prefix='^pid_'+$ProcessId+'_'
  $timer=[Diagnostics.Stopwatch]::StartNew()
  $eng=@(Get-CimInstance -ClassName Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine -Filter $filter -Property Name,UtilizationPercentage -ErrorAction Stop|Where-Object Name -match $prefix)
  $mem=@(Get-CimInstance -ClassName Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory -Filter $filter -Property Name,DedicatedUsage,SharedUsage,TotalCommitted -ErrorAction Stop|Where-Object Name -match $prefix)
  if(!$eng.Count -or !$mem.Count){$script:cimFailures++;return $null}
  $threeD=@($eng|Where-Object Name -match 'engtype_3D$')
  return [pscustomobject]@{engineCount=$eng.Count;engineMax=($eng|Measure-Object UtilizationPercentage -Maximum).Maximum;engineSum=($eng|Measure-Object UtilizationPercentage -Sum).Sum;threeDMax=if($threeD.Count){($threeD|Measure-Object UtilizationPercentage -Maximum).Maximum}else{$null};dedicatedMiB=($mem|Measure-Object DedicatedUsage -Sum).Sum/1MB;sharedMiB=($mem|Measure-Object SharedUsage -Sum).Sum/1MB;committedMiB=($mem|Measure-Object TotalCommitted -Sum).Sum/1MB;queryMs=$timer.Elapsed.TotalMilliseconds}
 }catch{$script:cimFailures++;return $null}
}
function Snapshot($p,$clock) {
 $p.Refresh()
 if($p.HasExited){throw 'Process exited during sample'}
 $stamp=$clock.Elapsed.TotalSeconds
 $cpu=$p.TotalProcessorTime.TotalSeconds
 $ws=$p.WorkingSet64/1MB;$commit=$p.PrivateMemorySize64/1MB
 $a=Argus-Sample $p.Id
 $g=Windows-GpuSample $p.Id
 return [pscustomobject]@{t=$stamp;cpu=$cpu;workingSetMiB=[math]::Round($ws,4);privateCommitMiB=[math]::Round($commit,4);privateResidentMiB=$a.privateMemoryMiB;gpuPercent=$a.gpuPercent;gpuDedicatedMiB=$a.gpuDedicatedMiB;gpuSharedMiB=$a.gpuSharedMiB;windowsEngineCount=$g.engineCount;windowsEngineMax=$g.engineMax;windowsEngineSum=$g.engineSum;windows3DMax=$g.threeDMax;windowsDedicatedMiB=$g.dedicatedMiB;windowsSharedMiB=$g.sharedMiB;windowsCommittedMiB=$g.committedMiB;windowsQueryMs=$g.queryMs}
}
function Resource-Phase($p,[IntPtr]$h,[int]$Run,[string]$Phase,[int]$Seconds,[string]$DonePattern='') {
 $clock=[Diagnostics.Stopwatch]::StartNew()
 $list=[Collections.Generic.List[object]]::new()
 $prev=Snapshot $p $clock
 $next=1.0
 do {
  $left=$next-$clock.Elapsed.TotalSeconds
  if($left -gt 0){Start-Sleep -Milliseconds ([int]($left*1000))}
  if($p.HasExited){throw 'Benchmark died during phase'}
  if([KuiBench]::IsIconic($h) -or ![KuiBench]::IsWindowVisible($h)){throw 'Benchmark window was minimized or hidden'}
  if($DonePattern -and [KuiBench]::Title($h) -match $DonePattern){break}
  $s=Snapshot $p $clock
  if($DonePattern -and [KuiBench]::Title($h) -match $DonePattern){break}
  $dt=$s.t-$prev.t
  if($dt -gt 0){
   $list.Add([pscustomobject]@{run=$Run;phase=$Phase;elapsedSeconds=[math]::Round($s.t,5);intervalSeconds=[math]::Round($dt,5);cpuSeconds=[math]::Round($s.cpu-$prev.cpu,6);cpuTotalPercent=[math]::Round(($s.cpu-$prev.cpu)/$dt/[Environment]::ProcessorCount*100,5);workingSetMiB=$s.workingSetMiB;privateCommitMiB=$s.privateCommitMiB;foreground=([KuiBench]::GetForegroundWindow() -eq $h);privateResidentMiB=$s.privateResidentMiB;gpuPercent=$s.gpuPercent;gpuDedicatedMiB=$s.gpuDedicatedMiB;gpuSharedMiB=$s.gpuSharedMiB;windowsEngineCount=$s.windowsEngineCount;windowsEngineMax=$s.windowsEngineMax;windowsEngineSum=$s.windowsEngineSum;windows3DMax=$s.windows3DMax;windowsDedicatedMiB=$s.windowsDedicatedMiB;windowsSharedMiB=$s.windowsSharedMiB;windowsCommittedMiB=$s.windowsCommittedMiB;windowsQueryMs=$s.windowsQueryMs})
  }
  $prev=$s
  $next=[math]::Floor($clock.Elapsed.TotalSeconds)+1
 }while($clock.Elapsed.TotalSeconds -lt $Seconds)
 if(!$list.Count){throw "No complete resource sample in $Phase"}
 return $list.ToArray()
}
function Resource-Summary($Rows) {
 $elapsed=($Rows|Measure-Object intervalSeconds -Sum).Sum
 $cpu=($Rows|Measure-Object cpuSeconds -Sum).Sum
 return [ordered]@{samples=$Rows.Count;foregroundSamples=@($Rows|Where-Object foreground).Count;seconds=[math]::Round($elapsed,4);cpuTotalPercent=[math]::Round($cpu/$elapsed/[Environment]::ProcessorCount*100,5);cpuSingleCoreEquivalentPercent=[math]::Round($cpu/$elapsed*100,4);workingSetMiB=(Stats $Rows.workingSetMiB);privateCommitMiB=(Stats $Rows.privateCommitMiB);privateResidentMiB=(Stats $Rows.privateResidentMiB);gpuPercent=(Stats $Rows.gpuPercent);gpuDedicatedMiB=(Stats $Rows.gpuDedicatedMiB);gpuSharedMiB=(Stats $Rows.gpuSharedMiB);windowsEngineMax=(Stats $Rows.windowsEngineMax);windowsEngineSum=(Stats $Rows.windowsEngineSum);windows3DMax=(Stats $Rows.windows3DMax);windowsDedicatedMiB=(Stats $Rows.windowsDedicatedMiB);windowsSharedMiB=(Stats $Rows.windowsSharedMiB);windowsCommittedMiB=(Stats $Rows.windowsCommittedMiB);windowsQueryMs=(Stats $Rows.windowsQueryMs)}
}
$machine=[ordered]@{os=[Environment]::OSVersion.VersionString;logicalProcessors=[Environment]::ProcessorCount;outerWidth=$Width;outerHeight=$Height;cpuName=$env:PROCESSOR_IDENTIFIER}
try{$machine.cpuName=(Get-CimInstance Win32_Processor -ErrorAction Stop|Select-Object -First 1 -ExpandProperty Name)}catch{}
try{$machine.videoControllers=@(Get-CimInstance Win32_VideoController -ErrorAction Stop|Select-Object Name,DriverVersion,CurrentHorizontalResolution,CurrentVerticalResolution,CurrentRefreshRate)}catch{}
$allResources=[Collections.Generic.List[object]]::new()
$allLatency=[Collections.Generic.List[object]]::new()
$allFrames=[Collections.Generic.List[object]]::new()
$runs=[Collections.Generic.List[object]]::new()
$p=$null
Start-Argus
try{
 for($run=1;$run -le $Repeats;$run++){
  Write-Host "Run $run/$Repeats"
  $psi=[Diagnostics.ProcessStartInfo]::new()
  $psi.FileName=$Exe;if($Paced60){$psi.Arguments="--paced-60"};if($LazyCommit){$psi.Environment["MIMALLOC_EAGER_COMMIT"]="0"};$psi.UseShellExecute=$false;$psi.CreateNoWindow=$true
  $psi.RedirectStandardOutput=$true;$psi.RedirectStandardError=$true
  $launch=[Diagnostics.Stopwatch]::StartNew()
  $p=[Diagnostics.Process]::Start($psi)
  $out=$p.StandardOutput.ReadToEndAsync();$err=$p.StandardError.ReadToEndAsync()
  $h=[IntPtr]::Zero
  do{if($p.HasExited){throw "Benchmark exited on startup: $($p.ExitCode)"};$p.Refresh();$h=$p.MainWindowHandle;if($h -ne [IntPtr]::Zero){break};Start-Sleep -Milliseconds 5}while($launch.ElapsedMilliseconds -lt 8000)
  if($h -eq [IntPtr]::Zero){throw 'Benchmark window unavailable'}
  $first=Wait-Title $p $h '^KUIBENCH\|ready\|\d+\|'
  $launchMs=$launch.Elapsed.TotalMilliseconds
  $firstFields=$first.Split('|')
  if(![KuiBench]::SetWindowPos($h,[IntPtr]::Zero,0,0,$Width,$Height,0x16)){throw 'SetWindowPos failed'}
  Start-Sleep -Milliseconds 750
  $rect=New-Object KuiBench+Rect
  if(![KuiBench]::GetClientRect($h,[ref]$rect)){throw 'Client rect unavailable'}
  $dpi=[KuiBench]::GetDpiForWindow($h)
  if(!$dpi){throw 'DPI unavailable'}
  $idleTitle=[KuiBench]::Title($h)
  $idle=@(Resource-Phase $p $h $run 'idle' $IdleSeconds)
  if([KuiBench]::Title($h) -ne $idleTitle){throw "Unexpected input/title change during idle"}
  foreach($row in $idle){$allResources.Add($row)}
  $latency=[Collections.Generic.List[object]]::new()
  for($i=1;$i -le $LatencySamples;$i++){
   $sw=[Diagnostics.Stopwatch]::StartNew()
   Key $h 76
   $title=Wait-Title $p $h ('^KUIBENCH\|ack\|'+$i+'\|')
   $elapsed=$sw.Elapsed.TotalMilliseconds
   $f=$title.Split('|')
   if($f.Count -ne 5){throw 'Malformed latency title'}
   $row=[pscustomobject]@{run=$run;index=$i;postToTitleMs=[math]::Round($elapsed,5);eventToEndDrawUs=[long]$f[3];drawUs=[long]$f[4]}
   $latency.Add($row);$allLatency.Add($row)
   Start-Sleep -Milliseconds 25
  }
  $phases=[ordered]@{}
  foreach($mode in 1,2){
   $name=if($mode -eq 1){'normal'}else{'dense'}
   Key $h (64+$mode)
   [void](Wait-Title $p $h ('^KUIBENCH\|running\|'+$mode+'$') 10000)
   $resources=@(Resource-Phase $p $h $run $name 14 ('^KUIBENCH\|done\|'+$mode+'\|'))
   foreach($row in $resources){$allResources.Add($row)}
   $done=Wait-Title $p $h ('^KUIBENCH\|done\|'+$mode+'\|') 8000
   $phases[$name]=[ordered]@{title=$done;resources=(Resource-Summary $resources)}
   Start-Sleep -Milliseconds 500
  }
  $cooldown=@(Resource-Phase $p $h $run "cooldown" 5)
  foreach($row in $cooldown){$allResources.Add($row)}
  Key $h 27
  if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw "Benchmark failed to close normally ($($p.ExitCode))"}
  if(!$out.Wait(2000) -or !$err.Wait(2000)){throw 'Output pipe did not close'}
  $raw=$out.Result
  [IO.File]::WriteAllText((Join-Path $OutputDir "run-$run-frames.txt"),$raw)
  if($err.Result){[IO.File]::WriteAllText((Join-Path $OutputDir "run-$run-stderr.txt"),$err.Result)}
  $frames=[Collections.Generic.List[object]]::new()
  $headers=@{}
  foreach($line in ($raw -split '\r?\n')){
   if(!$line){continue};$f=$line.Split(',')
   if($f[0] -eq 'phase' -and $f.Count -eq 5){if($headers.ContainsKey([int]$f[1])){throw "Duplicate phase header"};$headers[[int]$f[1]]=@{elapsedUs=[long]$f[2];zoomPermille=[int]$f[3];count=[int]$f[4]}}
   elseif($f[0] -eq 'frame' -and $f.Count -eq 7){$row=[pscustomobject]@{run=$run;mode=[int]$f[1];index=[int]$f[2];drawUs=[long]$f[3];intervalUs=[long]$f[4];visible=[int]$f[5];images=[int]$f[6]};$frames.Add($row);$allFrames.Add($row)}
   else{throw "Unexpected stdout row '$line'"}
  }
  foreach($mode in 1,2){
   $name=if($mode -eq 1){'normal'}else{'dense'}
   $m=$headers[$mode]
   $rows=@($frames|Where-Object mode -eq $mode)
   if(!$m -or $m.elapsedUs -lt 12000000 -or $m.elapsedUs -gt 16000000 -or $rows.Count -ne $m.count -or $rows.Count -lt 10){throw "Invalid frame sample $name"}
   for($j=0;$j -lt $rows.Count;$j++){if($rows[$j].index -ne ($j+1) -or $rows[$j].drawUs -le 0 -or $rows[$j].intervalUs -le 0 -or $rows[$j].visible -le 0){throw 'Invalid frame row'}}
   $sum=($rows|Measure-Object intervalUs -Sum).Sum
   if([math]::Abs($m.elapsedUs-$sum) -gt ($rows.Count+100)){throw 'Frame interval accounting mismatch'}
   $phases[$name].elapsedSeconds=$m.elapsedUs/1e6
   $phases[$name].zoomPermille=$m.zoomPermille
   $phases[$name].frames=$rows.Count
   $phases[$name].submittedFramesPerSecond=[math]::Round($rows.Count/($m.elapsedUs/1e6),3)
   $phases[$name].drawMs=Stats $rows.drawUs 1000
   $phases[$name].completionIntervalMs=Stats $rows.intervalUs 1000
   $phases[$name].visible=Stats $rows.visible
   $phases[$name].images=Stats $rows.images
  }
  $result=[ordered]@{run=$run;startupExternalMs=[math]::Round($launchMs,3);startupInternalMs=[math]::Round([long]$firstFields[2]/1000,3);dpi=$dpi;clientWidth=$rect.Right-$rect.Left;clientHeight=$rect.Bottom-$rect.Top;idle=(Resource-Summary $idle);cooldown=(Resource-Summary $cooldown);latency=@{postToTitleMs=(Stats $latency.postToTitleMs);eventToEndDrawMs=(Stats $latency.eventToEndDrawUs 1000);drawMs=(Stats $latency.drawUs 1000)};phases=$phases}
  $runs.Add([pscustomobject]$result)
  $result|ConvertTo-Json -Depth 12|Set-Content -LiteralPath (Join-Path $OutputDir "run-$run.json") -Encoding UTF8
  Write-Host ("Completed run {0}: normal {1:N1} submissions/s; dense {2:N1}" -f $run,$phases.normal.submittedFramesPerSecond,$phases.dense.submittedFramesPerSecond)
  $p.Dispose();$p=$null
 }
 $allResources|Export-Csv -LiteralPath (Join-Path $OutputDir 'resources.csv') -NoTypeInformation -Encoding UTF8
 $allLatency|Export-Csv -LiteralPath (Join-Path $OutputDir 'latency.csv') -NoTypeInformation -Encoding UTF8
 $allFrames|Export-Csv -LiteralPath (Join-Path $OutputDir 'frames.csv') -NoTypeInformation -Encoding UTF8
 $summary=[ordered]@{schema=1;utc=[DateTime]::UtcNow.ToString('o');exeSha256=(Get-FileHash -LiteralPath $Exe).Hash;exeBytes=(Get-Item -LiteralPath $Exe).Length;machine=$machine;argusVersion=$script:argusVersion;argusFailedSamples=$script:argusFailures;paced60=[bool]$Paced60;lazyCommit=[bool]$LazyCommit;windowsGpuCounters=[bool]$GpuCounters;windowsGpuFailedSamples=$script:cimFailures;repeats=$Repeats;idleSeconds=$IdleSeconds;latencySamples=$LatencySamples;runs=$runs.ToArray()}
 $summary|ConvertTo-Json -Depth 12|Set-Content -LiteralPath (Join-Path $OutputDir 'summary.json') -Encoding UTF8
 Write-Host "Results: $OutputDir"
}finally{
 if($p){try{if(!$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}}finally{$p.Dispose()}}
 Close-Argus
}
