param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.2.0\widgets.exe'), [int]$IdleSeconds=10)
$ErrorActionPreference='Stop'
if($IdleSeconds -lt 3 -or $IdleSeconds -gt 60){throw 'IdleSeconds must be 3..60'}
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiWidgetQA {
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int w,int he,uint flags);
}
'@
function Wait-End($p,[string]$suffix) {
 $until=[DateTime]::UtcNow.AddSeconds(4)
 do {
   $p.Refresh()
   if($p.HasExited){throw "Widgets exited prematurely ($($p.ExitCode))"}
   if($p.MainWindowTitle.EndsWith($suffix)){return}
   Start-Sleep -Milliseconds 50
 } while([DateTime]::UtcNow -lt $until)
 throw "Expected title '$suffix', received '$($p.MainWindowTitle)'"
}
function Pack([int]$x,[int]$y){return [IntPtr](([int64]($x -band 65535)) -bor ([int64]($y -band 65535) -shl 16))}
$p=$null
try {
 $clock=[Diagnostics.Stopwatch]::StartNew()
 $p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -PassThru
 Wait-End $p 'KovaUI / Widgets'
 $launchMs=$clock.ElapsedMilliseconds
 $h=$p.MainWindowHandle
 if($h -eq [IntPtr]::Zero){throw 'Window not available'}
 $scale=[KuiWidgetQA]::GetDpiForWindow($h)/96.0
 if($scale -le 0){throw 'DPI not available'}
 function Key([int]$value,[string]$title) {
   if(![KuiWidgetQA]::PostMessage($h,0x0100,[IntPtr]$value,[IntPtr]::Zero)){throw 'Post key failed'}
   Wait-End $p $title
   Start-Sleep -Milliseconds 120
 }
 function Click([int]$x,[int]$y) {
   if(![KuiWidgetQA]::PostMessage($h,0x0202,[IntPtr]::Zero,(Pack ([int]($x*$scale)) ([int]($y*$scale))))){throw 'Post click failed'}
   Start-Sleep -Milliseconds 120
 }
 # Set known physical window size based on current DPI so DIP layout is predictable.
 if(![KuiWidgetQA]::SetWindowPos($h,[IntPtr]::Zero,0,0,[int](760*$scale),[int](560*$scale),0x16)){throw 'Resize failed'}
 Start-Sleep -Milliseconds 300
 Key 9 'count 0, enabled 1, checked 0, light 0, focus 1'
 Key 13 'count 1, enabled 1, checked 0, light 0, focus 1'
 Key 9 'count 1, enabled 1, checked 0, light 0, focus 2'
 Key 32 'count 0, enabled 1, checked 0, light 0, focus 2'
 Key 9 'count 0, enabled 1, checked 0, light 0, focus 3'
 Key 13 'count 0, enabled 0, checked 0, light 0, focus 3'
 Key 9 'count 0, enabled 0, checked 0, light 0, focus 4'
 Key 32 'count 0, enabled 0, checked 1, light 0, focus 4'
 Key 9 'count 0, enabled 0, checked 1, light 0, focus 5'
 Key 13 'count 0, enabled 0, checked 1, light 1, focus 5'
 Key 9 'count 0, enabled 0, checked 1, light 1, focus 2'
 Click 40 140
 Wait-End $p 'count 0, enabled 0, checked 1, light 1, focus 2'
 Click 40 200
 Wait-End $p 'count 0, enabled 1, checked 1, light 1, focus 3'
 if(![KuiWidgetQA]::SetWindowPos($h,[IntPtr]::Zero,0,0,[int](840*$scale),[int](620*$scale),0x16)){throw 'Second resize failed'}
 Start-Sleep -Milliseconds 300
 Click 40 140
 Wait-End $p 'count 1, enabled 1, checked 1, light 1, focus 1'
 Start-Sleep -Seconds 1
 $p.Refresh();$cpu0=$p.TotalProcessorTime.TotalSeconds
 $sw=[Diagnostics.Stopwatch]::StartNew()
 Start-Sleep -Seconds $IdleSeconds
 $p.Refresh();$cpu1=$p.TotalProcessorTime.TotalSeconds
 $result=[ordered]@{
   utc=[DateTime]::UtcNow.ToString('o');launchWindowMs=$launchMs;idleSeconds=[math]::Round($sw.Elapsed.TotalSeconds,3)
   cpuTotalPercent=[math]::Round(($cpu1-$cpu0)/$sw.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5)
   workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3)
   logicalProcessors=[Environment]::ProcessorCount;dpi=[KuiWidgetQA]::GetDpiForWindow($h)
   keyboard='pass';focusWrapAndDisabledSkip='pass';counterAndReset='pass';toggle='pass';checkbox='pass';theme='pass';disabledClick='pass';resizeAndClick='pass'
 }
 if(![KuiWidgetQA]::PostMessage($h,0x0100,[IntPtr]27,[IntPtr]::Zero)){throw 'Post Esc failed'}
 if(!$p.WaitForExit(4000)||$p.ExitCode -ne 0){throw 'Widgets failed normal close'}
 $result.close='pass'
 [pscustomobject]$result|ConvertTo-Json
}finally{
 if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(3000)){$p.Kill()}}
}
