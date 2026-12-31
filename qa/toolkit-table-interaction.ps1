param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.30.0\toolkit.exe'))
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiToolkitQA{
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int cx,int cy,uint flags);
}
'@
function Wait-State([string]$re){
 $deadline=[DateTime]::UtcNow.AddSeconds(12)
 do{$p.Refresh();if($p.HasExited){throw "Unexpected exit $($p.ExitCode)"};if($p.MainWindowTitle -match $re){return};Start-Sleep -Milliseconds 35}while([DateTime]::UtcNow -lt $deadline)
 throw "Expected $re; title=$($p.MainWindowTitle)"
}
function Root{return [System.Windows.Automation.AutomationElement]::FromHandle($h)}
function Element($id){$c=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::AutomationIdProperty,('kui-'+$id));return (Root).FindFirst([System.Windows.Automation.TreeScope]::Descendants,$c)}
function Button($id){(Element $id).GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()}
function Ratio{$p.Refresh();if($p.MainWindowTitle -notmatch 'ratio (\d+)'){throw 'No ratio'};return [int]$Matches[1]}
function Wait-Ratio([int]$prev,[bool]$up){$deadline=[DateTime]::UtcNow.AddSeconds(10);do{$r=Ratio;if(($up -and $r -gt $prev) -or (!$up -and $r -lt $prev)){return $r};Start-Sleep -Milliseconds 35}while([DateTime]::UtcNow -lt $deadline);throw "Ratio did not change from $prev; title=$($p.MainWindowTitle)"}
function Send([uint32]$m,[int]$w,[int]$x,[int]$y){$l=($x -band 0xffff) -bor (($y -band 0xffff) -shl 16);if(![KuiToolkitQA]::PostMessage($h,$m,[IntPtr]$w,[IntPtr]$l)){throw 'Post failed'}}
$p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -PassThru
try{
 Wait-State 'table 0:\d+/10000, row -1, offset 0'
 $h=$p.MainWindowHandle
 $first=Element 10000
 if(!$first){throw 'First row missing'}
 $first.GetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern).Toggle()
 Wait-State 'row 0, offset 0'
 Send 0x0100 35 0 0;Wait-State 'table \d+:10000/10000, row 9999,'
 if(!(Element 19999)){throw 'Last row missing'}
 if(Element 10000){throw 'Offscreen row published'}
 $count=(Root).FindAll([System.Windows.Automation.TreeScope]::Descendants,[System.Windows.Automation.Condition]::TrueCondition).Count
 if($count -gt 80){throw "Excess UIA nodes $count"}
 Button 4;$deadline=[DateTime]::UtcNow.AddSeconds(10);$index=-1
 do{$p.Refresh();if($p.MainWindowTitle -match 'table (\d+):(\d+)/10000' -and [int]$Matches[2] -lt 10000){$index=[int]$Matches[1]+1;break};Start-Sleep -Milliseconds 35}while([DateTime]::UtcNow -lt $deadline)
 if($index -lt 0){throw "Page-up did not scroll: $($p.MainWindowTitle)"}
 (Element (10000+$index)).GetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern).Toggle()
 Wait-State ("row "+$index+",")
 Send 0x0100 36 0 0;Wait-State 'table 0:\d+/10000, row 0, offset 0'
 $p.Refresh();if($p.MainWindowTitle -notmatch 'track (\d+):(\d+):(\d+), scrolling'){throw 'No scroll track'}
 $dpi=[KuiToolkitQA]::GetDpiForWindow($h)/96.0
 $x=[int](([int]$Matches[1]+5)*$dpi);$y=[int](([int]$Matches[2]+5)*$dpi);$bottom=[int](([int]$Matches[2]+[int]$Matches[3]-1)*$dpi)
 Send 0x0201 1 $x $y;Wait-State 'scrolling 1'
 Send 0x0200 1 $x $bottom;Wait-State 'table \d+:10000/10000, row 0,'
 Send 0x0202 0 $x $bottom;Wait-State 'scrolling 0'
 $p.Refresh();$sw=[Diagnostics.Stopwatch]::StartNew();$cpu=$p.TotalProcessorTime.TotalSeconds;Start-Sleep -Seconds 3;$p.Refresh()
 [pscustomobject]@{rows=10000;maxNodes=$count;selection='pass';endHome='pass';offscreenRevoked='pass';page='pass';thumbCaptured='pass';scrollPreservedSelection='pass';idleSeconds=$sw.Elapsed.TotalSeconds;cpuTotalPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$cpu)/$sw.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3)}|ConvertTo-Json
 $p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Close failed'}
}finally{if(!$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}}
