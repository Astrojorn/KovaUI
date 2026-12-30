param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.4.0\canvas.exe'),[int]$IdleSeconds=10)
$ErrorActionPreference='Stop'
if($IdleSeconds -lt 3 -or $IdleSeconds -gt 60){throw 'IdleSeconds must be 3..60'}
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiCanvasQA {
 [StructLayout(LayoutKind.Sequential)] public struct Point {public int x,y;}
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h,ref Point p);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int w,int he,uint flags);
}
'@
function Wait-State($p,[string]$pattern) {
 $until=[DateTime]::UtcNow.AddSeconds(5)
 do {
   $p.Refresh()
   if($p.HasExited){throw "Canvas exited prematurely ($($p.ExitCode))"}
   if($p.MainWindowTitle -match $pattern){return $p.MainWindowTitle}
   Start-Sleep -Milliseconds 10
 } while([DateTime]::UtcNow -lt $until)
 throw "Expected title matching '$pattern', received '$($p.MainWindowTitle)'"
}
function Pack([int]$x,[int]$y){return [IntPtr](([int64]($x -band 65535)) -bor ([int64]($y -band 65535) -shl 16))}
$p=$null
try {
 $clock=[Diagnostics.Stopwatch]::StartNew()
 $p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -PassThru
 $initial=Wait-State $p 'selected 0, card1 0:0 160x100, zoom 100, pan 0:0, visible \d+, images \d+$'
 $launchMs=$clock.ElapsedMilliseconds
 $h=$p.MainWindowHandle
 if($h -eq [IntPtr]::Zero){throw 'Window not available'}
 $scale=[KuiCanvasQA]::GetDpiForWindow($h)/96.0
 if($scale -le 0){throw 'DPI not available'}
 function Pointer([uint32]$msg,[int]$x,[int]$y,[int]$buttons){
   if(![KuiCanvasQA]::PostMessage($h,$msg,[IntPtr]$buttons,(Pack ([int]($x*$scale)) ([int]($y*$scale))))){throw 'Post pointer failed'}
 }
 function Key([int]$value){if(![KuiCanvasQA]::PostMessage($h,0x0100,[IntPtr]$value,[IntPtr]::Zero)){throw 'Post key failed'}}
 if(![KuiCanvasQA]::SetWindowPos($h,[IntPtr]::Zero,0,0,[int](850*$scale),[int](580*$scale),0x16)){throw 'Resize failed'}
 Start-Sleep -Milliseconds 200
 Pointer 0x0201 50 116 1
 [void](Wait-State $p 'selected 1, card1 0:0 160x100')
 Pointer 0x0200 90 146 1
 [void](Wait-State $p 'selected 1, card1 40:30 160x100')
 Pointer 0x0202 90 146 0
 Start-Sleep -Milliseconds 100
 Pointer 0x0201 220 218 1
 Start-Sleep -Milliseconds 100
 Pointer 0x0200 250 238 1
 [void](Wait-State $p 'selected 1, card1 40:30 190x120')
 Pointer 0x0202 250 238 0
 Start-Sleep -Milliseconds 100
 Pointer 0x0207 400 280 16
 Start-Sleep -Milliseconds 100
 Pointer 0x0200 430 320 16
 [void](Wait-State $p 'zoom 100, pan 30:40')
 Pointer 0x0208 430 320 0
 $pt=[KuiCanvasQA+Point]::new();$pt.x=[int](100*$scale);$pt.y=[int](160*$scale)
 if(![KuiCanvasQA]::ClientToScreen($h,[ref]$pt)){throw 'ClientToScreen failed'}
 if(![KuiCanvasQA]::PostMessage($h,0x020A,[IntPtr](([int64]120)-shl 16),(Pack $pt.x $pt.y))){throw 'Post wheel failed'}
 [void](Wait-State $p 'zoom 112, pan')
 Key 36
 [void](Wait-State $p 'card1 40:30 190x120, zoom 100, pan 0:0')
 Pointer 0x0207 400 280 16
 Start-Sleep -Milliseconds 100
 $times=@()
 for($i=1;$i -le 20;$i++){
   $t=[Diagnostics.Stopwatch]::StartNew()
   Pointer 0x0200 (400+2*$i) 280 16
   [void](Wait-State $p "zoom 100, pan $($i*2):0,")
   $times+=$t.Elapsed.TotalMilliseconds
 }
 Pointer 0x0208 440 280 0
 Key 36
 $final=Wait-State $p 'zoom 100, pan 0:0, visible \d+, images \d+$'
 if($final -notmatch 'visible (\d+), images (\d+)$'){throw 'Missing render stats'}
 $visible=[int]$Matches[1];$images=[int]$Matches[2]
 if($visible -lt 1 -or $visible -ge 10000 -or $images -lt 1 -or $images -gt $visible){throw 'Culling or bitmap draw stats invalid'}
 Start-Sleep -Seconds 1
 $p.Refresh();$cpu0=$p.TotalProcessorTime.TotalSeconds
 $sw=[Diagnostics.Stopwatch]::StartNew();Start-Sleep -Seconds $IdleSeconds
 $p.Refresh();$cpu1=$p.TotalProcessorTime.TotalSeconds
 $sorted=@($times|Sort-Object)
 $result=[ordered]@{
   utc=[DateTime]::UtcNow.ToString('o');launchFirstReportMs=$launchMs;idleSeconds=[math]::Round($sw.Elapsed.TotalSeconds,3)
   cpuTotalPercent=[math]::Round(($cpu1-$cpu0)/$sw.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5)
   workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3)
   logicalProcessors=[Environment]::ProcessorCount;dpi=[KuiCanvasQA]::GetDpiForWindow($h);totalCards=10000;visibleCards=$visible;imageDraws=$images
   panEvents=$times.Count;panTitleDetectionMedianMs=[math]::Round(($sorted[9]+$sorted[10])/2,2);panTitleDetectionMaxMs=[math]::Round($sorted[-1],2)
   selection='pass';drag='pass';resize='pass';pan='pass';zoom='pass';home='pass';culling='pass';imageDraw='pass'
 }
 Key 27
 if(!$p.WaitForExit(4000)||$p.ExitCode -ne 0){throw 'Canvas failed normal exit'}
 $result.close='pass'
 [pscustomobject]$result|ConvertTo-Json
}finally{
 if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(3000)){$p.Kill()}}
}
