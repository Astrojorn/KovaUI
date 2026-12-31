param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.28.0\toolkit.exe'))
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
 Wait-State 'split \d+, divider .*compressed 0, dragging 0, focus'
 $h=$p.MainWindowHandle;$r0=Ratio
 Button 2;$r1=Wait-Ratio $r0 $true
 Button 1;$r2=Wait-Ratio $r1 $false
 $p.Refresh();if($p.MainWindowTitle -notmatch 'divider (\d+):(\d+):(\d+)'){throw 'No divider'}
 $scale=[KuiToolkitQA]::GetDpiForWindow($h)/96.0
 $x=[int](([int]$Matches[1]+4)*$scale);$y=[int](([int]$Matches[2]+[int]$Matches[3]/2)*$scale)
 Send 0x0201 1 $x $y;Wait-State 'dragging 1'
 Send 0x0200 1 ($x+75) $y;Start-Sleep -Milliseconds 150;$r3=Ratio
 if($r3 -le $r2){throw 'Captured drag did not change'}
 Send 0x0202 0 ($x+75) $y;Wait-State 'dragging 0'
 if(![KuiToolkitQA]::SetWindowPos($h,[IntPtr]::Zero,0,0,350,410,0x16)){throw 'Resize failed'};Wait-State 'compressed 1'
 if(![KuiToolkitQA]::SetWindowPos($h,[IntPtr]::Zero,0,0,1160,740,0x16)){throw 'Restore size failed'};Wait-State 'compressed 0'
 $p.Refresh();$cpu=$p.TotalProcessorTime.TotalSeconds;$sw=[Diagnostics.Stopwatch]::StartNew();Start-Sleep -Seconds 3;$p.Refresh()
 [pscustomobject]@{initialRatio=$r0;wideRatio=$r1;narrowRatio=$r2;dragRatio=$r3;idleSeconds=$sw.Elapsed.TotalSeconds;cpuTotalPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$cpu)/$sw.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);accessibleButtons='pass';capturedDrag='pass';compressionResize='pass'}|ConvertTo-Json
 $p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Close failed'}
}finally{if(!$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}}
