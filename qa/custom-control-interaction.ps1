param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.36.0\widgets.exe'))
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class KuiCustomQA {
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
}
"@
function Wait-For([scriptblock]$Pred,[string]$Message){
 $deadline=[DateTime]::UtcNow.AddSeconds(5)
 do{
  $p.Refresh();if($p.HasExited){throw "Unexpected exit $($p.ExitCode): $Message"}
  if(& $Pred){return}
  Start-Sleep -Milliseconds 50
 }while([DateTime]::UtcNow -lt $deadline)
 throw "$Message; title=$($p.MainWindowTitle)"
}
function Element([int]$id){
 $root=[System.Windows.Automation.AutomationElement]::FromHandle($h)
 $cond=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::AutomationIdProperty,"kui-$id")
 return $root.FindFirst([System.Windows.Automation.TreeScope]::Descendants,$cond)
}
function Assert([bool]$ok,[string]$message){if(!$ok){throw $message}}
$p=$null
try {
 $p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -PassThru
 Wait-For {$p.MainWindowHandle -ne [IntPtr]::Zero} 'Widget window missing'
 $h=$p.MainWindowHandle
 Wait-For {$null -ne (Element 1)} 'Custom counter UIA node missing'
 $b=Element 1
 Assert ($b.Current.Name -eq 'Add one  /  0') "Accessible name mismatch: $($b.Current.Name)"
 Assert ($b.Current.ControlType -eq [System.Windows.Automation.ControlType]::Button) 'Custom-painted role is not Button'
 Assert ($b.Current.IsEnabled -and $b.Current.IsKeyboardFocusable) 'Enabled/focusable state missing'
 Assert ($b.Current.BoundingRectangle.Width -gt 0 -and $b.Current.BoundingRectangle.Height -gt 0) 'Bounds missing'
 $b.GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
 Wait-For {$p.MainWindowTitle -match 'count 1, enabled 1,.*focus 1$'} 'UIA Invoke did not activate custom button'
 Wait-For {(Element 1).Current.Name -eq 'Add one  /  1'} 'Accessible name did not update'
 (Element 2).GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
 Wait-For {$p.MainWindowTitle -match 'count 0, enabled 1,.*focus 2$'} 'Regular control failed after custom Invoke'
 (Element 1).SetFocus()
 Wait-For {$p.MainWindowTitle -match 'count 0, enabled 1,.*focus 1$'} 'UIA SetFocus did not focus custom control'
 Assert ([KuiCustomQA]::PostMessage($h,0x0100,[IntPtr]32,[IntPtr]::Zero)) 'Post Space failed'
 Wait-For {$p.MainWindowTitle -match 'count 1, enabled 1,.*focus 1$'} 'Focused custom button did not activate by Space'
 (Element 3).GetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern).Toggle()
 Wait-For {$p.MainWindowTitle -match 'count 1, enabled 0,.*focus 3$'} 'Disable toggle failed'
 Wait-For {!(Element 1).Current.IsEnabled} 'Custom node did not publish disabled state'
 $rejected=$false
 try{(Element 1).GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()}catch{$rejected=$true}
 Start-Sleep -Milliseconds 120
 Assert ($p.MainWindowTitle -match 'count 1, enabled 0,.*focus 3$') 'Disabled button erroneously acted'
 (Element 3).GetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern).Toggle()
 Wait-For {(Element 1).Current.IsEnabled} 'Custom node did not restore enabled state'
 (Element 1).GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()
 Wait-For {$p.MainWindowTitle -match 'count 2, enabled 1,.*focus 1$'} 'Re-enabled custom button did not activate'
 Assert ([KuiCustomQA]::PostMessage($h,0x0010,[IntPtr]::Zero,[IntPtr]::Zero)) 'Close failed'
 Assert ($p.WaitForExit(5000) -and $p.ExitCode -eq 0) 'Widgets did not close normally'
 [pscustomobject]@{role='Button';name='pass';bounds='pass';invoke='pass';focus='pass';keyboard='pass';disabled='pass';disabledInvokeRejectedByProvider=$rejected;reenable='pass';close='pass'}|ConvertTo-Json
}finally{
 if($p -and !$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(3000)){$p.Kill()}}
}
