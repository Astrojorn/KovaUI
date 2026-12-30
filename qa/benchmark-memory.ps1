param(
 [string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.9.0\benchmark.exe'),
 [string]$OutputDir=(Join-Path $PSScriptRoot ('local\benchmark-memory-'+[DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss'))),
 [ValidateRange(1,5)][int]$Pairs=2,
 [ValidateRange(3,30)][int]$IdleSeconds=5,
 [switch]$CompareReserve,
 [switch]$CompareLazyCommit
)
if($CompareReserve -and $CompareLazyCommit){throw 'Choose one intervention'}
$ErrorActionPreference='Stop';[Threading.Thread]::CurrentThread.CurrentCulture=[Globalization.CultureInfo]::InvariantCulture
$Exe=(Resolve-Path -LiteralPath $Exe).Path
if(Test-Path -LiteralPath $OutputDir){throw 'Output exists'}
New-Item -ItemType Directory -Path $OutputDir|Out-Null
$OutputDir=(Resolve-Path -LiteralPath $OutputDir).Path
Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class KuiMem {
 [StructLayout(LayoutKind.Sequential)] public struct Rect{public int L,T,R,B;}
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr h,StringBuilder b,int c);
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr z,int x,int y,int w,int he,uint flags);
 [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h,out Rect r);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 public static string Title(IntPtr h){var b=new StringBuilder(256);GetWindowText(h,b,b.Capacity);return b.ToString();}
}
'@
function WaitTitle($p,$h,$pattern){
 $timer=[Diagnostics.Stopwatch]::StartNew()
 do{if($p.HasExited){throw "Process exited $($p.ExitCode)"};$t=[KuiMem]::Title($h);if($t -match $pattern){return $t};Start-Sleep -Milliseconds 5}while($timer.ElapsedMilliseconds -lt 8000)
 throw "Timeout waiting for $pattern; got $t"
}
function Key($h,$key){if(![KuiMem]::PostMessage($h,0x100,[IntPtr]$key,[IntPtr]::Zero)){throw 'PostMessage failed'}}
$rows=[Collections.Generic.List[object]]::new()
function Phase($p,$pair,$mode,$phase,$dpi,$width,$height){
 for($i=1;$i -le $IdleSeconds;$i++){Start-Sleep -Seconds 1;$p.Refresh();if($p.HasExited){throw 'Process exited during memory sampling'};$rows.Add([pscustomobject]@{pair=$pair;cache=$mode;stage=$phase;sample=$i;dpi=$dpi;clientWidth=$width;clientHeight=$height;privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,4);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,4);handles=$p.HandleCount})}
}
$p=$null
try{
 for($pair=1;$pair -le $Pairs;$pair++){
  $order=if($pair%2){@('off','on')}else{@('on','off')}
  foreach($mode in $order){
   $psi=[Diagnostics.ProcessStartInfo]::new();$psi.FileName=$Exe;if($CompareLazyCommit){[void]$psi.Environment.Remove('MIMALLOC_EAGER_COMMIT');if($mode -eq 'on'){$psi.Environment['MIMALLOC_EAGER_COMMIT']='0'}}elseif($mode -eq 'off'){if($CompareReserve){$psi.Arguments='--no-reserve'}else{$psi.Arguments='--no-text-cache'}}
   $psi.UseShellExecute=$false;$psi.CreateNoWindow=$true;$psi.RedirectStandardError=$true;$psi.RedirectStandardOutput=$true
   $p=[Diagnostics.Process]::Start($psi);$out=$p.StandardOutput.ReadToEndAsync();$err=$p.StandardError.ReadToEndAsync()
   $h=[IntPtr]::Zero;$timer=[Diagnostics.Stopwatch]::StartNew()
   do{if($p.HasExited){throw "Startup failed $($p.ExitCode)"};$p.Refresh();$h=$p.MainWindowHandle;if($h -ne [IntPtr]::Zero){break};Start-Sleep -Milliseconds 10}while($timer.ElapsedMilliseconds -lt 8000)
   if($h -eq [IntPtr]::Zero){throw 'Window not found'}
   [void](WaitTitle $p $h '^KUIBENCH\|ready')
   if(![KuiMem]::SetWindowPos($h,[IntPtr]::Zero,0,0,1280,800,0x16)){throw 'SetWindowPos failed'}
   Start-Sleep -Milliseconds 750
   $r=New-Object KuiMem+Rect;if(![KuiMem]::GetClientRect($h,[ref]$r)){throw 'Client rectangle unavailable'}
   $dpi=[KuiMem]::GetDpiForWindow($h)
   Phase $p $pair $mode 'initial_idle' $dpi ($r.R-$r.L) ($r.B-$r.T)
   for($i=1;$i -le 30;$i++){Key $h 76;[void](WaitTitle $p $h ('^KUIBENCH\|ack\|'+$i+'\|'));Start-Sleep -Milliseconds 25}
   Phase $p $pair $mode 'after_input_idle' $dpi ($r.R-$r.L) ($r.B-$r.T)
   Key $h 27;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw "Probe failed $($p.ExitCode)"}
   $p.Dispose();$p=$null
  }
 }
 $rows|Export-Csv -LiteralPath (Join-Path $OutputDir 'memory.csv') -NoTypeInformation -Encoding UTF8
 $intervention=if($CompareLazyCommit){"mimalloc_lazy_commit"}elseif($CompareReserve){"scene_reserve"}else{"text_cache"}
 $result=[ordered]@{intervention=$intervention;utc=[DateTime]::UtcNow.ToString('o');exeSha256=(Get-FileHash -LiteralPath $Exe).Hash;pairs=$Pairs;idleSeconds=$IdleSeconds;inputEvents=30;scenarios=[ordered]@{}}
 foreach($mode in 'off','on'){foreach($stage in 'initial_idle','after_input_idle'){$a=@($rows|Where-Object {$_.cache -eq $mode -and $_.stage -eq $stage});$result.scenarios["$mode/$stage"]=[ordered]@{samples=$a.Count;privateCommitMeanMiB=[math]::Round(($a|Measure-Object privateCommitMiB -Average).Average,4);privateCommitMinMiB=($a|Measure-Object privateCommitMiB -Minimum).Minimum;privateCommitMaxMiB=($a|Measure-Object privateCommitMiB -Maximum).Maximum;workingSetMeanMiB=[math]::Round(($a|Measure-Object workingSetMiB -Average).Average,4)}}}
 $result|ConvertTo-Json -Depth 6|Set-Content -LiteralPath (Join-Path $OutputDir 'summary.json') -Encoding UTF8
 $result|ConvertTo-Json -Depth 6
}finally{if($p){if(!$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}};$p.Dispose()}}
