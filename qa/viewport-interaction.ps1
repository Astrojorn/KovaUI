param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.17.0\document.exe'),[int]$IdleSeconds=5)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes,WindowsBase
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiViewportQA {
 [StructLayout(LayoutKind.Sequential)] public struct POINT {public int X,Y;}
 [StructLayout(LayoutKind.Sequential)] public struct RECT {public int L,T,R,B;}
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern bool ScreenToClient(IntPtr h,ref POINT p);
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h,out RECT r);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr a,int x,int y,int w,int hgt,uint flags);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
}
'@
function Wait-For([scriptblock]$Pred,[string]$Message){
 $deadline=[DateTime]::UtcNow.AddSeconds(12)
 do{$p.Refresh();if($p.HasExited){throw "Unexpected exit $($p.ExitCode): $Message"};if(& $Pred){return};Start-Sleep -Milliseconds 45}while([DateTime]::UtcNow -lt $deadline)
 throw "$Message; title=$($p.MainWindowTitle)"
}
function State($re){Wait-For {$p.MainWindowTitle -match $re} "Expected $re"}
function Root{return [System.Windows.Automation.AutomationElement]::FromHandle($h)}
function Active{
 $c=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::NameProperty,'Active block')
 return (Root).FindFirst([System.Windows.Automation.TreeScope]::Descendants,$c)
}
function Element($id){
 $c=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::AutomationIdProperty,('kui-'+$id))
 return (Root).FindFirst([System.Windows.Automation.TreeScope]::Descendants,$c)
}
function Pattern{return (Active).GetCurrentPattern([System.Windows.Automation.TextPattern]::Pattern)}
function Text{return (Pattern).DocumentRange.GetText(-1)}
function Button($id){(Element $id).GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()}
function Send([uint32]$msg,[int64]$v,[IntPtr]$l=[IntPtr]::Zero){if(![KuiViewportQA]::PostMessage($h,$msg,[IntPtr]$v,$l)){throw 'Post failed'}}
function Packed([int]$x,[int]$y){return [IntPtr](([int64]($x -band 65535)) -bor ([int64]($y -band 65535) -shl 16))}
function Client([double]$x,[double]$y){
 $pt=New-Object KuiViewportQA+POINT;$pt.X=[int]$x;$pt.Y=[int]$y
 if(![KuiViewportQA]::ScreenToClient($h,[ref]$pt)){throw 'ScreenToClient failed'}
 return Packed $pt.X $pt.Y
}
function Wheel([int]$delta,[double]$x,[double]$y){Send 0x020A ([int64](($delta -band 65535) -shl 16)) (Packed ([int]$x) ([int]$y))}
function View{
 $p.Refresh()
 if($p.MainWindowTitle -notmatch 'viewport (\d+):(\d+)/(\d+), offset (\d+), measured (\d+), cached (\d+)'){throw 'Missing viewport counters'}
 return [pscustomobject]@{first=[int]$Matches[1];end=[int]$Matches[2];total=[int]$Matches[3];offset=[int]$Matches[4];measured=[int]$Matches[5];cached=[int]$Matches[6]}
}
function NavBase{$p.Refresh();if($p.MainWindowTitle -match 'block (\d+)/\d+,.*id (\d+),'){return [int]$Matches[2]-2048-([int]$Matches[1]-1)};throw 'Nav ID missing'}
function Rects($r){return @($r.GetBoundingRectangles())}
function Assert-Clip($rects,$box){foreach($r in $rects){if($r.Left -lt $box.Left-1 -or $r.Right -gt $box.Right+1 -or $r.Top -lt $box.Top-1 -or $r.Bottom -gt $box.Bottom+1){throw "UIA range outside rendered clip: $r vs $box"}}}
$dir=Join-Path (Split-Path -Parent (Resolve-Path -LiteralPath $Exe).Path) 'qa-viewport'
New-Item -ItemType Directory -Force -Path $dir|Out-Null
$file=Join-Path $dir (([Guid]::NewGuid().ToString('N'))+'.kuidoc')
$long=(('row of wrapped preview text '+[char]10)*130)+'TAIL'
$blocks=New-Object 'System.Collections.Generic.List[string]'
$blocks.Add('Alpha');$blocks.Add('Beta');$blocks.Add('Gamma');$blocks.Add($long)
for($i=4;$i -lt 1000;$i++){$blocks.Add("Block $i - native viewport sample")}
$sb=New-Object Text.StringBuilder
[void]$sb.Append("KUIDOC1"+[char]10+"1000"+[char]10)
foreach($b in $blocks){$n=[Text.Encoding]::UTF8.GetByteCount($b);[void]$sb.Append("$n"+[char]10+$b+[char]10+"1"+[char]10+"$n"+[char]10+"0"+[char]10)}
[IO.File]::WriteAllText($file,$sb.ToString())
$p=$null
try{
 $timer=[Diagnostics.Stopwatch]::StartNew();$p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -ArgumentList ('--file "'+$file+'"') -PassThru
 Wait-For {$p.MainWindowHandle -ne [IntPtr]::Zero -and $p.MainWindowTitle -match 'block 1/1000.*loaded$'} 'Window missing'
 $h=$p.MainWindowHandle;$launch=$timer.ElapsedMilliseconds;$scale=[KuiViewportQA]::GetDpiForWindow($h)/96.0
 $initial=View;if($initial.end -lt 4 -or $initial.end -gt 80 -or $initial.cached -gt 12){throw "Initial lazy layout invalid: $($initial|ConvertTo-Json -Compress)"}
 if((Text) -cne 'Alpha'){throw 'Initial text mismatch'}
 $old=(Pattern).DocumentRange;$first=(Active).Current.BoundingRectangle
 $y2=$first.Top+$first.Height+24*$scale+$first.Height/2
 $start=Client ($first.Left+1) ($first.Top+$first.Height/2)
 $finish=Client ($first.Right-3) $y2
 Send 0x0201 1 $start;State 'block 1/1000,.*caret 0,'
 Send 0x0200 1 $finish;State 'block 2/1000,.*select 1:0-2:4,.*cross-selection$'
 Send 0x0202 0 $finish;State 'block 2/1000,.*select 1:0-2:4,.*cross-selection$'
 if((Pattern).GetSelection()[0].GetText(-1) -cne 'Beta'){throw 'Cross-block projected range mismatch'}
 $stale=$false;try{$old.Select()}catch{$stale=$true};if(!$stale){throw 'Old active range still valid'}
 Send 0x0102 81;State 'block 1/999,.*active 1,.*range-edited$';if((Text) -cne 'Q'){throw 'Cross-block pointer replacement failed'}
 Button 11;State 'block 1/1000,.*undo-block$';if((Text) -cne 'Alpha'){throw 'Undo failed'}
 $base=NavBase;Button ($base+3);State 'block 4/1000,'
 $longPattern=Pattern
 $begin=$longPattern.DocumentRange.Clone()
 $begin.MoveEndpointByRange([System.Windows.Automation.Text.TextPatternRangeEndpoint]::End,$begin,[System.Windows.Automation.Text.TextPatternRangeEndpoint]::Start)
 $begin.Select();State 'block 4/1000,.*caret 0,'
 $tail=$longPattern.DocumentRange.FindText('TAIL',$false,$false)
 if(!$tail -or (Rects $tail).Count -ne 0){throw 'Offscreen tail unexpectedly visible'}
 $longBox=(Active).Current.BoundingRectangle
 $visibleBefore=$longPattern.GetVisibleRanges();if(!$visibleBefore.Count -or $visibleBefore[0].GetText(-1).Length -ge $long.Length){throw 'Long block not clipped'}
 $tail.ScrollIntoView($false)
 Wait-For {(Rects $tail).Count -gt 0} 'UIA scroll did not bring tail into view'
 $tailBox=(Active).Current.BoundingRectangle;Assert-Clip (Rects $tail) $tailBox
 $afterScroll=View;if($afterScroll.offset -le 0 -or $afterScroll.first -ne 3){throw 'Viewport did not scroll within long block'}
 # Manual scroll keeps the caret independent; keyboard brings it back.
 (Active).SetFocus();Wheel -1200 ($tailBox.Left+10) ($tailBox.Top+10)
 Wait-For {(View).first -gt 3} 'Wheel did not pass long block'
 if((Active) -ne $null){throw 'Offscreen active block published'}
 State 'block 4/1000,.*caret 0,'
 Send 0x0100 39;State 'block 4/1000,.*caret 1,'
 Wait-For {(Active) -ne $null -and (View).first -le 3} 'Keyboard did not reveal offscreen caret'
 $box=(Active).Current.BoundingRectangle
 $beforeWidth=$box.Width
 $win=New-Object KuiViewportQA+RECT;[void][KuiViewportQA]::GetWindowRect($h,[ref]$win)
 if(![KuiViewportQA]::SetWindowPos($h,[IntPtr]::Zero,0,0,([math]::Max(620,$win.R-$win.L-260)),$win.B-$win.T,0x16)){throw 'Resize failed'}
 Wait-For {(Active).Current.BoundingRectangle.Width -lt $beforeWidth-80} 'Viewport did not reflow'
 $resized=View;if($resized.cached -gt 15){throw 'Width invalidation failed'}
 $base=NavBase
 $navigator=(Element ($base+2)).Current.BoundingRectangle
 for($i=0;$i -lt 40;$i++){Wheel -12000 ($navigator.Left+5) ($navigator.Top+5)}
 State 'visible \d+:1000,'
 Button ($base+999);State 'block 1000/1000,'
 $end=View;if($end.end -ne 1000 -or ($end.end-$end.first) -gt 80 -or $end.cached -gt 100){throw 'Jump to end not bounded'}
 if((Text) -cne 'Block 999 - native viewport sample'){throw 'Wrong final block'}
 $count=(Root).FindAll([System.Windows.Automation.TreeScope]::Descendants,[System.Windows.Automation.Condition]::TrueCondition).Count
 $p.Refresh();$cpu=$p.TotalProcessorTime.TotalSeconds;$sw=[Diagnostics.Stopwatch]::StartNew();Start-Sleep -Seconds $IdleSeconds;$p.Refresh()
 $out=[ordered]@{launchWindowMs=$launch;blocks=1000;initialVisible=($initial.end-$initial.first);initialCached=$initial.cached;initialMeasurements=$initial.measured;endVisible=($end.end-$end.first);endCached=$end.cached;uiaDescendants=$count;longBlockBytes=$long.Length;longScrollOffset=$afterScroll.offset;initialWidthPx=[math]::Round($beforeWidth,1);resizedWidthPx=[math]::Round((Active).Current.BoundingRectangle.Width,1);idleSeconds=[math]::Round($sw.Elapsed.TotalSeconds,3);cpuTotalPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$cpu)/$sw.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);pointerDrag='pass';rangeReplacementUndo='pass';staleRange='pass';clippedUIA='pass';scrollIntoView='pass';offscreenFocusRecovery='pass';resize='pass';jumpToEnd='pass'}
 Send 0x0010 0;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Close failed'}
 [pscustomobject]$out|ConvertTo-Json
}finally{if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}}
