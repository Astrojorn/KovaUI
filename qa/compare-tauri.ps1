param([string]$KovaExe=(Join-Path $PSScriptRoot '..\dist\v0.33.0\compare.exe'),[string]$TauriExe=(Join-Path $PSScriptRoot '..\dist\v0.33.0\tauri-target\release\kovaui-tauri-compare.exe'),[string]$OutputDir=(Join-Path $PSScriptRoot ('..\dist\v0.33.0\compare-'+[Guid]::NewGuid().ToString('N'))),[int]$Pairs=3,[int]$IdleSeconds=4)
$ErrorActionPreference='Stop';$KovaExe=(Resolve-Path -LiteralPath $KovaExe).Path;$TauriExe=(Resolve-Path -LiteralPath $TauriExe).Path
New-Item -ItemType Directory -Path $OutputDir|Out-Null;$OutputDir=(Resolve-Path -LiteralPath $OutputDir).Path
Add-Type -TypeDefinition @'
using System;using System.Runtime.InteropServices;
public static class KuiCompareQA {
 [StructLayout(LayoutKind.Sequential)] public struct Rect{public int L,T,R,B;}
 [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h,out Rect r);
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h,out Rect r);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr z,int x,int y,int w,int he,uint flags);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
}
'@
function Wait-Title($p,[string]$pattern,[int]$seconds=30){
 $deadline=[DateTime]::UtcNow.AddSeconds($seconds)
 do{$p.Refresh();if($p.HasExited){throw "Exited: $($p.ExitCode)"};if($p.MainWindowTitle -match $pattern){return $p.MainWindowTitle};Start-Sleep -Milliseconds 20}while([DateTime]::UtcNow -lt $deadline)
 throw "Title timeout $pattern; got $($p.MainWindowTitle)"
}
function Owned-Ids([int]$root,[string]$profile){
 $ids=[Collections.Generic.HashSet[int]]::new();[void]$ids.Add($root)
 if(!$profile){return ,$ids}
 $wv=@(Get-CimInstance Win32_Process -Filter "Name = 'msedgewebview2.exe'" -Property ProcessId,ParentProcessId,CommandLine)
 $matched=$false
 foreach($x in $wv){if($x.CommandLine -and $x.CommandLine.IndexOf($profile,[StringComparison]::OrdinalIgnoreCase) -ge 0){[void]$ids.Add([int]$x.ProcessId);$matched=$true}}
 for($loop=0;$loop -lt $wv.Count;$loop++){$before=$ids.Count;foreach($x in $wv){if($ids.Contains([int]$x.ParentProcessId)){[void]$ids.Add([int]$x.ProcessId)}};if($before -eq $ids.Count){break}}
 if(!$matched -or $ids.Count -lt 2){throw 'Isolated WebView2 profile not verified'}
 return ,$ids
}
function Snapshot($ids){
 $cpu=0.0;$ws=0.0;$commit=0.0;$live=[Collections.Generic.List[int]]::new()
 foreach($id in $ids){$proc=Get-Process -Id $id -ErrorAction SilentlyContinue;if($proc){$cpu+=$proc.TotalProcessorTime.TotalSeconds;$ws+=$proc.WorkingSet64;$commit+=$proc.PrivateMemorySize64;$live.Add([int]$id)}}
 $private=$null
 try{$filter=($live|ForEach-Object{"IDProcess = $_"}) -join ' OR ';$perf=@(Get-CimInstance Win32_PerfFormattedData_PerfProc_Process -Filter $filter -Property IDProcess,WorkingSetPrivate -ErrorAction Stop);if($perf.Count -eq $live.Count){$private=($perf|Measure-Object WorkingSetPrivate -Sum).Sum/1MB}}catch{}
 return [pscustomobject]@{cpu=$cpu;ws=$ws/1MB;commit=$commit/1MB;privateResident=$private;ids=@($live|Sort-Object)}
}
function Gpu($ids){
 try{
  $filter=($ids|ForEach-Object{"Name LIKE 'pid[_]"+$_+"[_]%'"}) -join ' OR '
  $engine=@(Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine -Filter $filter -Property Name,UtilizationPercentage -ErrorAction Stop)
  $mem=@(Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory -Filter $filter -Property Name,DedicatedUsage,SharedUsage -ErrorAction Stop)
  return [pscustomobject]@{dedicated=if($mem.Count){($mem|Measure-Object DedicatedUsage -Sum).Sum/1MB}else{$null};shared=if($mem.Count){($mem|Measure-Object SharedUsage -Sum).Sum/1MB}else{$null};engineSum=if($engine.Count){($engine|Measure-Object UtilizationPercentage -Sum).Sum}else{$null};counterRows=$mem.Count}
 }catch{return [pscustomobject]@{dedicated=$null;shared=$null;engineSum=$null;counterRows=0}}
}
function Median($values){$v=@($values|Where-Object{$null -ne $_ -and "$_" -ne ''}|Sort-Object);if(!$v.Count){return $null};$m=[int][math]::Floor($v.Count/2);if($v.Count%2){return $v[$m]};return ($v[$m-1]+$v[$m])/2}
$rows=[Collections.Generic.List[object]]::new();$p=$null
try{
 foreach($scenario in @('empty','list')){for($pair=1;$pair -le $Pairs;$pair++){
   $order=if($pair%2){@('KovaUI','Tauri')}else{@('Tauri','KovaUI')}
   foreach($engine in $order){
    $profile='';$exe=$KovaExe;$args="--$scenario"
    if($engine -eq 'Tauri'){$exe=$TauriExe;$profile=Join-Path $OutputDir ('profile-'+$scenario+'-'+$pair);$args+=' --data-dir "'+$profile+'"'}
    $sw=[Diagnostics.Stopwatch]::StartNew();$p=Start-Process -FilePath $exe -ArgumentList $args -PassThru
    $title=Wait-Title $p "KUI Compare / $scenario / ready \d+x\d+ first \d+ end \d+" 45
    $readyMs=$sw.ElapsedMilliseconds;$h=$p.MainWindowHandle
    $client=New-Object KuiCompareQA+Rect;$outer=New-Object KuiCompareQA+Rect
    if(![KuiCompareQA]::GetClientRect($h,[ref]$client) -or ![KuiCompareQA]::GetWindowRect($h,[ref]$outer)){throw 'Window dimensions missing'}
    $dpi=[KuiCompareQA]::GetDpiForWindow($h);$wantW=[int](600*$dpi/96);$wantH=[int](400*$dpi/96)
    $ww=$wantW+($outer.R-$outer.L)-($client.R-$client.L);$wh=$wantH+($outer.B-$outer.T)-($client.B-$client.T)
    if(![KuiCompareQA]::SetWindowPos($h,[IntPtr]::Zero,0,0,$ww,$wh,0x16)){throw 'Resize failed'}
    $title=Wait-Title $p "KUI Compare / $scenario / ready 600x400 first 0 end (\d+)" 20
    $visible=0;if($title -match 'end (\d+)$'){$visible=[int]$Matches[1]}
    if($scenario -eq 'list' -and $visible -ne 12){throw "Expected 12 virtual rows, observed $visible"}
    Start-Sleep -Milliseconds 1200
    if(![KuiCompareQA]::GetClientRect($h,[ref]$client) -or ($client.R-$client.L) -ne $wantW -or ($client.B-$client.T) -ne $wantH){throw 'Client size not matched'}
    $ids1=Owned-Ids $p.Id $profile;$a=Snapshot $ids1;$sw=[Diagnostics.Stopwatch]::StartNew();Start-Sleep -Seconds $IdleSeconds
    $ids2=Owned-Ids $p.Id $profile;$b=Snapshot $ids2;$elapsed=$sw.Elapsed.TotalSeconds
    $stable=(($a.ids -join ',') -eq ($b.ids -join ','));$cpu=if($stable){[math]::Round(($b.cpu-$a.cpu)/$elapsed/[Environment]::ProcessorCount*100,6)}else{$null};$gpu=Gpu $ids2
    $result=[pscustomobject]@{engine=$engine;scenario=$scenario;pair=$pair;readyMs=$readyMs;dpi=$dpi;clientWidth=$wantW;clientHeight=$wantH;visibleRows=$visible;ownedPids=$ids2.Count;stablePids=$stable;idleSeconds=[math]::Round($elapsed,3);cpuTotalPercent=$cpu;workingSetMiB=[math]::Round($b.ws,3);privateResidentMiB=if($null -ne $b.privateResident){[math]::Round($b.privateResident,3)}else{$null};privateCommitMiB=[math]::Round($b.commit,3);gpuDedicatedMiB=if($null -ne $gpu.dedicated){[math]::Round($gpu.dedicated,3)}else{$null};gpuSharedMiB=if($null -ne $gpu.shared){[math]::Round($gpu.shared,3)}else{$null};gpuEngineSum=$gpu.engineSum;gpuCounterRows=$gpu.counterRows}
    $rows.Add($result);$result|ConvertTo-Json -Compress;$rows|Export-Csv (Join-Path $OutputDir 'raw.csv') -NoTypeInformation -Encoding utf8
    $p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(10000) -or $p.ExitCode -ne 0){throw 'Fixture close failed'};$p.Dispose();$p=$null;Start-Sleep -Milliseconds 800
   }
 }}
 $summary=[Collections.Generic.List[object]]::new()
 foreach($scenario in @('empty','list')){foreach($engine in @('KovaUI','Tauri')){
  $a=@($rows|Where-Object {$_.engine -eq $engine -and $_.scenario -eq $scenario})
  $summary.Add([pscustomobject]@{scenario=$scenario;engine=$engine;samples=$a.Count;readyMs=Median $a.readyMs;ownedPids=Median $a.ownedPids;privateResidentMiB=Median $a.privateResidentMiB;workingSetMiB=Median $a.workingSetMiB;privateCommitMiB=Median $a.privateCommitMiB;cpuTotalPercent=Median $a.cpuTotalPercent;gpuDedicatedMiB=Median $a.gpuDedicatedMiB;gpuSharedMiB=Median $a.gpuSharedMiB;gpuEngineSum=Median $a.gpuEngineSum})
 }}
 $meta=[ordered]@{utc=[DateTime]::UtcNow.ToString('o');tauriVersion='2.12.7';pairs=$Pairs;idleSecondsRequested=$IdleSeconds;logicalProcessors=[Environment]::ProcessorCount;kovaExeBytes=(Get-Item $KovaExe).Length;tauriExeBytes=(Get-Item $TauriExe).Length;kovaSha256=(Get-FileHash $KovaExe).Hash;tauriSha256=(Get-FileHash $TauriExe).Hash;note='Fresh isolated WebView2 profile per Tauri process. Total WS may count shared pages twice; private resident preferred. Ready title observed, not physical presentation. Idle only.';medians=$summary}
 $meta|ConvertTo-Json -Depth 7|Set-Content (Join-Path $OutputDir 'summary.json') -Encoding utf8;$meta|ConvertTo-Json -Depth 7
}finally{if($p){if(!$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(5000)){$p.Kill()}};$p.Dispose()}}
