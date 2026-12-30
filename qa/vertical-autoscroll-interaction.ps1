param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.18.0\document.exe'),[int]$IdleSeconds=5)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes,WindowsBase
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiVerticalQA {
 [StructLayout(LayoutKind.Sequential)] public struct POINT {public int X,Y;}
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern bool ScreenToClient(IntPtr h,ref POINT p);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h,int c);
 [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
}
'@
function Wait-For([scriptblock]$Pred,[string]$Message){
 $deadline=[DateTime]::UtcNow.AddSeconds(12)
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
function Send([uint32]$msg,[int64]$v,[IntPtr]$l=[IntPtr]::Zero){if(![KuiVerticalQA]::PostMessage($h,$msg,[IntPtr]$v,$l)){throw 'Post failed'}}
function Key([int]$v){Send 0x0100 $v}
function Packed([int]$x,[int]$y){return [IntPtr](([int64]($x -band 65535)) -bor ([int64]($y -band 65535) -shl 16))}
function Client([double]$x,[double]$y){
 $pt=New-Object KuiVerticalQA+POINT;$pt.X=[int]$x;$pt.Y=[int]$y
 if(![KuiVerticalQA]::ScreenToClient($h,[ref]$pt)){throw 'ScreenToClient failed'}
 return Packed $pt.X $pt.Y
}
function Wheel([int]$delta,[double]$x,[double]$y){Send 0x020A ([int64](($delta -band 65535) -shl 16)) (Packed ([int]$x) ([int]$y))}
function Stamp{
 $p.Refresh()
 if($p.MainWindowTitle -notmatch 'block (\d+)/(\d+),.*caret (\d+),.*viewport (\d+):(\d+)/\d+, offset (\d+),.*drag (\d+)/(\d+)/(\d+)'){throw "Missing stamp: $($p.MainWindowTitle)"}
 return [pscustomobject]@{block=[int]$Matches[1];total=[int]$Matches[2];caret=[int]$Matches[3];first=[int]$Matches[4];end=[int]$Matches[5];offset=[int]$Matches[6];drag=[int]$Matches[7];armed=[int]$Matches[8];ticks=[int]$Matches[9]}
}
function NavBase{$p.Refresh();if($p.MainWindowTitle -match 'block (\d+)/\d+,.*id (\d+),'){return [int]$Matches[2]-2048-([int]$Matches[1]-1)};throw 'Nav ID missing'}
function NavRow{
 $p.Refresh();if($p.MainWindowTitle -notmatch 'visible (\d+):(\d+)'){throw 'Missing nav'}
 return (Element ((NavBase)+[int]$Matches[1])).Current.BoundingRectangle
}
function FirstBlock{
 $nav=NavRow;for($i=0;$i -lt 12;$i++){Wheel 12000 ($nav.Left+5) ($nav.Top+5)}
 State 'visible 0:'
 Button (NavBase);State 'block 1/1000,'
 (Active).SetFocus();State 'block 1/1000,.*caret 0,'
}
function Select-Caret([string]$word,[bool]$end){
 $r=(Pattern).DocumentRange.FindText($word,$false,$false)
 if(!$r){throw "Missing range $word"}
 if($end){$r.MoveEndpointByRange([System.Windows.Automation.Text.TextPatternRangeEndpoint]::Start,$r,[System.Windows.Automation.Text.TextPatternRangeEndpoint]::End)}
 else{$r.MoveEndpointByRange([System.Windows.Automation.Text.TextPatternRangeEndpoint]::End,$r,[System.Windows.Automation.Text.TextPatternRangeEndpoint]::Start)}
 $r.Select()
}
function ActiveBox{return (Active).Current.BoundingRectangle}
function Begin-Drag($point){
 Send 0x0201 1 $point
 Wait-For {(Stamp).drag -eq 1} 'Native drag not captured'
}
function Frozen($before,[int]$wait=350){
 Start-Sleep -Milliseconds $wait;$after=Stamp
 if($after.ticks -ne $before.ticks -or $after.first -ne $before.first -or $after.offset -ne $before.offset -or $after.armed -ne 0){throw "Unexpected continued scroll: $($before|ConvertTo-Json -Compress) -> $($after|ConvertTo-Json -Compress)"}
}
$dir=Join-Path (Split-Path -Parent (Resolve-Path -LiteralPath $Exe).Path) 'qa-vertical'
New-Item -ItemType Directory -Force -Path $dir|Out-Null
$file=Join-Path $dir (([Guid]::NewGuid().ToString('N'))+'.kuidoc')
$blocks=New-Object 'System.Collections.Generic.List[string]'
$blocks.Add('abcdef');$blocks.Add('x');$blocks.Add('abcdef');$blocks.Add(('abcdef','x','abcdef' -join [char]10));$blocks.Add('');$blocks.Add('abcdefgh');$blocks.Add(('alpha beta gamma delta epsilon '*24))
for($i=7;$i -lt 1000;$i++){$blocks.Add("Block $i - bounded drag selection")}
$sb=New-Object Text.StringBuilder
[void]$sb.Append("KUIDOC1"+[char]10+"1000"+[char]10)
foreach($b in $blocks){
 $n=[Text.Encoding]::UTF8.GetByteCount($b)
 if($n -eq 0){[void]$sb.Append("0"+[char]10+[char]10+"0"+[char]10)}
 else{[void]$sb.Append("$n"+[char]10+$b+[char]10+"1"+[char]10+"$n"+[char]10+"0"+[char]10)}
}
[IO.File]::WriteAllText($file,$sb.ToString())
$p=$null
try{
 $timer=[Diagnostics.Stopwatch]::StartNew();$p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -ArgumentList ('--file "'+$file+'"') -PassThru
 Wait-For {$p.MainWindowHandle -ne [IntPtr]::Zero -and $p.MainWindowTitle -match 'block 1/1000.*loaded$'} 'Window missing'
 $h=$p.MainWindowHandle;$launch=$timer.ElapsedMilliseconds;$scale=[KuiVerticalQA]::GetDpiForWindow($h)/96.0
 $sourceHash=(Get-FileHash -LiteralPath $file).Hash
 (Active).SetFocus();Select-Caret 'abcd' $true;State 'block 1/1000,.*caret 4,'
 Key 40;State 'block 2/1000,.*caret 1,'
 Key 40;State 'block 3/1000,.*caret 4,'
 Key 38;State 'block 2/1000,.*caret 1,'
 Key 38;State 'block 1/1000,.*caret 4,'
 # Accessible extension controls exercise the same path as Shift+Up/Down
 # without mutating real keyboard modifier state.
 Button 19;State 'block 2/1000,.*select 1:4-2:1,.*cross-selection$'
 Button 19;State 'block 3/1000,.*select 1:4-3:4,.*cross-selection$'
 Button 18;State 'block 2/1000,.*select 1:4-2:1,'
 Button 18;State 'block 1/1000,.*select 1:4-1:4,'
 Key 40;State 'block 2/1000,.*caret 1,'
 Key 40;State 'block 3/1000,.*caret 4,'
 Button 18;State 'block 2/1000,.*select 2:1-3:4,.*cross-selection$'
 Button 18;State 'block 1/1000,.*select 1:4-3:4,.*cross-selection$'
 Key 40;State 'block 2/1000,.*select 2:1-2:1,'
 Key 40;State 'block 3/1000,.*caret 4,'
 Key 40;State 'block 4/1000,.*caret 4,'
 Key 40;State 'block 4/1000,.*caret 8,'
 Key 40;State 'block 4/1000,.*caret 13,'
 Key 40;State 'block 5/1000,.*caret 0,'
 Key 40;State 'block 6/1000,.*caret 4,'
 Key 38;State 'block 5/1000,.*caret 0,'
 Key 38;State 'block 4/1000,.*caret 13,'
 State 'history 0/0,'
 # A local pending edit followed by vertical movement must not create a document transaction.
 Send 0x0102 90;State 'block 4/1000,.*active 16, caret 14,.*changed$'
 Key 38;State 'block 4/1000,.*history 0/0,'
 # Undo via explicit document history commits then restores the typed edit.
 Button 11;State 'block 4/1000,.*active 15,.*undo-block$'
 Button ( (NavBase)+6 );State 'block 7/1000,.*caret 0,'
 (Active).SetFocus();Key 40
 Wait-For {$v=Stamp;$v.block -eq 7 -and $v.caret -gt 0} 'Soft-wrapped Down did not stay in block'
 $wrapped=(Stamp).caret
 Key 38;State 'block 7/1000,.*caret 0,'
 FirstBlock
 # Test timed movement while no further pointer messages arrive.
 $first=ActiveBox;$top=$first.Top-12*$scale
 $bottom=(Element 7).Current.BoundingRectangle.Top-12*$scale
 $inside=Client ($first.Left+2) ($first.Top+$first.Height/2)
 $below=Client ($first.Left+2) ($bottom+40*$scale)
 Begin-Drag $inside;$p.Refresh();$dragCpu=$p.TotalProcessorTime.TotalSeconds;$dragClock=[Diagnostics.Stopwatch]::StartNew();Send 0x0200 1 $below
 Wait-For {$v=Stamp;$v.drag -eq 1 -and $v.ticks -ge 6 -and $v.first -gt 0} 'Stationary outside drag did not autoscroll'
 Start-Sleep -Milliseconds 850
 $down=Stamp;if($down.ticks -lt 12){throw 'Stationary drag stopped prematurely'}
 Send 0x0202 0 $below;State 'drag 0/0/'
 $release=Stamp;$dragMs=$dragClock.ElapsedMilliseconds;$p.Refresh();$dragPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$dragCpu)/($dragMs/1000.0)/[Environment]::ProcessorCount*100,5);Frozen $release
 if($release.ticks -lt $down.ticks -or $release.block -le 1){throw 'Drag selection not extended'}
 # Reverse direction from the visible caret near the lower edge. No pointer repetition.
 $inside2=Client ($first.Left+2) ($bottom-40*$scale)
 $above=Client ($active.Left+2) ($top-40*$scale)
 Begin-Drag $inside2;Send 0x0200 1 $above
 Wait-For {$v=Stamp;$v.drag -eq 1 -and $v.ticks -ge 2 -and $v.first -lt $release.first} 'Reverse autoscroll did not move up'
 Wait-For {$v=Stamp;$v.drag -eq 1 -and $v.armed -eq 0 -and $v.first -eq 0 -and $v.offset -eq 0} 'Top edge did not disarm timer'
 $atTop=Stamp;Frozen $atTop
 Send 0x0202 0 $above;State 'drag 0/0/'
 # Capture loss via WM_CANCELMODE.
 FirstBlock;$first=ActiveBox;$inside=Client ($first.Left+2) ($first.Top+$first.Height/2)
 Begin-Drag $inside;Send 0x0200 1 $below
 Wait-For {(Stamp).ticks -ge 3} 'Cancel scenario never started'
 Send 0x001F 0;State 'drag 0/0/'
 $cancel=Stamp;Frozen $cancel
 # Escape cancels the drag instead of closing the window.
 FirstBlock;$first=ActiveBox;$inside=Client ($first.Left+2) ($first.Top+$first.Height/2)
 Begin-Drag $inside;Send 0x0200 1 $below
 Wait-For {(Stamp).ticks -ge 3} 'Escape scenario never started'
 Key 27;State 'drag 0/0/'
 $escape=Stamp;Frozen $escape
 # Actual minimize/restore: native capture and pending tick are revoked.
 FirstBlock;$first=ActiveBox;$inside=Client ($first.Left+2) ($first.Top+$first.Height/2)
 Begin-Drag $inside;Send 0x0200 1 $below
 Wait-For {(Stamp).ticks -ge 3} 'Minimize scenario never started'
 [void][KuiVerticalQA]::ShowWindow($h,6);Wait-For {[KuiVerticalQA]::IsIconic($h)} 'Minimize failed'
 Start-Sleep -Milliseconds 250
 [void][KuiVerticalQA]::ShowWindow($h,9);Wait-For {![KuiVerticalQA]::IsIconic($h)} 'Restore failed'
 State 'drag 0/0/';$restored=Stamp;Frozen $restored
 # Jump to EOF through navigator and ensure no timer spins against the end.
 $nav=NavRow;for($i=0;$i -lt 45;$i++){Wheel -12000 ($nav.Left+5) ($nav.Top+5)}
 State 'visible \d+:1000,'
 Button ((NavBase)+999);State 'block 1000/1000,'
 $end=Stamp;$active=ActiveBox;$insideEnd=Client ($active.Left+2) ($active.Top+$active.Height/2)
 $belowEnd=Client ($active.Left+2) ((Element 7).Current.BoundingRectangle.Top+20*$scale)
 Begin-Drag $insideEnd;Send 0x0200 1 $belowEnd
 Start-Sleep -Milliseconds 180
 Wait-For {$v=Stamp;$v.drag -eq 1 -and $v.armed -eq 0} 'EOF timer did not disarm'
 $eof=Stamp;Frozen $eof
 Send 0x0202 0 $belowEnd;State 'drag 0/0/'
 if((Get-FileHash -LiteralPath $file).Hash -ne $sourceHash){throw 'Navigation unexpectedly modified source file'}
 $p.Refresh();$cpu=$p.TotalProcessorTime.TotalSeconds;$sw=[Diagnostics.Stopwatch]::StartNew();Start-Sleep -Seconds $IdleSeconds;$p.Refresh()
 $out=[ordered]@{launchWindowMs=$launch;blocks=1000;softRowOffset=$wrapped;downTicks=$release.ticks;downMs=$dragMs;downCpuTotalPercent=$dragPercent;downFirstBlock=$release.first;upTicks=$atTop.ticks;cancelTicks=$cancel.ticks;escapeTicks=$escape.ticks;minimizeTicks=$restored.ticks;eofTicks=$eof.ticks;idleSeconds=[math]::Round($sw.Elapsed.TotalSeconds,3);cpuTotalPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$cpu)/$sw.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);stickyX='pass';reverseExtension='pass';hardAndSoftRows='pass';emptyBlock='pass';pendingLocalHistory='pass';stationaryDown='pass';stationaryUp='pass';topStop='pass';releaseStop='pass';captureCancel='pass';escapeCancel='pass';minimizeRestore='pass';eofStop='pass';sourceUnchanged='pass'}
 Send 0x0010 0;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Close failed'}
 [pscustomobject]$out|ConvertTo-Json
}finally{if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}}
