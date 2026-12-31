param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.31.0\toolkit.exe'))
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
 Wait-State 'density 301, slider 50,'
 $h=$p.MainWindowHandle
 Button 1003;Wait-State 'menu 3/3/0,.*cursor 301'
 Button 300;Wait-State 'menu 0/0/0,.*density 300'
 Button 7;Wait-State 'density 300, slider 55,'
 $p.Refresh();if($p.MainWindowTitle -notmatch 'slidertrack (\d+):(\d+):(\d+),'){throw 'No slider geometry'}
 $dpi=[KuiToolkitQA]::GetDpiForWindow($h)/96.0
 $start=[int](([int]$Matches[1]+[int]$Matches[3]*0.55)*$dpi);$x=[int](([int]$Matches[1]+[int]$Matches[3]*0.8)*$dpi);$y=[int](([int]$Matches[2]+7)*$dpi)
 Send 0x0201 1 $start $y;Send 0x0200 1 $x $y;Send 0x0202 0 $x $y
 Wait-State 'slider 80,'
 Button 8;Wait-State 'dialog true/0,'
 if(Element 1003){throw 'Underlying combo exposed during modal'}
 if(!(Element 9001) -or !(Element 9002)){throw 'Modal controls missing'}
 Button 9001;Wait-State 'density 300, slider 80,.*dialog false/2'
 Button 8;Wait-State 'dialog true/0,'
 Send 0x0100 27 0 0;Wait-State 'dialog false/2,'
 Button 8;Wait-State 'dialog true/0,'
 Button 9002;Wait-State 'row -1, offset 0,.*density 301, slider 50,.*dialog false/1'
 if(!(Element 1003)){throw 'Underlying controls not restored'}
 [pscustomobject]@{dropdown='pass';sliderStep='pass';sliderCapture='pass';modalIsolated='pass';cancelNoChange='pass';escapeCancel='pass';explicitReset='pass';focusRestored='pass'}|ConvertTo-Json
 $p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Close failed'}
}finally{if(!$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}}
