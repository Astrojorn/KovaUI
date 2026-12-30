param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.13.0\multiline.exe'),[int]$IdleSeconds=5)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes,WindowsBase
$references=@([System.Windows.Automation.AutomationElement].Assembly.Location,[System.Windows.Automation.AutomationEvent].Assembly.Location,[System.Windows.Point].Assembly.Location)|Select-Object -Unique
Add-Type -ReferencedAssemblies $references -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Automation;
public static class KuiRichQA {
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 private static int events;
 private static AutomationElement target;
 private static AutomationEventHandler handler=(s,e)=>{Interlocked.Increment(ref events);};
 public static int Events {get{return Interlocked.CompareExchange(ref events,0,0);}}
 public static void Subscribe(AutomationElement element){target=element;Automation.AddAutomationEventHandler(TextPattern.TextChangedEvent,element,TreeScope.Element,handler);}
 public static void Unsubscribe(){if(target!=null){Automation.RemoveAutomationEventHandler(TextPattern.TextChangedEvent,target,handler);target=null;}}
}
'@
function Wait-For([scriptblock]$Pred,[string]$Message){
 $deadline=[DateTime]::UtcNow.AddSeconds(10)
 do{
  $p.Refresh();if($p.HasExited){throw "Unexpected exit $($p.ExitCode): $Message"}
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
function Send([uint32]$msg,[int]$v){if(![KuiRichQA]::PostMessage($h,$msg,[IntPtr]$v,[IntPtr]::Zero)){throw 'Post failed'}}
function Caret($n){Wait-For {$p.MainWindowTitle -match "caret $n, select"} "Expected caret $n"}
function Toggle($id){(Element $id).GetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern).Toggle()}
function Invoke-Button($id){(Element $id).GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()}
function Format-Is($n){Wait-For {$p.MainWindowTitle -match "format $n$"} "Expected format $n"}
function Get-Rect($range){$rects=@($range.GetBoundingRectangles());if(!$rects.Count){throw 'Missing styled geometry'};return $rects[0]}
$p=$null
try{
 $sw=[Diagnostics.Stopwatch]::StartNew()
 $p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -PassThru
 Wait-For {$p.MainWindowHandle -ne [IntPtr]::Zero -and $p.MainWindowTitle -match 'focus 1,'} 'Editor not ready'
 $launch=$sw.ElapsedMilliseconds;$h=$p.MainWindowHandle
 $doc=Element 'kui-1';$tp=$doc.GetCurrentPattern([System.Windows.Automation.TextPattern]::Pattern)
 $attr=[System.Windows.Automation.TextPattern]
 $weight=$attr::FontWeightAttribute;$italic=$attr::IsItalicAttribute;$underline=$attr::UnderlineStyleAttribute
 $start=[System.Windows.Automation.Text.TextPatternRangeEndpoint]::Start;$end=[System.Windows.Automation.Text.TextPatternRangeEndpoint]::End
 $word=[System.Windows.Automation.Text.TextUnit]::Word;$format=[System.Windows.Automation.Text.TextUnit]::Format
 $private=$null
 if((Element 'kui-6').TryGetCurrentPattern($attr::Pattern,[ref]$private)){throw 'Private field exposed'}
 foreach($c in ('alpha beta '.ToCharArray())){Send 0x0102 ([int]$c)}
 Caret 11;Send 0x0102 101;Send 0x0102 769;Caret 14
 Send 0x0109 0x1F600;Caret 18
 Send 0x0109 0xD800;Start-Sleep -Milliseconds 120;Caret 18
 $cluster='e'+[char]769;$emoji=[string][char]0xD83D+[char]0xDE00;$expected='alpha beta '+$cluster+$emoji
 $whole=$tp.DocumentRange;if($whole.GetText(-1) -cne $expected){throw 'WM_UNICHAR Unicode mismatch'}
 $alpha=$whole.FindText('alpha',$false,$false);$beta=$whole.FindText('beta',$false,$false)
 $wordRange=$beta.Clone();$wordRange.ExpandToEnclosingUnit($word)
 if($wordRange.GetText(-1) -cne 'beta '){throw 'Word unit did not include trailing separator'}
 if($wordRange.Move($word,-1) -ne -1 -or $wordRange.GetText(-1) -cne 'alpha '){throw 'Word range backward navigation failed'}
 if($alpha.GetAttributeValue($weight) -ne 400){throw 'Initial weight not normal'}
 $plainRect=Get-Rect $alpha
 [KuiRichQA]::Subscribe($doc)
 $alpha.Select();Wait-For {$p.MainWindowTitle -match 'select 0:5,'} 'Select alpha failed'
 $events=[KuiRichQA]::Events
 Toggle 'kui-8';Format-Is 1
 Wait-For {[KuiRichQA]::Events -gt $events} 'Style-only text notification missing'
 if($alpha.GetAttributeValue($weight) -ne 700 -or $beta.GetAttributeValue($weight) -ne 400){throw 'Bold attribute mismatch'}
 if(![object]::ReferenceEquals($whole.GetAttributeValue($weight),$attr::MixedAttributeValue)){throw 'Mixed weight not returned'}
 $boldRect=Get-Rect $alpha
 if($boldRect.Width -le $plainRect.Width+0.1){throw 'Styled DirectWrite bounds not wider'}
 $point=New-Object System.Windows.Point(($boldRect.Left+0.5),($boldRect.Top+$boldRect.Height/2))
 if($tp.RangeFromPoint($point).CompareEndpoints($start,$alpha,$start) -ne 0){throw 'Styled point hit mismatch'}
 Toggle 'kui-9';Format-Is 3
 Toggle 'kui-10';Format-Is 7
 if($alpha.GetAttributeValue($italic) -ne $true -or [int]$alpha.GetAttributeValue($underline) -ne 1){throw 'Italic or underline attribute mismatch'}
 $run=$alpha.Clone();$run.ExpandToEnclosingUnit($format)
 if($run.GetText(-1) -cne 'alpha'){throw 'Format run mismatch'}
 Invoke-Button 'kui-2';Format-Is 3
 if([int]$alpha.GetAttributeValue($underline) -ne 0){throw 'Undo did not remove underline'}
 Invoke-Button 'kui-3';Format-Is 7
 if([int]$alpha.GetAttributeValue($underline) -ne 1){throw 'Redo did not restore underline'}
 if($whole.GetText(-1) -cne $expected){throw 'Style changed logical text or invalidated range'}
 $collapsed=$tp.DocumentRange;$collapsed.MoveEndpointByRange($start,$collapsed,$end);$collapsed.Select();Caret 18;Format-Is 0
 Toggle 'kui-9';Format-Is 2
 $doc.SetFocus();Wait-For {$p.MainWindowTitle -match 'focus 1,'} 'Focus failed'
 Send 0x0109 0x1F680;Caret 22
 $rocket=[string][char]0xD83D+[char]0xDE80;$fresh=$tp.DocumentRange;$rr=$fresh.FindText($rocket,$false,$false)
 if(!$rr -or $rr.GetAttributeValue($italic) -ne $true -or $fresh.GetText(-1) -cne ($expected+$rocket)){throw 'Typing style or supplementary input failed'}
 $eventCount=[KuiRichQA]::Events;[KuiRichQA]::Unsubscribe()
 $p.Refresh();$cpu=$p.TotalProcessorTime.TotalSeconds;$clock=[Diagnostics.Stopwatch]::StartNew()
 Start-Sleep -Seconds $IdleSeconds;$p.Refresh()
 $result=[ordered]@{launchWindowMs=$launch;dpi=[KuiRichQA]::GetDpiForWindow($h);idleSeconds=[math]::Round($clock.Elapsed.TotalSeconds,3);cpuTotalPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$cpu)/$clock.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);plainWidthPx=[math]::Round($plainRect.Width,2);boldWidthPx=[math]::Round($boldRect.Width,2);textEvents=$eventCount;wordUnits='pass';formatUnits='pass';boldItalicUnderline='pass';mixedAttribute='pass';styleUndoRedo='pass';styleGeometry='pass';styleRangeHit='pass';typingStyle='pass';unicodeScalar='pass';invalidScalar='pass';private='pass'}
 Send 0x0010 0
 if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Normal close failed'}
 $result.close='pass';[pscustomobject]$result|ConvertTo-Json
}finally{
 try{[KuiRichQA]::Unsubscribe()}catch{}
 if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}
}
