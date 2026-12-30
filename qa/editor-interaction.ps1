param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.3.0\editor.exe'), [int]$IdleSeconds=10)
$ErrorActionPreference='Stop'
if($IdleSeconds -lt 3 -or $IdleSeconds -gt 60){throw 'IdleSeconds must be 3..60'}
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiEditorQA {
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int w,int he,uint flags);
}
'@
function Wait-End($p,[string]$suffix) {
 $until=[DateTime]::UtcNow.AddSeconds(4)
 do {
  $p.Refresh()
  if($p.HasExited){throw "Editor exited prematurely ($($p.ExitCode))"}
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
 Wait-End $p 'bytes 0, caret 0, select 0:0, undo 0, redo 0, focus 1'
 $launchMs=$clock.ElapsedMilliseconds
 $h=$p.MainWindowHandle
 if($h -eq [IntPtr]::Zero){throw 'Window not available'}
 $scale=[KuiEditorQA]::GetDpiForWindow($h)/96.0
 if($scale -le 0){throw 'DPI not available'}
 function Send([uint32]$message,[int]$value,[string]$title) {
   if(![KuiEditorQA]::PostMessage($h,$message,[IntPtr]$value,[IntPtr]::Zero)){throw 'Post message failed'}
   if($title){Wait-End $p $title}
 }
 function Click([int]$x,[int]$y,[string]$title) {
   if(![KuiEditorQA]::PostMessage($h,0x0202,[IntPtr]::Zero,(Pack ([int]($x*$scale)) ([int]($y*$scale))))){throw 'Post click failed'}
   Wait-End $p $title
   Start-Sleep -Milliseconds 100
 }
 if(![KuiEditorQA]::SetWindowPos($h,[IntPtr]::Zero,0,0,[int](760*$scale),[int](480*$scale),0x16)){throw 'Resize failed'}
 Start-Sleep -Milliseconds 250
 Send 0x0102 65 'bytes 1, caret 1, select 1:1, undo 1, redo 0, focus 1'
 Send 0x0102 101 'bytes 2, caret 2, select 2:2, undo 1, redo 0, focus 1'
 Send 0x0102 769 'bytes 4, caret 4, select 4:4, undo 1, redo 0, focus 1'
 Send 0x0102 0xD83D ''
 Send 0x0102 0xDE00 'bytes 8, caret 8, select 8:8, undo 1, redo 0, focus 1'
 Send 0x0100 37 'bytes 8, caret 4, select 4:4, undo 1, redo 0, focus 1'
 Send 0x0100 8 'bytes 5, caret 1, select 1:1, undo 1, redo 0, focus 1'
 Send 0x0100 46 'bytes 1, caret 1, select 1:1, undo 1, redo 0, focus 1'
 Send 0x0100 36 'bytes 1, caret 0, select 0:0, undo 1, redo 0, focus 1'
 Send 0x0100 46 'bytes 0, caret 0, select 0:0, undo 1, redo 0, focus 1'
 Click 40 190 'bytes 1, caret 0, select 0:0, undo 1, redo 1, focus 2'
 Click 240 190 'bytes 0, caret 0, select 0:0, undo 1, redo 0, focus 3'
 Click 45 124 'bytes 0, caret 0, select 0:0, undo 1, redo 0, focus 1'
 Send 0x0102 88 'bytes 1, caret 1, select 1:1, undo 1, redo 0, focus 1'
 Send 0x0102 89 'bytes 2, caret 2, select 2:2, undo 1, redo 0, focus 1'
 Send 0x0102 90 'bytes 3, caret 3, select 3:3, undo 1, redo 0, focus 1'
 Click 410 190 'bytes 3, caret 3, select 0:3, undo 1, redo 0, focus 4'
 Click 650 190 'bytes 0, caret 0, select 0:0, undo 1, redo 0, focus 5'
 Click 45 124 'bytes 0, caret 0, select 0:0, undo 1, redo 0, focus 1'
 Send 0x0102 0x0041 'bytes 1, caret 1, select 1:1, undo 1, redo 0, focus 1'
 Send 0x0102 0x0042 'bytes 2, caret 2, select 2:2, undo 1, redo 0, focus 1'
 Click 36 124 'bytes 2, caret 0, select 0:0, undo 1, redo 0, focus 1'
 Send 0x0100 35 'bytes 2, caret 2, select 2:2, undo 1, redo 0, focus 1'
 Start-Sleep -Seconds 1
 $p.Refresh();$cpu0=$p.TotalProcessorTime.TotalSeconds
 $sw=[Diagnostics.Stopwatch]::StartNew();Start-Sleep -Seconds $IdleSeconds
 $p.Refresh();$cpu1=$p.TotalProcessorTime.TotalSeconds
 $result=[ordered]@{
   utc=[DateTime]::UtcNow.ToString('o');launchWindowMs=$launchMs;idleSeconds=[math]::Round($sw.Elapsed.TotalSeconds,3)
   cpuTotalPercent=[math]::Round(($cpu1-$cpu0)/$sw.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5)
   workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3)
   logicalProcessors=[Environment]::ProcessorCount;dpi=[KuiEditorQA]::GetDpiForWindow($h)
   unicodeWMChar='pass';surrogatePair='pass';graphemeNavigation='pass';backspaceDelete='pass';undoRedo='pass';selectClear='pass';directWriteClickHit='pass';resize='pass'
 }
 if(![KuiEditorQA]::PostMessage($h,0x0100,[IntPtr]27,[IntPtr]::Zero)){throw 'Post Esc failed'}
 if(!$p.WaitForExit(4000)||$p.ExitCode -ne 0){throw 'Editor failed normal exit'}
 $result.close='pass'
 [pscustomobject]$result|ConvertTo-Json
}finally{
 if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(3000)){$p.Kill()}}
}
