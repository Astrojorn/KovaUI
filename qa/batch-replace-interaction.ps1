param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.25.0\document.exe'))
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiBatchQA {
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
}
'@
function Wait-For([scriptblock]$Pred,[string]$Message) {
 $deadline=[DateTime]::UtcNow.AddSeconds(15)
 do {$p.Refresh();if($p.HasExited){throw "Exited: $Message"};if(& $Pred){return};Start-Sleep -Milliseconds 35} while([DateTime]::UtcNow -lt $deadline)
 throw "$Message; title=$($p.MainWindowTitle)"
}
function State($re){Wait-For {$p.MainWindowTitle -match $re} "Expected $re"}
function Root{return [System.Windows.Automation.AutomationElement]::FromHandle($h)}
function Element($id){$c=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::AutomationIdProperty,('kui-'+$id));return (Root).FindFirst([System.Windows.Automation.TreeScope]::Descendants,$c)}
function Button($id){(Element $id).GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()}
function Send([uint32]$msg,[int64]$v){if(![KuiBatchQA]::PostMessage($h,$msg,[IntPtr]$v,[IntPtr]::Zero)){throw 'Post failed'}}
function Launch{
 $script:p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -ArgumentList ('--clipboard-local --file "'+$file+'"') -PassThru
 State 'clipboard local, loaded$'
 $script:h=$p.MainWindowHandle
}
function Enter-Query([string]$query,[int]$id=13){(Element $id).SetFocus();Start-Sleep -Milliseconds 150;foreach($c in $query.ToCharArray()){Send 0x0102 ([int]$c)};Start-Sleep -Milliseconds 100}
function Close-App{Send 0x0010 0;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Close failed'}}
$dir=Join-Path (Split-Path -Parent (Resolve-Path -LiteralPath $Exe).Path) 'qa-batch'
New-Item -ItemType Directory -Force -Path $dir | Out-Null
$file=Join-Path $dir (([Guid]::NewGuid().ToString('N'))+'.kuidoc')
$raw=@('KUIDOC1','3','11','alpha alpha','1','11','0','0','','0','11','omega alpha','1','11','2','') -join [char]10
[IO.File]::WriteAllText($file,$raw)
$p=$null
try{
 Launch;Enter-Query 'alpha';Enter-Query 'Z' 25
 $sw=[Diagnostics.Stopwatch]::StartNew();Button 27;State 'block 1/3,.*total 10, active 3, caret 0,.*history 1/64,.*replaced-all 3$';$batchMs=$sw.ElapsedMilliseconds
 Button 5;State 'saved$'
 $expected=@('KUIDOC1','3','3','Z Z','1','3','0','0','','0','7','omega Z','1','7','2','') -join [char]10
 if([IO.File]::ReadAllText($file) -cne $expected){throw 'Batch exact output failed'}
 Button 11;State 'block 1/3,.*total 22,.*undo-block$'
 Button 5;State 'saved$'
 if([IO.File]::ReadAllText($file) -cne $raw){throw 'Batch undo exact mismatch'}
 Button 12;State 'block 1/3,.*total 10,.*redo-block$'
 Button 5;State 'saved$'
 if([IO.File]::ReadAllText($file) -cne $expected){throw 'Batch redo exact mismatch'}
 Button 27;State 'history 1/64,.*replace-all-no-change 0$'
 Close-App
 [IO.File]::WriteAllText($file,$raw)
 Launch;Enter-Query 'alpha\n\nomega';Enter-Query 'Z' 25;Button 27;State 'block 1/1,.*active 13, caret 0,.*replaced-all 1$'
 Button 5;State 'saved$'
 $expected=@('KUIDOC1','1','13','alpha Z alpha','2','7','0','6','2','') -join [char]10
 if([IO.File]::ReadAllText($file) -cne $expected){throw 'Cross-block batch styles failed'}
 Close-App
 $literal='x'*4096
 $limit=@('KUIDOC1','2','4096',$literal,'1','4096','0','1','x','1','1','0','') -join [char]10
 [IO.File]::WriteAllText($file,$limit)
 Launch;Enter-Query 'x';Enter-Query 'Y' 25;Button 27;State 'total 4097,.*history 0/0,.*replace-all-limit-or-invalid$'
 Button 5;State 'saved$'
 if([IO.File]::ReadAllText($file) -cne $limit){throw 'Cap rejected with changed output'}
 Close-App
 [pscustomobject]@{batchGuiMs=$batchMs;originalMatches=3;singleUndoRedo='pass';exactPersistence='pass';crossBlockStyles='pass';noMatch='pass';matchCapAtomic='pass'}|ConvertTo-Json
}finally{if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}}
