param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.14.0\document.exe'),[int]$IdleSeconds=3)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiDocumentQA {
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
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
function Active {
 $root=[System.Windows.Automation.AutomationElement]::FromHandle($h)
 $cond=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::NameProperty,'Active block')
 return $root.FindFirst([System.Windows.Automation.TreeScope]::Descendants,$cond)
}
function Pattern {return (Active).GetCurrentPattern([System.Windows.Automation.TextPattern]::Pattern)}
function Text {return (Pattern).DocumentRange.GetText(-1)}
function Button($id){(Element $id).GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()}
function Toggle($id){(Element $id).GetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern).Toggle()}
function Send([uint32]$msg,[int]$v){if(![KuiDocumentQA]::PostMessage($h,$msg,[IntPtr]$v,[IntPtr]::Zero)){throw 'Post failed'}}
function State($regex){Wait-For {$p.MainWindowTitle -match $regex} "Expected $regex"}
function Launch($fileName){
 $script:p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -ArgumentList ('--file "'+$fileName+'"') -PassThru
 Wait-For {$p.MainWindowHandle -ne [IntPtr]::Zero -and $p.MainWindowTitle -match 'block 1/'} 'Document window missing'
 $script:h=$p.MainWindowHandle
}
function Close-App {Send 0x0010 0;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Document close failed'}}
$base=Join-Path (Split-Path -Parent (Resolve-Path -LiteralPath $Exe).Path) 'qa-document'
New-Item -ItemType Directory -Path $base -Force|Out-Null
$file=Join-Path $base (([Guid]::NewGuid().ToString('N'))+'.kuidoc')
$invalid=Join-Path $base (([Guid]::NewGuid().ToString('N'))+'.kuidoc')
$p=$null
try{
 $sw=[Diagnostics.Stopwatch]::StartNew();Launch $file;$launch=$sw.ElapsedMilliseconds
 State 'block 1/1,.*active 0'
 $private=$null;if((Element 'kui-7').TryGetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern,[ref]$private)){throw 'File path unexpectedly shared'}
 Send 0x0102 65;Send 0x0102 101;Send 0x0102 769;Send 0x0109 0x1F600
 State 'active 8, caret 8'
 $expected='Ae'+[char]769+[char]0xD83D+[char]0xDE00
 if((Text) -cne $expected){throw 'Initial document Unicode mismatch'}
 $old=(Pattern).DocumentRange;$old.Select();Start-Sleep -Milliseconds 150
 Toggle 'kui-8';State 'format 1'
 if($old.GetAttributeValue([System.Windows.Automation.TextPattern]::FontWeightAttribute) -ne 700){throw 'Style not applied'}
 Button 'kui-4';State 'block 2/2,.*active 0'
 $stale=$false;try{$old.Select()}catch{$stale=$true}
 if(!$stale){throw 'Previous block range still actionable'}
 (Active).SetFocus();foreach($c in 'Beta'.ToCharArray()){Send 0x0102 ([int]$c)}
 State 'active 4, caret 4'
 Button 'kui-5';State 'saved$'
 if(!(Test-Path -LiteralPath $file)){throw 'Saved file missing'}
 $bytes=[IO.File]::ReadAllBytes($file);$encoded=[Text.Encoding]::UTF8.GetString($bytes)
 if(!$encoded.StartsWith("KUIDOC1"+[char]10+"2"+[char]10)){throw 'Invalid serialized header'}
 (Active).SetFocus();Send 0x0102 88;State 'active 5, caret 5'
 Button 'kui-6';State 'confirm-discard$'
 Button 'kui-6';State 'loaded$'
 Wait-For {(Text) -ceq $expected} 'Restored block one text mismatch'
 if((Pattern).DocumentRange.GetAttributeValue([System.Windows.Automation.TextPattern]::FontWeightAttribute) -ne 700){throw 'Restored style missing'}
 Button 'kui-3';State 'block 2/2,.*active 4'
 if((Text) -cne 'Beta'){throw 'Restored second block mismatch'}
 # Modify only our synthetic fixture to exercise load rejection and rollback.
 [IO.File]::WriteAllText($file,("KUIDOC1"+[char]10+"1"+[char]10+"4097"+[char]10))
 Button 'kui-6';State 'invalid-document$'
 if((Text) -cne 'Beta'){throw 'Failed load replaced current document'}
 [IO.File]::WriteAllBytes($file,$bytes)
 Close-App
 Launch $file;State 'loaded$'
 if((Text) -cne $expected){throw 'Restart did not restore saved document'}
 if((Pattern).DocumentRange.GetAttributeValue([System.Windows.Automation.TextPattern]::FontWeightAttribute) -ne 700){throw 'Restart style missing'}
 Button 'kui-3';State 'block 2/2,.*active 4'
 if((Text) -cne 'Beta'){throw 'Restart second block mismatch'}
 $p.Refresh();$cpu=$p.TotalProcessorTime.TotalSeconds;$clock=[Diagnostics.Stopwatch]::StartNew()
 Start-Sleep -Seconds $IdleSeconds;$p.Refresh()
 $result=[ordered]@{launchWindowMs=$launch;serializedBytes=$bytes.Length;idleSeconds=[math]::Round($clock.Elapsed.TotalSeconds,3);cpuTotalPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$cpu)/$clock.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);unicode='pass';style='pass';blockNav='pass';staleBlock='pass';fileSave='pass';discardGuard='pass';invalidLoadRollback='pass';restart='pass';privatePath='pass'}
 Close-App
 [IO.File]::WriteAllText($invalid,'invalid synthetic document')
 $hash=(Get-FileHash -LiteralPath $invalid).Hash
 Launch $invalid;State 'invalid-document$'
 Button 'kui-5';State 'confirm-overwrite$'
 if((Get-FileHash -LiteralPath $invalid).Hash -ne $hash){throw 'Existing file overwritten without confirmation'}
 Close-App
 $result.overwriteGuard='pass';$result.close='pass'
 [pscustomobject]$result|ConvertTo-Json
}finally{
 if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}
 # Keep synthetic artifacts in the ignored, versioned QA directory.
}
