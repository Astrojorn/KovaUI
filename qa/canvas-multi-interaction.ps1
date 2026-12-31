param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.36.0\canvas.exe'),[int]$IdleSeconds=3)
$ErrorActionPreference='Stop'
if($IdleSeconds -lt 3 -or $IdleSeconds -gt 60){throw 'IdleSeconds must be 3..60'}
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class KuiMultiCanvasQA {
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int w,int he,uint flags);
}
"@
function Wait-State([string]$pattern){
 $deadline=[DateTime]::UtcNow.AddSeconds(5)
 do{$p.Refresh();if($p.HasExited){throw "Canvas exited ($($p.ExitCode))"};if($p.MainWindowTitle -match $pattern){return};Start-Sleep -Milliseconds 20}while([DateTime]::UtcNow -lt $deadline)
 throw "Expected '$pattern'; actual '$($p.MainWindowTitle)'"
}
function Pack([int]$x,[int]$y){return [IntPtr](([int64]($x -band 65535)) -bor ([int64]($y -band 65535) -shl 16))}
function Msg([uint32]$message,[int]$value,[IntPtr]$point){if(![KuiMultiCanvasQA]::PostMessage($h,$message,[IntPtr]$value,$point)){throw 'Post failed'}}
function Pointer([uint32]$message,[int]$x,[int]$y,[int]$buttons){Msg $message $buttons (Pack ([int]($x*$scale)) ([int]($y*$scale)))}
function Key([int]$value){Msg 0x0100 $value ([IntPtr]::Zero)}
$p=$null
try{
 $p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -PassThru
 Wait-State 'selected 0, card1 0:0 160x100,.*images \d+$'
 $h=$p.MainWindowHandle;$scale=[KuiMultiCanvasQA]::GetDpiForWindow($h)/96.0
 if(!$h -or $scale -le 0){throw 'Canvas HWND/DPI unavailable'}
 if(![KuiMultiCanvasQA]::SetWindowPos($h,[IntPtr]::Zero,0,0,[int](850*$scale),[int](580*$scale),0x16)){throw 'Resize failed'}
 Start-Sleep -Milliseconds 250
 Key 77;Wait-State 'multi 0, first 0, last 0, marquee 0$'
 # Reverse drag from blank gap to top-left, first two cards. The report is
 # generated after presentation, so marquee=1 witnesses a real GPU draw.
 Pointer 0x0201 380 202 1;Pointer 0x0200 35 105 1
 Wait-State 'selected 0, card1 0:0 160x100,.*multi 0, first 0, last 0, marquee 1$'
 Pointer 0x0202 35 105 0
 Wait-State 'selected 2, card1 0:0 160x100,.*multi 2, first 1, last 2, marquee 0$'
 Pointer 0x0201 380 202 1;Pointer 0x0200 35 105 1
 Wait-State 'selected 2, card1 0:0 160x100,.*multi 2, first 1, last 2, marquee 1$'
 Msg 0x001F 0 ([IntPtr]::Zero)
 Wait-State 'selected 2, card1 0:0 160x100,.*multi 2, first 1, last 2, marquee 0$'
 # Moving over a selected card explicitly drags the group. Selection-only
 # gestures above never changed card1 bounds.
 Pointer 0x0201 50 116 1;Pointer 0x0200 90 146 1
 Wait-State 'selected 1, card1 40:30 160x100,.*multi 2, first 1, last 2, marquee 0$'
 Pointer 0x0202 90 146 0
 Wait-State 'selected 1, card1 40:30 160x100,.*multi 2, first 1, last 2, marquee 0$'
 Start-Sleep -Milliseconds 150
 $p.Refresh();$cpu0=$p.TotalProcessorTime.TotalSeconds;$sw=[Diagnostics.Stopwatch]::StartNew();Start-Sleep -Seconds $IdleSeconds;$p.Refresh();$cpu1=$p.TotalProcessorTime.TotalSeconds
 $sample=[ordered]@{utc=[DateTime]::UtcNow.ToString('o');idleSeconds=[math]::Round($sw.Elapsed.TotalSeconds,3);cpuTotalPercent=[math]::Round(($cpu1-$cpu0)/$sw.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);cards=10000;selectionCount=2;marquee='pass';selectionOnly='pass';stableOrder='pass';cancel='pass';groupDrag='pass'}
 Pointer 0x0201 30 100 1;Pointer 0x0202 30 100 0
 Wait-State 'selected 0, card1 40:30 160x100,.*multi 0, first 0, last 0, marquee 0$'
 Key 77;Wait-State 'selected 0, card1 40:30 160x100,.*images \d+$'
 $sample.clear='pass';$sample.optOut='pass'
 Key 27;if(!$p.WaitForExit(4000) -or $p.ExitCode -ne 0){throw 'Canvas close failed'}
 $sample.close='pass';[pscustomobject]$sample|ConvertTo-Json
}finally{if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(3000)){$p.Kill()}}}
