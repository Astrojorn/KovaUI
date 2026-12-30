param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.5.0\windows.exe'))
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class KuiWindowQA {
 public delegate bool EnumProc(IntPtr h, IntPtr data);
 [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc proc, IntPtr data);
 [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h,out uint pid);
 [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowText(IntPtr h,StringBuilder text,int cap);
 [DllImport("user32.dll")] public static extern bool IsWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h,uint msg,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern IntPtr GetMenu(IntPtr h);
 [DllImport("user32.dll")] public static extern IntPtr GetSubMenu(IntPtr h,int idx);
 [DllImport("user32.dll")] public static extern uint GetMenuItemID(IntPtr h,int idx);
 public static string Title(IntPtr h){var b=new StringBuilder(256); GetWindowText(h,b,b.Capacity); return b.ToString();}
 public static IntPtr Find(uint pid,string title){IntPtr found=IntPtr.Zero; EnumWindows((h,l)=>{uint id;GetWindowThreadProcessId(h,out id); if(id==pid&&Title(h).StartsWith(title)){found=h;return false;}return true;},IntPtr.Zero);return found;}
}
'@
function Wait-For([scriptblock]$Predicate,[string]$Message) {
 $deadline=[DateTime]::UtcNow.AddSeconds(10)
 do {
  if($p.HasExited){throw "Process exited $($p.ExitCode): $Message"}
  if(& $Predicate){return}
  Start-Sleep -Milliseconds 80
 }while([DateTime]::UtcNow -lt $deadline)
 throw $Message
}
function Title-Is([IntPtr]$h,[string]$suffix) {
 Wait-For { [KuiWindowQA]::Title($h).EndsWith($suffix) } "Expected '$suffix', got '$([KuiWindowQA]::Title($h))'"
}
function Window([string]$prefix) {
 Wait-For { [KuiWindowQA]::Find([uint32]$p.Id,$prefix) -ne [IntPtr]::Zero } "Window not found: $prefix"
 return [KuiWindowQA]::Find([uint32]$p.Id,$prefix)
}
function Element([IntPtr]$h,[string]$id) {
 $r=[System.Windows.Automation.AutomationElement]::FromHandle($h)
 $cond=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::AutomationIdProperty,$id)
 $e=$r.FindFirst([System.Windows.Automation.TreeScope]::Descendants,$cond)
 if(!$e){throw "UIA element not found: $id"}
 return $e
}
function Menu([IntPtr]$h,[int]$group,[uint32]$id){
 $bar=[KuiWindowQA]::GetMenu($h)
 if($bar -eq [IntPtr]::Zero){throw 'Missing native menu'}
 $pop=[KuiWindowQA]::GetSubMenu($bar,$group)
 if($pop -eq [IntPtr]::Zero -or [KuiWindowQA]::GetMenuItemID($pop,0) -ne $id){throw "Incorrect native menu ID $id"}
 if(![KuiWindowQA]::PostMessage($h,0x0111,[IntPtr]$id,[IntPtr]::Zero)){throw 'Cannot post menu command'}
}
$p=$null
try {
 $clock=[Diagnostics.Stopwatch]::StartNew()
 $p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -PassThru
 $a=Window 'KovaUI / Primary';$b=Window 'KovaUI / Secondary'
 Title-Is $a 'count 0, checked 0, focus 0'
 Title-Is $b 'count 0, checked 0, focus 0'
 $launch=$clock.ElapsedMilliseconds
 $button=Element $a 'kui-1'
 if($button.Current.Name -ne 'Increment / 0' -or $button.Current.FrameworkId -ne 'KovaUI' -or $button.Current.ControlType.ProgrammaticName -ne 'ControlType.Button' -or $button.Current.BoundingRectangle.Width -le 0){throw 'Invalid UIA button semantics'}
 $invoke=$button.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern)
 $invoke.Invoke()
 Title-Is $a 'count 1, checked 0, focus 1'
 Title-Is $b 'count 0, checked 0, focus 0'
 $cb=Element $b 'kui-2';$toggle=$cb.GetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern)
 if($toggle.Current.ToggleState -ne [System.Windows.Automation.ToggleState]::Off){throw 'Initial toggle not off'}
 $toggle.Toggle()
 Title-Is $b 'count 0, checked 1, focus 2'
 if($toggle.Current.ToggleState -ne [System.Windows.Automation.ToggleState]::On){throw 'Toggle did not become on'}
 $disabled=Element $a 'kui-3'
 if($disabled.Current.IsEnabled){throw 'Disabled element reports enabled'}
 $rejected=$false
 try {$disabled.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()}catch{$rejected=$true}
 if(!$rejected){throw 'Disabled invocation should fail'}
 Title-Is $a 'count 1, checked 0, focus 1'
 $focus=Element $a 'kui-2';$focus.SetFocus()
 Title-Is $a 'count 1, checked 0, focus 2'
 Menu $a 1 101
 Title-Is $a 'count 2, checked 0, focus 2'
 Menu $b 1 101
 Title-Is $b 'count 1, checked 1, focus 2'
 Menu $b 0 102
 Wait-For { ![KuiWindowQA]::IsWindow($b) } 'Second window did not close'
 Title-Is $a 'count 2, checked 0, focus 2'
 $oldRejected=$false
 try {$toggle.Toggle()}catch{$oldRejected=$true}
 if(!$oldRejected){throw 'Closed-window provider remained actionable'}
 Menu $a 0 103
 $c=Window 'KovaUI / Secondary'
 Title-Is $c 'count 0, checked 0, focus 0'
 $new=Element $c 'kui-1';$new.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
 Title-Is $c 'count 1, checked 0, focus 1'
 Title-Is $a 'count 2, checked 0, focus 2'
 Start-Sleep -Seconds 1
 $p.Refresh();$start=$p.TotalProcessorTime.TotalSeconds
 $sw=[Diagnostics.Stopwatch]::StartNew();Start-Sleep -Seconds 10;$p.Refresh()
 $result=[ordered]@{launchBothMs=$launch;idleSeconds=[math]::Round($sw.Elapsed.TotalSeconds,3);cpuTotalPercent=[math]::Round(($p.TotalProcessorTime.TotalSeconds-$start)/$sw.Elapsed.TotalSeconds/[Environment]::ProcessorCount*100,5);workingSetMiB=[math]::Round($p.WorkingSet64/1MB,3);privateCommitMiB=[math]::Round($p.PrivateMemorySize64/1MB,3);providerTree='pass';invoke='pass';toggle='pass';disabled='pass';focus='pass';nativeMenu='pass';independentState='pass';closeReopen='pass';staleProvider='pass'}
 [KuiWindowQA]::PostMessage($a,0x0010,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null
 Wait-For { ![KuiWindowQA]::IsWindow($a) } 'Primary did not close'
 Title-Is $c 'count 1, checked 0, focus 1'
 [KuiWindowQA]::PostMessage($c,0x0010,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null
 if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Final close failed'}
 $result.finalClose='pass'
 [pscustomobject]$result|ConvertTo-Json
}finally {
 if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(1000)){$p.Kill()}}
}
