param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.29.0\toolkit.exe'))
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
 Wait-State 'tab 10, menu 0/0/0,.*cursor 0'
 $h=$p.MainWindowHandle
 Button 1001;Wait-State 'tab 10, menu 1/11/0,.*cursor 100'
 for($i=100;$i -le 110;$i++){if(!(Element $i)){throw "Stacked item $i not published"}}
 Send 0x0200 0 10 10;Start-Sleep -Milliseconds 180;Wait-State 'menu 1/11/0'
 Button 110;Wait-State 'tab 110, menu 0/0/0,.*cursor 0'
 if(Element 110){throw 'Popup item remained after close'}
 Button 1001;Wait-State 'tab 110, menu 1/11/0,.*cursor 110'
 Send 0x0100 38 0 0;Wait-State 'cursor 109$'
 Send 0x0100 13 0 0;Wait-State 'tab 109, menu 0/0/0'
 Button 1002;Wait-State 'tab 109, menu 2/2/0,.*cursor 200'
 Button 201;Wait-State 'tab 201, menu 0/0/0'
 Button 1001;Wait-State 'tab 201, menu 1/11/0'
 Send 0x0100 27 0 0;Wait-State 'tab 201, menu 0/0/0'
 Button 1001;Wait-State 'tab 201, menu 1/11/0'
 $ratio=Ratio
 # Outside click is on the own workbench bottom-left, never a different app.
 $p.Refresh();if($p.MainWindowTitle -notmatch 'divider (\d+):(\d+):(\d+)'){throw 'No divider'}
 $dpi=[KuiToolkitQA]::GetDpiForWindow($h)/96.0
 $y=[int](([int]$Matches[2]+[int]$Matches[3]+25)*$dpi)
 Send 0x0201 1 30 $y;Send 0x0202 0 30 $y
 Wait-State 'tab 201, menu 0/0/0'
 if((Ratio) -ne $ratio){throw 'Outside click activated underlying size control'}
 [pscustomobject]@{singleClick='pass';elevenVisible='pass';pointerMovePersistent='pass';stableSelection='pass';keyboardPreviousEnter='pass';otherStackDistinct='pass';escape='pass';outsideDismissOnly='pass'}|ConvertTo-Json
 $p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Close failed'}
}finally{if(!$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}}
