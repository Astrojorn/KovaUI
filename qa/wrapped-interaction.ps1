param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.11.0\multiline.exe'),[int]$IdleSeconds=5)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiWrapQA {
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
  Start-Sleep -Milliseconds 40
 }while([DateTime]::UtcNow -lt $deadline)
 throw "$Message; title=$($p.MainWindowTitle)"
}
function Element($id){
 $root=[System.Windows.Automation.AutomationElement]::FromHandle($h)
 $cond=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::AutomationIdProperty,$id)
 return $root.FindFirst([System.Windows.Automation.TreeScope]::Descendants,$cond)
}
function Text($el){return $el.GetCurrentPattern([System.Windows.Automation.TextPattern]::Pattern)}
function Send([uint32]$msg,[int]$v,[IntPtr]$l=[IntPtr]::Zero){
 if(![KuiWrapQA]::PostMessage($h,$msg,[IntPtr]$v,$l)){throw 'Post failed'}
}
function Pack([int]$x,[int]$y){return [IntPtr](([int64]($x -band 65535)) -bor ([int64]($y -band 65535) -shl 16))}
function At([int]$x,[int]$y){
 $r=(Element 'kui-1').Current.BoundingRectangle
 $pt=New-Object KuiWrapQA+Point;$pt.X=[int]($r.Left+$x*$scale);$pt.Y=[int]($r.Top+$y*$scale)
 if(![KuiWrapQA]::ScreenToClient($h,[ref]$pt)){throw 'ScreenToClient failed'}
 return (Pack $pt.X $pt.Y)
}
function Caret($n){Wait-For {$p.MainWindowTitle -match "caret $n, select"} "Expected caret $n"}
function ReadCaret {$p.Refresh();if($p.MainWindowTitle -match 'caret (\d+),'){return [int]$Matches[1]};return -1}
function Select-Is($a,$b){Wait-For {$p.MainWindowTitle -match ('select {0}:{1},' -f $a,$b)} ('Expected selection {0}:{1}' -f $a,$b)}
function Invoke-Button($id){(Element $id).GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()}
function No-Text($el){$none=$null;return !$el.TryGetCurrentPattern([System.Windows.Automation.TextPattern]::Pattern,[ref]$none)}
function Invalid-Range($range){try{return [string]::IsNullOrEmpty($range.GetText(-1))}catch{return $true}}
$p=$null
try {
 $sw=[Diagnostics.Stopwatch]::StartNew()
 $p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -ArgumentList '--read-only' -PassThru
 Wait-For {$p.MainWindowHandle -ne [IntPtr]::Zero -and $p.MainWindowTitle -match 'focus 1'} 'Editor not ready'
 $launch=$sw.ElapsedMilliseconds;$h=$p.MainWindowHandle;$scale=[KuiWrapQA]::GetDpiForWindow($h)/96.0
 $doc=Element 'kui-1';$tp=Text $doc
 if(!(No-Text (Element 'kui-6'))){throw 'Private field exposed TextPattern'}
 if($tp.DocumentRange.GetText(-1) -cne ''){throw 'Expected empty document'}
 Send 0x0102 65;Caret 1
 Send 0x0100 13;Caret 2
 Send 0x0102 101;Send 0x0102 769;Caret 5
 Send 0x0102 0xD83D;Send 0x0102 0xDE00;Caret 9
 $cluster='e'+[char]769;$emoji=[string][char]0xD83D+[char]0xDE00;$expected='A'+[char]10+$cluster+$emoji
 $whole=$tp.DocumentRange
 if($whole.GetText(-1) -cne $expected){throw 'DocumentRange did not return committed Unicode'}
 if($whole.GetText(3) -cne ('A'+[char]10)){throw 'Text limit split a grapheme'}
 $found=$whole.FindText($emoji,$false,$false)
 if(!$found -or $found.GetText(-1) -cne $emoji){throw 'FindText emoji failed'}
 $copy=$found.Clone()
 if(!$copy.Compare($found)){throw 'Range clone mismatch'}
 $start=[System.Windows.Automation.Text.TextPatternRangeEndpoint]::Start
 $end=[System.Windows.Automation.Text.TextPatternRangeEndpoint]::End
 $char=[System.Windows.Automation.Text.TextUnit]::Character
 if($copy.MoveEndpointByUnit($start,$char,-1) -ne -1 -or $copy.GetText(-1) -cne ($cluster+$emoji)){throw 'Grapheme endpoint movement failed'}
 if($copy.CompareEndpoints($end,$found,$end) -ne 0){throw 'Endpoint comparison failed'}
 $copy.ExpandToEnclosingUnit($char)
 if($copy.GetText(-1) -cne $cluster){throw 'Expand grapheme failed'}
 $copy.MoveEndpointByRange($end,$found,$end)
 if($copy.GetText(-1) -cne ($cluster+$emoji)){throw 'MoveEndpointByRange failed'}
 if($copy.GetEnclosingElement().Current.AutomationId -ne 'kui-1'){throw 'Wrong enclosing element'}
 if($copy.GetChildren().Length -ne 0){throw 'Unexpected embedded children'}
 $moved=$whole.FindText($cluster,$false,$false)
 if($moved.Move($char,1) -ne 1 -or $moved.GetText(-1) -cne $emoji){throw 'Move by grapheme failed'}
 $selectionRejected=$false
 try{$moved.Select()}catch{$selectionRejected=$true}
 if(!$selectionRejected){throw 'Automation selection unexpectedly allowed'}
 Send 0x0201 1 (At 14 14);Caret 0
 Send 0x0200 1 (At 100 34);Select-Is 0 9
 Send 0x0202 0 (At 100 34);Select-Is 0 9
 $ranges=$tp.GetSelection()
 if($ranges.Length -ne 1 -or $ranges[0].GetText(-1) -cne $expected){throw 'TextPattern selection not matching pointer drag'}
 if(!$whole.Compare($tp.DocumentRange)){throw 'Caret-only redraw unexpectedly invalidated range'}
 Send 0x0102 88;Caret 1
 if(!(Invalid-Range $whole)){throw 'Prior range survived text revision'}
 $revision=$tp.DocumentRange
 if($revision.GetText(-1) -cne 'X'){throw 'Fresh range after edit failed'}
 Invoke-Button 'kui-2'
 Wait-For {$p.MainWindowTitle -match 'bytes 9,'} 'Undo failed'
 if(!(Invalid-Range $revision)){throw 'Range survived undo revision'}
 $revoked=$tp.DocumentRange
 Invoke-Button 'kui-4';Wait-For {$p.MainWindowTitle -match 'focus 4'} 'Share toggle failed'
 if(!(No-Text (Element 'kui-1')) -or !(Invalid-Range $revoked)){throw 'TextPattern sharing revocation failed'}
 Invoke-Button 'kui-4'
 Wait-For {!(No-Text (Element 'kui-1'))} 'Share restore failed'
 $tp=Text (Element 'kui-1')
 if($tp.DocumentRange.GetText(-1) -cne $expected -or !(Invalid-Range $revoked)){throw 'Revoked range revived'}
 Invoke-Button 'kui-5';Wait-For {$p.MainWindowTitle -match 'bytes 0,'} 'Clear failed'
 (Element 'kui-1').SetFocus();Wait-For {$p.MainWindowTitle -match 'focus 1'} 'Focus failed'
 for($i=1;$i -le 130;$i++){Send 0x0102 87;if(($i%20)-eq 0){Caret $i}}
 Caret 130
 Send 0x0202 0 (At 14 14);Caret 0
 Send 0x0202 0 (At 14 34)
 Wait-For {(ReadCaret) -gt 0 -and (ReadCaret) -lt 130} 'Soft-row click did not hit an interior offset'
 $second=ReadCaret
 Send 0x0100 38;Caret 0
 Send 0x0100 40;Caret $second
 $old=$second
 if(![KuiWrapQA]::SetWindowPos($h,[IntPtr]::Zero,0,0,[int](400*$scale),[int](500*$scale),0x16)){throw 'Resize failed'}
 Start-Sleep -Milliseconds 200
 Send 0x0202 0 (At 14 14);Caret 0
 Send 0x0202 0 (At 14 34)
 Wait-For {(ReadCaret) -gt 0 -and (ReadCaret) -lt $old} 'Narrow window did not reflow'
 $narrow=ReadCaret
 if($tp.DocumentRange.GetText(-1) -cne ('W'*130)){throw 'Reflow changed logical text'}
 Send 0x0201 1 (At 14 14);Caret 0
 Send 0x0200 1 (At 14 34);Select-Is 0 $narrow
 Send 0x001F 0
 Start-Sleep -Milliseconds 150
 Send 0x0200 1 (At 14 54)
 Start-Sleep -Milliseconds 150
 Select-Is 0 $narrow
 Send 0x0202 0 (At 14 -30)
 Send 0x0201 1 (At 14 14);Caret 0
 Send 0x0200 1 (At 300 700)
 Wait-For {(ReadCaret) -gt $narrow} 'Outside drag did not extend selection'
 Send 0x0202 0 (At 300 700)
 Wait-For {$p.MainWindowTitle -match 'focus 1' -and (ReadCaret) -gt $narrow} 'Outside release lost drag or activated another control'
 Invoke-Button 'kui-7';Wait-For {$p.MainWindowTitle -match 'focus 7'} 'Wrap toggle failed'
 (Element 'kui-1').SetFocus();Wait-For {$p.MainWindowTitle -match 'focus 1'} 'Focus wrap-off field failed'
 Send 0x0100 36;Caret 0
 Send 0x0202 0 (At 14 14);Caret 0
 Send 0x0202 0 (At 14 34)
 Start-Sleep -Milliseconds 200
 $off=ReadCaret
 if($off -gt 0 -and $off -lt 130){throw 'Wrap-off still hit an interior soft row'}
 Invoke-Button 'kui-7';Wait-For {$p.MainWindowTitle -match 'focus 7'} 'Wrap restore failed'
 $fresh=$tp.DocumentRange
 Start-Sleep -Milliseconds 300
 $p.Refresh();$cpu=$p.TotalProcessorTime.TotalSeconds;$clock=[Diagnostics.Stopwatch]::StartNew()
 Start-Sleep -Seconds $IdleSeconds;$p.Refresh()
 $result=[ordered]@{launchWindowMs=$launch;dpi=[KuiWrapQA]::GetDpiForWindow($h);idleSeconds=[math]::Round($clock.Elapsed.TotalSeconds,3);cpuTotalPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$cpu)/$clock.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);softRowOffsetWide=$old;softRowOffsetNarrow=$narrow;wrapOffOffset=$off;documentRange='pass';graphemeRange='pass';findCloneEndpoints='pass';dragSelection='pass';captureCancel='pass';outsideRelease='pass';automationSelectionRejected='pass';softRowNavigation='pass';resizeReflow='pass';wrapToggle='pass';revisionInvalidation='pass';revocation='pass';unshared='pass'}
 Send 0x0010 0
 if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Normal close failed'}
 if(!(Invalid-Range $fresh)){throw 'Closed range still exposed text'}
 $result.close='pass';[pscustomobject]$result|ConvertTo-Json
}finally{
 if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}
}
