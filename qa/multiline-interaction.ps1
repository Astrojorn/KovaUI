param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.10.0\multiline.exe'),[int]$IdleSeconds=5)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiMultiQA {
 [StructLayout(LayoutKind.Sequential)] public struct Point {public int X,Y;}
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool ScreenToClient(IntPtr h,ref Point pt);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int w,int he,uint flags);
}
'@
function Wait-For([scriptblock]$Pred,[string]$Message){
 $deadline=[DateTime]::UtcNow.AddSeconds(8)
 do {
  $p.Refresh()
  if($p.HasExited){throw "Unexpected exit $($p.ExitCode): $Message"}
  if(& $Pred){return}
  Start-Sleep -Milliseconds 60
 }while([DateTime]::UtcNow -lt $deadline)
 throw "$Message; title=$($p.MainWindowTitle)"
}
function Element($id){
 $root=[System.Windows.Automation.AutomationElement]::FromHandle($h)
 $cond=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::AutomationIdProperty,$id)
 return $root.FindFirst([System.Windows.Automation.TreeScope]::Descendants,$cond)
}
function Value($el){return $el.GetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern)}
function Send([uint32]$msg,[int]$v,[IntPtr]$l=[IntPtr]::Zero){
 if(![KuiMultiQA]::PostMessage($h,$msg,[IntPtr]$v,$l)){throw 'Post failed'}
}
function Pack([int]$x,[int]$y){return [IntPtr](([int64]($x -band 65535)) -bor ([int64]($y -band 65535) -shl 16))}
function Caret($n){
 Wait-For {$p.MainWindowTitle -match "caret $n, select"} "Expected caret $n"
}
function GetScroll {
 $p.Refresh()
 if($p.MainWindowTitle -match 'scroll (\d+)'){return [int]$Matches[1]}
 return -1
}
$p=$null
try {
 $sw=[Diagnostics.Stopwatch]::StartNew()
 $p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -PassThru
 Wait-For {$p.MainWindowHandle -ne [IntPtr]::Zero -and $p.MainWindowTitle -match 'focus 1'} 'Editor not ready'
 $launch=$sw.ElapsedMilliseconds
 $h=$p.MainWindowHandle
 $scale=[KuiMultiQA]::GetDpiForWindow($h)/96.0
 $doc=Element 'kui-1';$hidden=Element 'kui-6'
 if(!$doc -or !$hidden -or $doc.Current.Name -ne 'Document' -or $doc.Current.ControlType.ProgrammaticName -ne 'ControlType.Edit'){throw 'Wrong document tree'}
 $vp=Value $doc
 if(!$vp.Current.IsReadOnly -or $vp.Current.Value -ne ''){throw 'Initial accessible value'}
 $privatePattern=$null
 if($hidden.TryGetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern,[ref]$privatePattern)){throw 'Non-opt-in field exposed value'}
 Send 0x0102 65
 Caret 1
 Send 0x0100 13
 Caret 2
 Send 0x0102 101
 Send 0x0102 769
 Caret 5
 Send 0x0102 0xD83D
 Send 0x0102 0xDE00
 Caret 9
 $expected='A'+[char]10+'e'+[char]769+[char]0xD83D+[char]0xDE00
 Wait-For {$vp.Current.Value -ceq $expected} 'UIA value not matching Unicode/newline'
 Send 0x0100 36
 Caret 2
 Send 0x0100 38
 Caret 0
 Send 0x0100 40
 Caret 2
 Send 0x0100 35
 Caret 9
 Send 0x0100 37
 Caret 5
 Send 0x0100 8
 Caret 2
 $short='A'+[char]10+[char]0xD83D+[char]0xDE00
 Wait-For {$vp.Current.Value -ceq $short} 'Grapheme deletion not published'
 $undo=Element 'kui-2'
 $undo.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
 Wait-For {$vp.Current.Value -ceq $expected} 'UIA undo failed'
 $doc.SetFocus()
 Wait-For {$p.MainWindowTitle -match 'focus 1'} 'UIA focus failed'
 Send 0x0100 35
 Caret 9
 $rejected=$false
 try{$vp.SetValue('unexpected')}catch{$rejected=$true}
 if(!$rejected -or $vp.Current.Value -cne $expected){throw 'Automation write unexpectedly allowed'}
 for($i=1;$i -le 25;$i++){
  Send 0x0100 13
  Caret (9+$i)
 }
 Wait-For {(GetScroll) -gt 0} 'Caret was not vertically scrolled'
 $bottom=GetScroll
 $rect=$doc.Current.BoundingRectangle
 $sx=[int]($rect.Left+14*$scale);$sy=[int]($rect.Top+14*$scale)
 # Wheel at the document in screen coordinates; a large positive delta scrolls to top.
 Send 0x020A (1200 -shl 16) (Pack $sx $sy)
 Wait-For {(GetScroll) -lt $bottom} 'Wheel failed to scroll'
 for($i=0;$i -lt 3;$i++){Send 0x020A (1200 -shl 16) (Pack $sx $sy)}
 Wait-For {(GetScroll) -eq 0} 'Wheel failed to reach top'
 $pt=New-Object KuiMultiQA+Point;$pt.X=$sx;$pt.Y=$sy
 if(![KuiMultiQA]::ScreenToClient($h,[ref]$pt)){throw 'ScreenToClient failed'}
 Send 0x0202 0 (Pack $pt.X $pt.Y)
 Caret 0
 # Hit the second hard line at the same x, 20 DIP below the first.
 $pt2=New-Object KuiMultiQA+Point;$pt2.X=$sx;$pt2.Y=$sy+[int](20*$scale)
 if(![KuiMultiQA]::ScreenToClient($h,[ref]$pt2)){throw 'Second line ScreenToClient failed'}
 Send 0x0202 0 (Pack $pt2.X $pt2.Y)
 Caret 2
 if(![KuiMultiQA]::SetWindowPos($h,[IntPtr]::Zero,0,0,[int](680*$scale),[int](500*$scale),0x16)){throw 'Resize failed'}
 Start-Sleep -Milliseconds 250
 $sharing=Element 'kui-4';$sharing.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
 Wait-For {$p.MainWindowTitle -match 'focus 4'} 'Share toggle did not activate'
 $none=$null
 $docNew=Element 'kui-1'
 if($docNew.TryGetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern,[ref]$none)){throw 'Revoked value still advertised'}
 $staleRejected=$false
 try{$staleRejected=[string]::IsNullOrEmpty($vp.Current.Value)}catch{$staleRejected=$true}
 if(!$staleRejected){throw 'Revoked old provider still returns value'}
 $sharing.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
 Start-Sleep -Milliseconds 250
 $restored=Value (Element 'kui-1')
 if($restored.Current.Value -cne ($expected+([string][char]10*25))){throw 'Restored value incorrect'}
 Start-Sleep -Milliseconds 300
 $p.Refresh();$cpu=$p.TotalProcessorTime.TotalSeconds;$clock=[Diagnostics.Stopwatch]::StartNew()
 Start-Sleep -Seconds $IdleSeconds
 $p.Refresh()
 $result=[ordered]@{launchWindowMs=$launch;dpi=[KuiMultiQA]::GetDpiForWindow($h);idleSeconds=[math]::Round($clock.Elapsed.TotalSeconds,3);cpuTotalPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$cpu)/$clock.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);verticalScrollDip=$bottom;unicode='pass';lineNavigation='pass';graphemeDelete='pass';uiaUndoFocus='pass';valueReadOnly='pass';nonOptIn='pass';wheelClick='pass';resize='pass';valueRevocation='pass'}
 Send 0x0010 0
 if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Normal close failed'}
 $closed=$false
 try{$closed=[string]::IsNullOrEmpty($restored.Current.Value)}catch{$closed=$true}
 if(!$closed){throw 'Closed provider kept serving value'}
 $result.close='pass';$result.staleProvider='pass'
 [pscustomobject]$result|ConvertTo-Json
}finally{
 if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}
}
