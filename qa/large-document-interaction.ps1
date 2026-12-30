param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.15.0\document.exe'),[Parameter(Mandatory=$true)][string]$Source,[int]$IdleSeconds=5)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiLargeDocQA {
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
}
'@
function Wait-For([scriptblock]$Pred,[string]$Message){
 $deadline=[DateTime]::UtcNow.AddSeconds(12)
 do{
  $p.Refresh();if($p.HasExited){throw "Unexpected exit $($p.ExitCode): $Message"}
  if(& $Pred){return}
  Start-Sleep -Milliseconds 50
 }while([DateTime]::UtcNow -lt $deadline)
 throw "$Message; title=$($p.MainWindowTitle)"
}
function Root {return [System.Windows.Automation.AutomationElement]::FromHandle($h)}
function Element($id){
 $cond=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::AutomationIdProperty,$id)
 return (Root).FindFirst([System.Windows.Automation.TreeScope]::Descendants,$cond)
}
function Active {
 $cond=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::NameProperty,'Active block')
 return (Root).FindFirst([System.Windows.Automation.TreeScope]::Descendants,$cond)
}
function Pattern {return (Active).GetCurrentPattern([System.Windows.Automation.TextPattern]::Pattern)}
function Text {return (Pattern).DocumentRange.GetText(-1)}
function Button($id){(Element $id).GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()}
function Send([uint32]$msg,[Int64]$v,[IntPtr]$l=[IntPtr]::Zero){if(![KuiLargeDocQA]::PostMessage($h,$msg,[IntPtr]$v,$l)){throw 'Post failed'}}
function State($regex){Wait-For {$p.MainWindowTitle -match $regex} "Expected $regex"}
function VisibleCount {$p.Refresh();if($p.MainWindowTitle -match 'visible (\d+):(\d+)'){return [int]$Matches[2]-[int]$Matches[1]};return -1}
function NavBase {$p.Refresh();if($p.MainWindowTitle -match 'block (\d+)/\d+,.*id (\d+),'){return [int]$Matches[2]-2048-([int]$Matches[1]-1)};throw 'Nav ID missing'}
function Launch($fileName){
 $script:p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -ArgumentList ('--file "'+$fileName+'"') -PassThru
 Wait-For {$p.MainWindowHandle -ne [IntPtr]::Zero -and $p.MainWindowTitle -match 'block 1/256'} 'Large document window missing'
 $script:h=$p.MainWindowHandle
}
function Close-App {Send 0x0010 0;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Document close failed'}}
$base=Join-Path (Split-Path -Parent (Resolve-Path -LiteralPath $Exe).Path) 'qa-document'
New-Item -ItemType Directory -Path $base -Force|Out-Null
$file=Join-Path $base (([Guid]::NewGuid().ToString('N'))+'.kuidoc')
Copy-Item -LiteralPath (Resolve-Path -LiteralPath $Source).Path -Destination $file
$p=$null
try{
 $sw=[Diagnostics.Stopwatch]::StartNew();Launch $file;$launch=$sw.ElapsedMilliseconds
 State 'total 1048576, active 4096'
 $firstVisible=VisibleCount
 if($firstVisible -lt 2 -or $firstVisible -gt 80){throw 'Navigator did not virtualize'}
 $baseId=NavBase
 # Wheel uses real physical screen coordinates inside first navigator row.
 $row=(Element ('kui-'+$baseId)).Current.BoundingRectangle
 $x=[int]($row.Left+10);$y=[int]($row.Top+10)
 $point=[IntPtr](([int64]($x -band 65535)) -bor ([int64]($y -band 65535) -shl 16))
 $delta=[int64]((-1200 -band 65535) -shl 16)
 for($i=0;$i -lt 11;$i++){Send 0x020A $delta $point}
 State 'visible \d+:256,'
 $lastVisible=VisibleCount
 if($lastVisible -gt 80){throw 'Navigator materialized all blocks'}
 $buttons=(Root).FindAll([System.Windows.Automation.TreeScope]::Descendants,[System.Windows.Automation.Condition]::TrueCondition).Count
 if($buttons -gt 100){throw 'UIA tree not virtualized'}
 Button ('kui-'+($baseId+255));State 'block 256/256,.*active 4096'
 if((Text)[0] -ne 'x'){throw 'Wrong last block'}
 (Element 'kui-13').SetFocus()
 Send 0x0102 89
 Button 'kui-14';State 'block 1/256,.*found$'
 if((Text)[0] -ne 'Y'){throw 'Search wrap did not locate marker'}
 Button 'kui-14';State 'block 2/256,.*found$'
 $range=(Pattern).DocumentRange.FindText('Y',$false,$false)
 if(!$range){throw 'Search result missing text'}
 $range.Select();Start-Sleep -Milliseconds 100
 (Active).SetFocus();Send 0x0102 90
 State 'active 4096, caret 1,.*changed$'
 if((Text)[0] -ne 'Z'){throw 'Local edit failed'}
 Button 'kui-3';State 'block 3/256,.*history 1/16384,'
 Button 'kui-11';State 'block 2/256,.*undo-block$'
 if((Text)[0] -ne 'Y'){throw 'Document undo failed'}
 Button 'kui-12';State 'block 2/256,.*redo-block$'
 if((Text)[0] -ne 'Z'){throw 'Document redo failed'}
 Button 'kui-5';State 'saved$'
 if((Get-Item -LiteralPath $file).Length -lt 1048576){throw 'Saved large file too small'}
 Close-App;Launch $file
 State 'total 1048576, active 4096'
 if((Text)[0] -ne 'Y'){throw 'Unrelated first block changed'}
 Button 'kui-3';State 'block 2/256'
 if((Text)[0] -ne 'Z'){throw 'Large file edit not persisted'}
 $p.Refresh();$cpu=$p.TotalProcessorTime.TotalSeconds;$clock=[Diagnostics.Stopwatch]::StartNew()
 Start-Sleep -Seconds $IdleSeconds;$p.Refresh()
 $result=[ordered]@{launchWindowMs=$launch;documentBytes=1048576;blocks=256;firstVisible=$firstVisible;lastVisible=$lastVisible;uiaDescendants=$buttons;idleSeconds=[math]::Round($clock.Elapsed.TotalSeconds,3);cpuTotalPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$cpu)/$clock.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);virtualScroll='pass';searchWrap='pass';localEdit='pass';docUndoRedo='pass';streamSaveRestart='pass'}
 Close-App;$result.close='pass';[pscustomobject]$result|ConvertTo-Json
}finally{if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}}
