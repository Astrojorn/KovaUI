param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.19.0\document.exe'),[int]$IdleSeconds=5)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes,WindowsBase
$references=@([System.Windows.Automation.AutomationElement].Assembly.Location,[System.Windows.Automation.AutomationEvent].Assembly.Location,[System.Windows.Point].Assembly.Location)|Select-Object -Unique
Add-Type -ReferencedAssemblies $references -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Automation;
public static class KuiGlobalFormatQA {
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 private static int texts, props, last=-1;
 private static AutomationElement text, toggle;
 private static AutomationEventHandler textHandler=(s,e)=>{Interlocked.Increment(ref texts);};
 private static AutomationPropertyChangedEventHandler propHandler=(s,e)=>{if(e.Property==TogglePattern.ToggleStateProperty){Interlocked.Exchange(ref last,Convert.ToInt32(e.NewValue));Interlocked.Increment(ref props);}};
 public static int Texts {get{return Interlocked.CompareExchange(ref texts,0,0);}}
 public static int Props {get{return Interlocked.CompareExchange(ref props,0,0);}}
 public static int Last {get{return Interlocked.CompareExchange(ref last,0,0);}}
 public static void Subscribe(AutomationElement t,AutomationElement b){text=t;toggle=b;Automation.AddAutomationEventHandler(TextPattern.TextChangedEvent,t,TreeScope.Element,textHandler);Automation.AddAutomationPropertyChangedEventHandler(b,TreeScope.Element,propHandler,TogglePattern.ToggleStateProperty);}
 public static void Unsubscribe(){if(text!=null){Automation.RemoveAutomationEventHandler(TextPattern.TextChangedEvent,text,textHandler);text=null;}if(toggle!=null){Automation.RemoveAutomationPropertyChangedEventHandler(toggle,propHandler);toggle=null;}}
}
'@
function Wait-For([scriptblock]$Pred,[string]$Message){
 $deadline=[DateTime]::UtcNow.AddSeconds(15)
 do{$p.Refresh();if($p.HasExited){throw "Unexpected exit $($p.ExitCode): $Message"};if(& $Pred){return};Start-Sleep -Milliseconds 35}while([DateTime]::UtcNow -lt $deadline)
 throw "$Message; title=$($p.MainWindowTitle)"
}
function State($re){Wait-For {$p.MainWindowTitle -match $re} "Expected $re"}
function Root{return [System.Windows.Automation.AutomationElement]::FromHandle($h)}
function Active{$c=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::NameProperty,'Active block');return (Root).FindFirst([System.Windows.Automation.TreeScope]::Descendants,$c)}
function Element($id){$c=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::AutomationIdProperty,('kui-'+$id));return (Root).FindFirst([System.Windows.Automation.TreeScope]::Descendants,$c)}
function Pattern{return (Active).GetCurrentPattern([System.Windows.Automation.TextPattern]::Pattern)}
function Text{return (Pattern).DocumentRange.GetText(-1)}
function Button($id){(Element $id).GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()}
function Toggle($id){(Element $id).GetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern).Toggle()}
function Toggle-State($id){return [int](Element $id).GetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern).Current.ToggleState}
function States([int]$bold,[int]$italic,[int]$underline){Wait-For { (Toggle-State 8) -eq $bold -and (Toggle-State 9) -eq $italic -and (Toggle-State 10) -eq $underline } "Toggle states expected $bold/$italic/$underline"}
function Send([uint32]$msg,[int64]$v){if(![KuiGlobalFormatQA]::PostMessage($h,$msg,[IntPtr]$v,[IntPtr]::Zero)){throw 'Post failed'}}
function Close-App{Send 0x0010 0;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Close failed'}}
function Launch($name){
 $sw=[Diagnostics.Stopwatch]::StartNew()
 $script:p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -ArgumentList ('--file "'+$name+'"') -PassThru
 Wait-For {$p.MainWindowHandle -ne [IntPtr]::Zero -and $p.MainWindowTitle -match 'loaded$'} 'Window missing'
 $script:h=$p.MainWindowHandle
 return $sw.ElapsedMilliseconds
}
function Select-Caret([string]$word,[bool]$end){
 $r=(Pattern).DocumentRange.FindText($word,$false,$false)
 if(!$r){throw "Missing range $word"}
 if($end){$r.MoveEndpointByRange([System.Windows.Automation.Text.TextPatternRangeEndpoint]::Start,$r,[System.Windows.Automation.Text.TextPatternRangeEndpoint]::End)}
 else{$r.MoveEndpointByRange([System.Windows.Automation.Text.TextPatternRangeEndpoint]::End,$r,[System.Windows.Automation.Text.TextPatternRangeEndpoint]::Start)}
 $r.Select()
}
function Bits($range){
 $attr=[System.Windows.Automation.TextPattern];$result=0
 if($range.GetAttributeValue($attr::FontWeightAttribute) -eq 700){$result+=1}
 if($range.GetAttributeValue($attr::IsItalicAttribute) -eq $true){$result+=2}
 if([int]$range.GetAttributeValue($attr::UnderlineStyleAttribute) -eq 1){$result+=4}
 return $result
}
$dir=Join-Path (Split-Path -Parent (Resolve-Path -LiteralPath $Exe).Path) 'qa-global-format'
New-Item -ItemType Directory -Force -Path $dir|Out-Null
$file=Join-Path $dir (([Guid]::NewGuid().ToString('N'))+'.kuidoc')
$large=Join-Path $dir (([Guid]::NewGuid().ToString('N'))+'.kuidoc')
$raw=@('KUIDOC1','4','3','ABC','3','1','1','1','2','1','0','3','def','2','1','1','2','0','0','','0','3','xyz','3','1','5','1','0','1','2','') -join [char]10
$expected=@('KUIDOC1','4','3','ABC','2','1','1','2','7','3','def','1','3','7','0','','0','3','xyz','2','2','7','1','2','') -join [char]10
[IO.File]::WriteAllText($file,$raw)
$p=$null
try{
 $smallLaunch=Launch $file
 Button 3;State 'block 2/4,'
 Button 3;State 'block 3/4,'
 Button 3;State 'block 4/4,'
 Select-Caret 'xy' $true;State 'block 4/4,.*caret 2,'
 # Reverse range across a styleless empty block.
 $steps=@('4:1-4:2','4:0-4:2','3:0-4:2','2:3-4:2','2:2-4:2','2:1-4:2','2:0-4:2','1:3-4:2','1:2-4:2','1:1-4:2')
 foreach($s in $steps){Button 15;State ('select '+$s+',')}
 State 'format 0, mixed 7,.*select 1:1-4:2,.*cross-selection$'
 States 2 2 2
 if([int](Element 8).GetCurrentPropertyValue([System.Windows.Automation.TogglePattern]::ToggleStateProperty) -ne 2){throw 'Mixed property not published'}
 $active=Active;$old=(Pattern).DocumentRange.FindText('B',$false,$false)
 if((Bits $old) -ne 2){throw 'Preexisting local style wrong'}
 [KuiGlobalFormatQA]::Subscribe($active,(Element 8))
 Toggle 8;State 'format 1, mixed 6,.*history 1/3,.*select 1:1-4:2,.*range-formatted$';States 1 2 2
 Wait-For {[KuiGlobalFormatQA]::Texts -gt 0 -and [KuiGlobalFormatQA]::Props -gt 0 -and [KuiGlobalFormatQA]::Last -eq 1} 'Style-only TextChanged or mixed->on event missing'
 if((Bits $old) -ne 3){throw 'Old text range did not observe style-only change'}
 Toggle 9;State 'format 3, mixed 4,.*range-formatted$';States 1 1 2
 Toggle 10;State 'format 7, mixed 0,.*range-formatted$';States 1 1 1
 if((Bits $old) -ne 7 -or (Bits ((Pattern).DocumentRange.FindText('A',$false,$false))) -ne 1){throw 'Selected or unselected local attributes wrong'}
 Toggle 8;State 'format 6, mixed 0,.*history 4/12,.*range-formatted$';States 0 1 1
 Button 11;State 'format 7, mixed 0,.*select 1:1-4:2,.*undo-format$';States 1 1 1
 if((Bits $old) -ne 7){throw 'Old range lost on style undo'}
 Button 12;State 'format 6, mixed 0,.*redo-format$';States 0 1 1
 Button 11;State 'format 7, mixed 0,.*undo-format$'
 [KuiGlobalFormatQA]::Unsubscribe()
 $events=[KuiGlobalFormatQA]::Texts;$propEvents=[KuiGlobalFormatQA]::Props
 Button 5;State 'saved$'
 if([IO.File]::ReadAllText($file) -cne $expected){throw 'Persisted style maps or text differ from exact expected bytes'}
 Close-App
 [void](Launch $file)
 if((Bits ((Pattern).DocumentRange.FindText('A',$false,$false))) -ne 1 -or (Bits ((Pattern).DocumentRange.FindText('B',$false,$false))) -ne 7){throw 'Reload styles lost'}
 Select-Caret 'C' $true;State 'caret 3,'
 Button 16;State 'block 2/4,.*select 1:3-2:0,'
 if((Element 8).Current.IsEnabled -or (Element 9).Current.IsEnabled -or (Element 10).Current.IsEnabled){throw 'Separator-only format was enabled'}
 Close-App
 # Full 1 MiB fixture, alternating styles; format all without duplicating text.
 $sample='x'*4096;$sb=New-Object Text.StringBuilder;$sb2=New-Object Text.StringBuilder
 [void]$sb.Append("KUIDOC1"+[char]10+"256"+[char]10);[void]$sb2.Append("KUIDOC1"+[char]10+"256"+[char]10)
 for($i=0;$i -lt 256;$i++){
  $flag=1-($i%2);$prefix=(@('4096',$sample,'1','4096') -join [char]10)+[char]10
  [void]$sb.Append($prefix+$flag+[char]10);[void]$sb2.Append($prefix+'1'+[char]10)
 }
 [IO.File]::WriteAllText($large,$sb.ToString())
 $largeLaunch=Launch $large
 Button 20;State 'block 256/256,.*total 1048576,.*format 0, mixed 1,.*select 1:0-256:4096,'
 States 2 0 0
 $oldLarge=(Pattern).DocumentRange
 $sw=[Diagnostics.Stopwatch]::StartNew();Toggle 8;State 'format 1, mixed 0,.*history 1/393216,.*select 1:0-256:4096,.*range-formatted$';$applyMs=$sw.ElapsedMilliseconds
 States 1 0 0
 if($oldLarge.GetAttributeValue([System.Windows.Automation.TextPattern]::FontWeightAttribute) -ne 700){throw 'Full-document format missing'}
 $sw.Restart();Button 11;State 'format 0, mixed 1,.*history 1/393216,.*undo-format$';$undoMs=$sw.ElapsedMilliseconds
 if($oldLarge.GetAttributeValue([System.Windows.Automation.TextPattern]::FontWeightAttribute) -ne 400){throw 'Whole document undo left style behind'}
 $sw.Restart();Button 12;State 'format 1, mixed 0,.*history 1/393216,.*redo-format$';$redoMs=$sw.ElapsedMilliseconds
 if($oldLarge.GetAttributeValue([System.Windows.Automation.TextPattern]::FontWeightAttribute) -ne 700){throw 'Whole document redo failed'}
 Button 5;State 'saved$'
 if([IO.File]::ReadAllText($large) -cne $sb2.ToString()){throw 'Full-document persisted payload mismatch'}
 $p.Refresh();$cpu=$p.TotalProcessorTime.TotalSeconds;$clock=[Diagnostics.Stopwatch]::StartNew();Start-Sleep -Seconds $IdleSeconds;$p.Refresh()
 $out=[ordered]@{smallLaunchMs=$smallLaunch;largeLaunchMs=$largeLaunch;documentBytes=1048576;blocks=256;historyPayloadBytes=393216;historyEntries=1;wholeFormatGuiMs=$applyMs;wholeUndoGuiMs=$undoMs;wholeRedoGuiMs=$redoMs;textEvents=$events;togglePropertyEvents=$propEvents;idleSeconds=[math]::Round($clock.Elapsed.TotalSeconds,3);cpuTotalPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$cpu)/$clock.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);reverseSelection='pass';mixedToggle='pass';formatEvents='pass';oldRange='pass';globalStyles='pass';undoRedo='pass';exactSave='pass';separatorDisabled='pass';wholeDocument='pass'}
 Close-App
 [void](Launch $large);State 'block 1/256,.*total 1048576,'
 if((Pattern).DocumentRange.GetAttributeValue([System.Windows.Automation.TextPattern]::FontWeightAttribute) -ne 700){throw 'Full-document restart lost first block style'}
 Close-App;$out.restart='pass';[pscustomobject]$out|ConvertTo-Json
}finally{[KuiGlobalFormatQA]::Unsubscribe();if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}}
