param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.16.0\document.exe'),[int]$IdleSeconds=5)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiCrossQA {
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
}
'@
function Wait-For([scriptblock]$Pred,[string]$Message){
 $deadline=[DateTime]::UtcNow.AddSeconds(10)
 do {
  $p.Refresh();if($p.HasExited){throw "Unexpected exit $($p.ExitCode): $Message"}
  if(& $Pred){return};Start-Sleep -Milliseconds 50
 }while([DateTime]::UtcNow -lt $deadline)
 throw "$Message; title=$($p.MainWindowTitle)"
}
function State($regex){Wait-For {$p.MainWindowTitle -match $regex} "Expected $regex"}
function Root{return [System.Windows.Automation.AutomationElement]::FromHandle($h)}
function Active{
 $c=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::NameProperty,'Active block')
 return (Root).FindFirst([System.Windows.Automation.TreeScope]::Descendants,$c)
}
function Pattern{return (Active).GetCurrentPattern([System.Windows.Automation.TextPattern]::Pattern)}
function Text{return (Pattern).DocumentRange.GetText(-1)}
function Button($id){
 $c=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::AutomationIdProperty,('kui-'+$id))
 $e=(Root).FindFirst([System.Windows.Automation.TreeScope]::Descendants,$c)
 $e.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
}
function Send([uint32]$msg,[int]$v){if(![KuiCrossQA]::PostMessage($h,$msg,[IntPtr]$v,[IntPtr]::Zero)){throw 'Post failed'}}
function Key([int]$v){Send 0x0100 $v}
function Close-App{Send 0x0010 0;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Close failed'}}
function Launch{
 $script:p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -ArgumentList ('--file "'+$file+'"') -PassThru
 Wait-For {$p.MainWindowHandle -ne [IntPtr]::Zero -and $p.MainWindowTitle -match 'block 1/'} 'Window missing'
 $script:h=$p.MainWindowHandle
}
$dir=Join-Path (Split-Path -Parent (Resolve-Path -LiteralPath $Exe).Path) 'qa-cross'
New-Item -ItemType Directory -Force -Path $dir|Out-Null
$file=Join-Path $dir (([Guid]::NewGuid().ToString('N'))+'.kuidoc')
[IO.File]::WriteAllText($file,(@('KUIDOC1','3','3','abc','1','3','1','3','xyz','1','3','2','4','tail','1','4','0','') -join [char]10))
$p=$null
try{
 $timer=[Diagnostics.Stopwatch]::StartNew();Launch;$launch=$timer.ElapsedMilliseconds
 State 'block 1/3,.*loaded$'
 $old=(Pattern).DocumentRange
 (Active).SetFocus();Key 35;State 'caret 3,'
 Key 39;State 'block 2/3,.*caret 0,.*cursor$'
 if((Text) -cne 'xyz'){throw 'Right boundary failed'}
 $stale=$false;try{$old.Select()}catch{$stale=$true}
 if(!$stale){throw 'Old block UIA action accepted'}
 Key 37;State 'block 1/3,.*caret 3,.*cursor$'
 Key 37;State 'caret 2,'
 # Accessible extension controls invoke the same transition as Shift arrows.
 Button 16;State 'select 1:2-1:3,'
 Button 16;State 'block 2/3,.*select 1:2-2:0,.*cross-selection$'
 Button 16;State 'select 1:2-2:1,.*cross-selection$'
 $local=(Pattern).GetSelection()
 if($local.Count -ne 1 -or $local[0].GetText(-1) -cne 'x'){throw 'Projected local UIA selection wrong'}
 $marker=(Root).FindAll([System.Windows.Automation.TreeScope]::Descendants,[System.Windows.Automation.Condition]::TrueCondition)|Where-Object {$_.Current.Name -like '*Block*' -and $_.Current.Name.StartsWith('* ')}
 if(@($marker).Count -ne 2){throw 'Selected sidebar markers missing'}
 Send 0x0102 81;State 'block 1/2,.*active 5, caret 3,.*range-edited$'
 if((Text) -cne 'abQyz'){throw 'Cross replacement wrong'}
 $tp=Pattern;$b=$tp.DocumentRange.FindText('ab',$false,$false);$y=$tp.DocumentRange.FindText('yz',$false,$false)
 if($b.GetAttributeValue([System.Windows.Automation.TextPattern]::FontWeightAttribute) -ne 700 -or $y.GetAttributeValue([System.Windows.Automation.TextPattern]::IsItalicAttribute) -ne $true){throw 'Unaffected style lost'}
 Button 11;State 'block 1/3,.*undo-block$';if((Text) -cne 'abc'){throw 'Undo failed'}
 Button 12;State 'block 1/2,.*redo-block$';if((Text) -cne 'abQyz'){throw 'Redo failed'}
 (Active).SetFocus();Key 35;State 'caret 5,'
 Key 39;State 'block 2/2,.*caret 0,'
 Key 8;State 'block 1/1,.*active 9, caret 5,.*range-edited$'
 if((Text) -cne 'abQyztail'){throw 'Merge failed'}
 Button 17;State 'block 2/2,.*active 4, caret 0,.*split-block$'
 if((Text) -cne 'tail'){throw 'Split failed'}
 Button 15;State 'block 1/2,.*select 1:5-2:0,.*cross-selection$'
 Button 15;State 'select 1:4-2:0,.*cross-selection$'
 Key 46;State 'block 1/1,.*active 8, caret 4,.*range-edited$'
 if((Text) -cne 'abQytail'){throw 'Reverse selection deletion failed'}
 Button 5;State 'saved$'
 $bytes=[IO.File]::ReadAllBytes($file)
 Close-App;Launch;State 'block 1/1,.*loaded$'
 if((Text) -cne 'abQytail'){throw 'Restart mismatch'}
 $p.Refresh();$cpu=$p.TotalProcessorTime.TotalSeconds;$clock=[Diagnostics.Stopwatch]::StartNew()
 Start-Sleep -Seconds $IdleSeconds;$p.Refresh()
 $out=[ordered]@{launchWindowMs=$launch;serializedBytes=$bytes.Length;idleSeconds=[math]::Round($clock.Elapsed.TotalSeconds,3);cpuTotalPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$cpu)/$clock.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);arrows='pass';forwardSelection='pass';reverseSelection='pass';projectedUIA='pass';staleRange='pass';replace='pass';styles='pass';undoRedo='pass';merge='pass';split='pass';delete='pass';saveRestart='pass'}
 Close-App;[pscustomobject]$out|ConvertTo-Json
}finally{if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}}
