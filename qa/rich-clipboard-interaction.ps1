param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.25.0\document.exe'),[int]$IdleSeconds=5)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes,WindowsBase
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiClipboardQA {
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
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
function Text{return (Pattern).DocumentRange.GetText(-1).Replace([string][char]13,'')}
function Button($id){(Element $id).GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()}
function Send([uint32]$msg,[int64]$v){if(![KuiClipboardQA]::PostMessage($h,$msg,[IntPtr]$v,[IntPtr]::Zero)){throw 'Post failed'}}
function Close-App{Send 0x0010 0;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Close failed'}}
function Launch($name){
 $sw=[Diagnostics.Stopwatch]::StartNew()
 $script:p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -ArgumentList ('--clipboard-local --file "'+$name+'"') -PassThru
 Wait-For {$p.MainWindowHandle -ne [IntPtr]::Zero -and $p.MainWindowTitle -match 'clipboard local, loaded$'} 'Local clipboard window missing'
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
function Make-Full($name,[int]$count){
 $sample='x'*4096;$sb=New-Object Text.StringBuilder
 [void]$sb.Append("KUIDOC1"+[char]10+$count+[char]10)
 for($i=0;$i -lt $count;$i++){
  $flags=$i%8
  [void]$sb.Append((@('4096',$sample,'1','4096',$flags,'') -join [char]10))
 }
 $raw=$sb.ToString();[IO.File]::WriteAllText($name,$raw);return $raw
}
$dir=Join-Path (Split-Path -Parent (Resolve-Path -LiteralPath $Exe).Path) 'qa-rich-clipboard'
New-Item -ItemType Directory -Force -Path $dir|Out-Null
$file=Join-Path $dir (([Guid]::NewGuid().ToString('N'))+'.kuidoc')
$mid=Join-Path $dir (([Guid]::NewGuid().ToString('N'))+'.kuidoc')
$large=Join-Path $dir (([Guid]::NewGuid().ToString('N'))+'.kuidoc')
$raw=@('KUIDOC1','3','4',("A"+[char]10+"BC"),'4','1','1','1','0','1','2','1','0','0','','0','3','xyz','3','1','5','1','0','1','2','') -join [char]10
[IO.File]::WriteAllText($file,$raw)
$p=$null
try{
 $smallLaunch=Launch $file
 Button 3;State 'block 2/3,'
 Button 3;State 'block 3/3,'
 Select-Caret 'xy' $true;State 'block 3/3,.*caret 2,'
 foreach($s in @('3:1-3:2','3:0-3:2','2:0-3:2','1:4-3:2','1:3-3:2','1:2-3:2')){Button 15;State ('select '+$s+',')}
 $old=(Pattern).DocumentRange
 Button 21;State 'history 0/0,.*select 1:2-3:2,.*copied-fragment$'
 Button 22;State 'block 1/1,.*total 3, active 3, caret 2,.*history 1/20,.*cut-fragment$'
 if((Text) -cne ("A"+[char]10+"z")){throw 'Cut text mismatch'}
 $stale=$false;try{$old.Select()}catch{$stale=$true};if(!$stale){throw 'Old range survived structural cut'}
 Button 23;State 'block 3/3,.*total 7, active 3, caret 2,.*history 2/40,.*pasted-fragment$'
 if((Text) -cne 'xyz' -or (Bits ((Pattern).DocumentRange.FindText('x',$false,$false))) -ne 5 -or (Bits ((Pattern).DocumentRange.FindText('z',$false,$false))) -ne 2){throw 'Pasted style/text mismatch'}
 Button 11;State 'block 1/1,.*total 3,.*undo-block$'
 Button 11;State 'block 1/3,.*total 7,.*undo-block$'
 Button 12;State 'block 1/1,.*total 3,.*redo-block$'
 Button 12;State 'block 1/3,.*total 7,.*redo-block$'
 Button 5;State 'saved$'
 if([IO.File]::ReadAllText($file) -cne $raw){throw 'Original structure/styles not restored exactly'}
 # A separator-only action is useful and is copied as two empty pieces.
 Select-Caret 'C' $true;State 'caret 4,'
 Button 16;State 'block 2/3,.*select 1:4-2:0,'
 Button 22;State 'block 1/2,.*total 7,.*cut-fragment$'
 Button 23;State 'block 2/3,.*total 7, active 0,.*pasted-fragment$'
 Button 5;State 'saved$'
 if([IO.File]::ReadAllText($file) -cne $raw){throw 'Separator-only roundtrip failed'}
 Close-App
 $midRaw=Make-Full $mid 16;$midLaunch=Launch $mid
 Button 20;State 'block 16/16,.*total 65536,.*select 1:0-16:4096,'
 $sw=[Diagnostics.Stopwatch]::StartNew();Button 21;State 'history 0/0,.*copied-fragment$';$copyMs=$sw.ElapsedMilliseconds
 $sw.Restart();Button 22;State 'block 1/1,.*total 0, active 0,.*history 1/131072,.*cut-fragment$';$cutMs=$sw.ElapsedMilliseconds
 $sw.Restart();Button 23;State 'block 16/16,.*total 65536, active 4096, caret 4096,.*history 2/262144,.*pasted-fragment$';$pasteMs=$sw.ElapsedMilliseconds
 if((Bits (Pattern).DocumentRange) -ne 7){throw 'Last large block style failed'}
 Button 11;State 'block 1/1,.*total 0,.*undo-block$'
 Button 11;State 'block 1/16,.*total 65536,.*undo-block$'
 Button 12;State 'block 1/1,.*total 0,.*redo-block$'
 Button 12;State 'block 1/16,.*total 65536,.*redo-block$'
 Button 5;State 'saved$'
 if([IO.File]::ReadAllText($mid) -cne $midRaw){throw '64 KiB exact clip roundtrip mismatch'}
 Close-App
 [void](Make-Full $large 256);$largeHash=(Get-FileHash -LiteralPath $large).Hash
 $largeLaunch=Launch $large
 Button 20;State 'block 256/256,.*total 1048576,.*select 1:0-256:4096,'
 $sw.Restart();Button 21;State 'history 0/0,.*copied-fragment$';$fullCopyMs=$sw.ElapsedMilliseconds
 $sw.Restart();Button 22;State 'block 1/1,.*total 0,.*history 1/[0-9]+,.*cut-fragment$';$fullCutMs=$sw.ElapsedMilliseconds
 $sw.Restart();Button 23;State 'block 256/256,.*total 1048576,.*history 2/[0-9]+,.*pasted-fragment$';$fullPasteMs=$sw.ElapsedMilliseconds
 $p.Refresh();if($p.MainWindowTitle -notmatch 'history 2/([0-9]+),'){throw 'Missing history payload'};$fullHistory=[int]$Matches[1];if($fullHistory -gt 131072){throw 'Packed history too large'}
 Button 11;State 'block 1/1,.*total 0,.*undo-block$'
 Button 11;State 'block 1/256,.*total 1048576,.*undo-block$'
 Button 12;State 'block 1/1,.*total 0,.*redo-block$'
 Button 12;State 'block 1/256,.*total 1048576,.*redo-block$'
 Button 5;State 'saved$'
 if((Get-FileHash -LiteralPath $large).Hash -ne $largeHash){throw 'Packed history changed exact file'}
 $p.Refresh();$cpu=$p.TotalProcessorTime.TotalSeconds;$clock=[Diagnostics.Stopwatch]::StartNew();Start-Sleep -Seconds $IdleSeconds;$p.Refresh()
 $result=[ordered]@{transport='process-local (no system clipboard)';smallLaunchMs=$smallLaunch;midLaunchMs=$midLaunch;largeLaunchMs=$largeLaunch;roundtripBytes=65536;copyGuiMs=$copyMs;cutGuiMs=$cutMs;pasteGuiMs=$pasteMs;structuralHistoryPayloadBytes=262144;fullCopyBytes=1048576;fullCopyGuiMs=$fullCopyMs;idleSeconds=[math]::Round($clock.Elapsed.TotalSeconds,3);cpuTotalPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$cpu)/$clock.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);reverseCopy='pass';cutPaste='pass';oldRangeRevoked='pass';preservedStyles='pass';exactPersistence='pass';separatorOnly='pass';undoRedo='pass';largeCopy='pass';fullCutGuiMs=$fullCutMs;fullPasteGuiMs=$fullPasteMs;fullHistoryPayloadBytes=$fullHistory;fullRoundtrip='pass'}
 Close-App;[pscustomobject]$result|ConvertTo-Json
}finally{if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}}
