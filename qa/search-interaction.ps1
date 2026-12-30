param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.23.0\document.exe'))
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiSearchQA {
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
function Send([uint32]$msg,[int64]$v){if(![KuiSearchQA]::PostMessage($h,$msg,[IntPtr]$v,[IntPtr]::Zero)){throw 'Post failed'}}
function Launch{
 $script:p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -ArgumentList ('--clipboard-local --file "'+$file+'"') -PassThru
 State 'clipboard local, loaded$'
 $script:h=$p.MainWindowHandle
}
function Enter-Query([string]$query){(Element 13).SetFocus();Start-Sleep -Milliseconds 150;foreach($c in $query.ToCharArray()){Send 0x0102 ([int]$c)};Start-Sleep -Milliseconds 100}
function Close-App{Send 0x0010 0;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Close failed'}}
$dir=Join-Path (Split-Path -Parent (Resolve-Path -LiteralPath $Exe).Path) 'qa-search'
New-Item -ItemType Directory -Force -Path $dir | Out-Null
$file=Join-Path $dir (([Guid]::NewGuid().ToString('N'))+'.kuidoc')
$raw=@('KUIDOC1','3','11','alpha alpha','1','11','0','0','','0','11','omega alpha','1','11','2','') -join [char]10
[IO.File]::WriteAllText($file,$raw)
$p=$null
try{
 Launch;Enter-Query 'alpha'
 $sw=[Diagnostics.Stopwatch]::StartNew();Button 14;State 'select 1:0-1:5,.*found$';$firstMs=$sw.ElapsedMilliseconds
 Button 14;State 'select 1:6-1:11,.*found$'
 Send 0x0100 114;State 'select 3:6-3:11,.*found$'
 Button 24;State 'block 1/3,.*caret 6,.*select 1:6-1:11,.*found$'
 Button 24;State 'block 1/3,.*caret 0,.*select 1:0-1:5,.*found$'
 Button 24;State 'block 3/3,.*caret 6,.*select 3:6-3:11,.*found$'
 Close-App
 Launch;Enter-Query 'alpha\n\nomega'
 Button 14;State 'block 3/3,.*caret 5,.*history 0/0,.*select 1:6-3:5,.*found$'
 Button 24;State 'block 1/3,.*caret 6,.*select 1:6-3:5,.*found$'
 Close-App
 Launch;Enter-Query 'missing'
 Button 14;State 'history 0/0,.*select 1:0-1:0,.*not-found$'
 Close-App
 if([IO.File]::ReadAllText($file) -cne $raw){throw 'Search changed source'}
 [pscustomobject]@{firstGuiMs=$firstMs;nextSameBlock='pass';F3='pass';previous='pass';wrap='pass';acrossEmptyBlock='pass';reverseCrossBlock='pass';notFound='pass';sourceUnchanged='pass'}|ConvertTo-Json
}finally{if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}}
