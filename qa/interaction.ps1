param([string]$Exe = (Join-Path $PSScriptRoot '..\dist\gallery.exe'), [int]$IdleSeconds=10)
$ErrorActionPreference='Stop'
if($IdleSeconds -lt 3 -or $IdleSeconds -gt 60){throw 'IdleSeconds must be 3..60'}
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KuiQA {
 [StructLayout(LayoutKind.Sequential)] public struct Point {public int x,y;}
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h,ref Point p);
}
'@
function Wait-Title($p,[string]$suffix) {
    $until=[DateTime]::UtcNow.AddSeconds(4)
    do {
       $p.Refresh()
       if($p.HasExited){throw "Gallery exited prematurely ($($p.ExitCode))"}
       if($p.MainWindowTitle.EndsWith($suffix)){return}
       Start-Sleep -Milliseconds 50
    } while([DateTime]::UtcNow -lt $until)
    throw "Expected title suffix '$suffix', received '$($p.MainWindowTitle)'"
}
function Pack([int]$x,[int]$y){return [IntPtr](([int64]($x -band 65535)) -bor ([int64]($y -band 65535) -shl 16))}
$p=$null
try {
    $clock=[Diagnostics.Stopwatch]::StartNew()
    $p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -PassThru
    Wait-Title $p 'KovaUI / Gallery'
    $launchMs=$clock.ElapsedMilliseconds
    $h=$p.MainWindowHandle
    if($h -eq [IntPtr]::Zero){throw 'Window not available'}
    $scale=[KuiQA]::GetDpiForWindow($h)/96.0
    if($scale -le 0){throw 'DPI not available'}
    function Click([int]$x,[int]$y) {
        if(![KuiQA]::PostMessage($h,0x0202,[IntPtr]::Zero,(Pack ([int]($x*$scale)) ([int]($y*$scale))))){throw 'Post click failed'}
    }
    Click 40 180
    Wait-Title $p 'selected 1 - accent on'
    Click 45 116
    Wait-Title $p 'selected 1 - accent off'
    $pt=[KuiQA+Point]::new()
    $pt.x=[int](40*$scale);$pt.y=[int](180*$scale)
    if(![KuiQA]::ClientToScreen($h,[ref]$pt)){throw 'ClientToScreen failed'}
    if(![KuiQA]::PostMessage($h,0x020A,[IntPtr](([int64](65416)) -shl 16),(Pack $pt.x $pt.y))){throw 'Post wheel failed'}
    Start-Sleep -Milliseconds 250
    Click 40 180
    Wait-Title $p 'selected 2 - accent off'
    if(![KuiQA]::PostMessage($h,0x0100,[IntPtr]40,[IntPtr]::Zero)){throw 'Post down failed'}
    Wait-Title $p 'selected 3 - accent off'
    Start-Sleep -Seconds 1
    $p.Refresh();$cpu0=$p.TotalProcessorTime.TotalSeconds
    $sw=[Diagnostics.Stopwatch]::StartNew()
    Start-Sleep -Seconds $IdleSeconds
    $p.Refresh();$cpu1=$p.TotalProcessorTime.TotalSeconds
    $result=[ordered]@{
      utc=[DateTime]::UtcNow.ToString('o');launchWindowMs=$launchMs;idleSeconds=[math]::Round($sw.Elapsed.TotalSeconds,3);
      cpuTotalPercent=[math]::Round(($cpu1-$cpu0)/$sw.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);
      workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);
      logicalProcessors=[Environment]::ProcessorCount;dpi=[KuiQA]::GetDpiForWindow($h);pointerClick='pass';wheel='pass';toggle='pass';keyboard='pass'
    }
    if(![KuiQA]::PostMessage($h,0x0100,[IntPtr]27,[IntPtr]::Zero)){throw 'Post Esc failed'}
    if(!$p.WaitForExit(4000)||$p.ExitCode -ne 0){throw 'Gallery did not exit normally'}
    $result.close='pass'
    [pscustomobject]$result|ConvertTo-Json
} finally {
    if($p -and !$p.HasExited){
        $p.CloseMainWindow()|Out-Null
        if(!$p.WaitForExit(3000)){$p.Kill()}
    }
}
