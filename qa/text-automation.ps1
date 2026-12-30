param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.12.0\multiline.exe'),[int]$IdleSeconds=5)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes,WindowsBase
$references=@([System.Windows.Automation.AutomationElement].Assembly.Location,[System.Windows.Automation.AutomationEvent].Assembly.Location,[System.Windows.Point].Assembly.Location)|Select-Object -Unique
Add-Type -ReferencedAssemblies $references -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Automation;
public static class KuiTextQA {
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int w,int he,uint flags);
 private static int text,selection;
 private static AutomationElement target;
 private static AutomationEventHandler textHandler=(s,e)=>{Interlocked.Increment(ref text);};
 private static AutomationEventHandler selectionHandler=(s,e)=>{Interlocked.Increment(ref selection);};
 public static int TextCount {get {return Interlocked.CompareExchange(ref text,0,0);}}
 public static int SelectionCount {get {return Interlocked.CompareExchange(ref selection,0,0);}}
 public static void Subscribe(AutomationElement element){
  target=element;
  Automation.AddAutomationEventHandler(TextPattern.TextChangedEvent,element,TreeScope.Element,textHandler);
  Automation.AddAutomationEventHandler(TextPattern.TextSelectionChangedEvent,element,TreeScope.Element,selectionHandler);
 }
 public static void Unsubscribe(){
  if(target!=null){Automation.RemoveAutomationEventHandler(TextPattern.TextChangedEvent,target,textHandler);Automation.RemoveAutomationEventHandler(TextPattern.TextSelectionChangedEvent,target,selectionHandler);target=null;}
 }
}
'@
function Wait-For([scriptblock]$Pred,[string]$Message){
 $deadline=[DateTime]::UtcNow.AddSeconds(10)
 do {
  $p.Refresh()
  if($p.HasExited){throw "Unexpected exit $($p.ExitCode): $Message"}
  if(& $Pred){return}
  Start-Sleep -Milliseconds 50
 }while([DateTime]::UtcNow -lt $deadline)
 throw "$Message; title=$($p.MainWindowTitle)"
}
function Element($id){
 $root=[System.Windows.Automation.AutomationElement]::FromHandle($h)
 $cond=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::AutomationIdProperty,$id)
 return $root.FindFirst([System.Windows.Automation.TreeScope]::Descendants,$cond)
}
function Text($el){return $el.GetCurrentPattern([System.Windows.Automation.TextPattern]::Pattern)}
function Send([uint32]$msg,[int]$v){
 if(![KuiTextQA]::PostMessage($h,$msg,[IntPtr]$v,[IntPtr]::Zero)){throw 'Post failed'}
}
function Caret($n){Wait-For {$p.MainWindowTitle -match "caret $n, select"} "Expected caret $n"}
function Select-Is($a,$b){Wait-For {$p.MainWindowTitle -match ('select {0}:{1},' -f $a,$b)} ('Expected selection {0}:{1}' -f $a,$b)}
function Scroll { $p.Refresh();if($p.MainWindowTitle -match 'scroll (\d+)'){return [int]$Matches[1]};return -1 }
function No-Text($el){$none=$null;return !$el.TryGetCurrentPattern([System.Windows.Automation.TextPattern]::Pattern,[ref]$none)}
function Visible($tp){return ((@($tp.GetVisibleRanges())|ForEach-Object{$_.GetText(-1)}) -join '')}
function CheckRects($range,$element){
 $rects=@($range.GetBoundingRectangles());if(!$rects.Count){throw 'Expected visible range bounds'}
 $box=$element.Current.BoundingRectangle
 foreach($r in $rects){
  if($r.Width -le 0 -or $r.Height -le 0 -or $r.Left -lt $box.Left-1 -or $r.Top -lt $box.Top-1 -or $r.Right -gt $box.Right+1 -or $r.Bottom -gt $box.Bottom+1){throw 'Range not clipped to document bounds'}
 }
 return $rects[0]
}
$p=$null
try {
 $sw=[Diagnostics.Stopwatch]::StartNew()
 $p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -PassThru
 Wait-For {$p.MainWindowHandle -ne [IntPtr]::Zero -and $p.MainWindowTitle -match 'focus 1'} 'Editor not ready'
 $launch=$sw.ElapsedMilliseconds;$h=$p.MainWindowHandle;$scale=[KuiTextQA]::GetDpiForWindow($h)/96.0
 $doc=Element 'kui-1';$tp=Text $doc
 if($tp.SupportedTextSelection -ne [System.Windows.Automation.SupportedTextSelection]::Single){throw 'Automation selection not advertised'}
 if(!(No-Text (Element 'kui-6'))){throw 'Private field exposed document'}
 [KuiTextQA]::Subscribe($doc)
 Send 0x0102 65;Caret 1
 Send 0x0100 13;Caret 2
 Send 0x0102 101;Send 0x0102 769;Caret 5
 Send 0x0102 0xD83D;Send 0x0102 0xDE00;Caret 9
 Wait-For {[KuiTextQA]::TextCount -gt 0 -and [KuiTextQA]::SelectionCount -gt 0} 'Text/selection notifications not delivered'
 $cluster='e'+[char]769;$emoji=[string][char]0xD83D+[char]0xDE00;$expected='A'+[char]10+$cluster+$emoji
 $whole=$tp.DocumentRange
 if($whole.GetText(-1) -cne $expected){throw 'Wrong document text'}
 $first=$whole.FindText('A',$false,$false);$clusterRange=$whole.FindText($cluster,$false,$false);$emojiRange=$whole.FindText($emoji,$false,$false)
 $start=[System.Windows.Automation.Text.TextPatternRangeEndpoint]::Start
 $r1=CheckRects $first $doc;$r2=CheckRects $clusterRange $doc;$r3=CheckRects $emojiRange $doc
 if($r2.Top -le $r1.Top -or $r3.Left -le $r2.Left){throw 'Text geometry line/column ordering mismatch'}
 $point=New-Object System.Windows.Point(($r3.Left+0.5),($r3.Top+$r3.Height/2))
 $pointRange=$tp.RangeFromPoint($point)
 if($pointRange.CompareEndpoints($start,$emojiRange,$start) -ne 0){throw 'RangeFromPoint did not hit emoji start'}
 if((Visible $tp) -cne $expected){throw 'Visible ranges do not cover short document'}
 $eventBefore=[KuiTextQA]::SelectionCount;$textBefore=[KuiTextQA]::TextCount
 $clusterRange.Select()
 Select-Is 2 5
 Wait-For {[KuiTextQA]::SelectionCount -gt $eventBefore} 'Automation selection notification not delivered'
 $selected=@($tp.GetSelection())
 if($selected.Count -ne 1 -or $selected[0].GetText(-1) -cne $cluster){throw 'Automated grapheme selection differs from Kova model'}
 if([KuiTextQA]::TextCount -ne $textBefore){throw 'Selection incorrectly emitted text-change event'}
 $old=$tp.DocumentRange
 Send 0x0100 35;Caret 9
 for($i=1;$i -le 30;$i++){Send 0x0100 13;Caret (9+$i)}
 Send 0x0102 90;Caret 40
 Wait-For {(Scroll) -gt 0} 'Expected scroll to caret'
 $new=$tp.DocumentRange;$head=$new.FindText('A',$false,$false);$tail=$new.FindText('Z',$false,$false)
 $staleRejected=$false;try{$old.Select()}catch{$staleRejected=$true}
 if(!$staleRejected){throw 'Stale range action accepted'}
 if(@($head.GetBoundingRectangles()).Count -ne 0){throw 'Offscreen head has fabricated rectangle'}
 $visible=Visible $tp
 if($visible.Contains('A') -or !$visible.Contains('Z')){throw 'Bottom visible ranges incorrect'}
 $head.ScrollIntoView($true)
 Wait-For {(Scroll) -eq 0} 'ScrollIntoView top not applied'
 Caret 40
 $visible=Visible $tp
 if(!$visible.Contains('A') -or $visible.Contains('Z')){throw 'Top visible ranges incorrect'}
 $r=CheckRects $head $doc
 if(@($tail.GetBoundingRectangles()).Count -ne 0){throw 'Offscreen tail has rectangle'}
 $tail.ScrollIntoView($false)
 Wait-For {(Scroll) -gt 0} 'ScrollIntoView bottom not applied'
 Caret 40
 $tailRect=CheckRects $tail $doc
 # Move and resize: physical UIA geometry must follow the current client.
 if(![KuiTextQA]::SetWindowPos($h,[IntPtr]::Zero,80,80,[int](520*$scale),[int](500*$scale),0x14)){throw 'Move/resize failed'}
 Start-Sleep -Milliseconds 300
 $tail.ScrollIntoView($false);Wait-For {(Scroll) -gt 0} 'Post-resize scroll failed'
 $doc=Element 'kui-1';$after=CheckRects $tail $doc
 $tailPoint=New-Object System.Windows.Point(($after.Left+0.5),($after.Top+$after.Height/2))
 if($tp.RangeFromPoint($tailPoint).CompareEndpoints($start,$tail,$start) -ne 0){throw 'Point hit failed after move/resize'}
 [KuiTextQA]::Unsubscribe()
 $textEvents=[KuiTextQA]::TextCount;$selectionEvents=[KuiTextQA]::SelectionCount
 # One long logical line: physical range bounds must follow soft wrap reflow.
 (Element 'kui-5').GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
 Wait-For {$p.MainWindowTitle -match 'bytes 0,'} 'Clear failed'
 (Element 'kui-1').SetFocus();Wait-For {$p.MainWindowTitle -match 'focus 1'} 'Focus failed'
 if(![KuiTextQA]::SetWindowPos($h,[IntPtr]::Zero,80,80,[int](900*$scale),[int](500*$scale),0x14)){throw 'Wide resize failed'}
 Start-Sleep -Milliseconds 200
 Send 0x0102 65;Caret 1
 for($i=1;$i -le 75;$i++){Send 0x0102 87;if(($i%20)-eq 0){Caret (1+$i)}}
 Caret 76
 Send 0x0102 66;Caret 77
 for($i=1;$i -le 54;$i++){Send 0x0102 87;if(($i%20)-eq 0){Caret (77+$i)}}
 Caret 131;Send 0x0102 90;Caret 132
 $long=$tp.DocumentRange;$head=$long.FindText('A',$false,$false);$mid=$long.FindText('B',$false,$false);$tail=$long.FindText('Z',$false,$false)
 $head.ScrollIntoView($true);Start-Sleep -Milliseconds 150
 $wideBox=CheckRects $mid (Element 'kui-1')
 $wideRelative=$wideBox.Top-(Element 'kui-1').Current.BoundingRectangle.Top
 if(![KuiTextQA]::SetWindowPos($h,[IntPtr]::Zero,80,80,[int](360*$scale),[int](500*$scale),0x14)){throw 'Narrow resize failed'}
 Start-Sleep -Milliseconds 250
 $narrowBox=CheckRects $mid (Element 'kui-1')
 $narrowRelative=$narrowBox.Top-(Element 'kui-1').Current.BoundingRectangle.Top
 if($narrowRelative -le $wideRelative+1){throw 'Soft-wrap range geometry did not reflow'}
 $midPoint=New-Object System.Windows.Point(($narrowBox.Left+0.5),($narrowBox.Top+$narrowBox.Height/2))
 if($tp.RangeFromPoint($midPoint).CompareEndpoints($start,$mid,$start) -ne 0){throw 'Soft-wrap point hit failed'}
 $query=[Diagnostics.Stopwatch]::StartNew();$wrappedVisible=Visible $tp;$geometryQueryMs=[math]::Round($query.Elapsed.TotalMilliseconds,2)
 if(!$wrappedVisible.Contains('B')){throw 'Visible soft-wrap result lost marker'}
 # Turn wrapping off: horizontal clipping must exclude text outside viewport.
 (Element 'kui-7').GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
 Wait-For {$p.MainWindowTitle -match 'focus 7'} 'Wrap-off failed'
 $head.ScrollIntoView($true)
 Wait-For {try{(@($head.GetBoundingRectangles()).Count -gt 0) -and (@($tail.GetBoundingRectangles()).Count -eq 0)}catch{$false}} 'Horizontal head view failed'
 $visible=Visible $tp
 if(!$visible.Contains('A') -or $visible.Contains('Z')){throw 'Horizontal visible range includes hidden tail'}
 $tail.ScrollIntoView($false)
 Wait-For {try{(@($tail.GetBoundingRectangles()).Count -gt 0) -and (@($head.GetBoundingRectangles()).Count -eq 0)}catch{$false}} 'Horizontal tail view failed'
 $visible=Visible $tp
 if(!$visible.Contains('Z') -or $visible.Contains('A')){throw 'Horizontal visible range includes hidden head'}
 Caret 132
 (Element 'kui-7').GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
 Start-Sleep -Milliseconds 200
 $revoked=$tp.DocumentRange
 (Element 'kui-4').GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
 Wait-For {No-Text (Element 'kui-1')} 'Share revocation failed'
 $revokedRejected=$false;try{$revoked.Select()}catch{$revokedRejected=$true}
 if(!$revokedRejected){throw 'Revoked range action accepted'}
 (Element 'kui-4').GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
 Wait-For {!(No-Text (Element 'kui-1'))} 'Share restore failed'
 $fresh=(Text (Element 'kui-1')).DocumentRange
 $p.Refresh();$cpu=$p.TotalProcessorTime.TotalSeconds;$clock=[Diagnostics.Stopwatch]::StartNew()
 Start-Sleep -Seconds $IdleSeconds;$p.Refresh()
 $result=[ordered]@{launchWindowMs=$launch;dpi=[KuiTextQA]::GetDpiForWindow($h);idleSeconds=[math]::Round($clock.Elapsed.TotalSeconds,3);cpuTotalPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$cpu)/$clock.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);textEvents=$textEvents;selectionEvents=$selectionEvents;wideMarkerYPixel=[math]::Round($wideRelative,2);narrowMarkerYPixel=[math]::Round($narrowRelative,2);visibleRangeQueryMs=$geometryQueryMs;wrappedReflow='pass';horizontalClip='pass';rangeRects='pass';rangeFromPoint='pass';visibleRanges='pass';automationSelection='pass';selectionNotification='pass';textNotification='pass';scrollTopBottom='pass';caretPreserved='pass';moveResize='pass';staleAction='pass';revoked='pass';unshared='pass'}
 Send 0x0010 0
 if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Normal close failed'}
 $closed=$false;try{$fresh.Select()}catch{$closed=$true}
 if(!$closed){throw 'Closed range action accepted'}
 $result.close='pass';[pscustomobject]$result|ConvertTo-Json
}finally{
 try{[KuiTextQA]::Unsubscribe()}catch{}
 if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}
}
