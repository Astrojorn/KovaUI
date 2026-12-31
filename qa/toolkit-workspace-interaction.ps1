param([string]$Exe=(Join-Path $PSScriptRoot '..\dist\v0.32.0\toolkit.exe'))
$ErrorActionPreference='Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class KuiWorkspaceQA{
 public delegate bool EnumProc(IntPtr h, IntPtr l);
 [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc p,IntPtr l);
 [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr h,EnumProc p,IntPtr l);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr h,StringBuilder s,int n);
 [DllImport("user32.dll")] static extern int GetDlgCtrlID(IntPtr h);
 public static IntPtr FindChild(IntPtr parent,string cls,int id){IntPtr result=IntPtr.Zero;EnumChildWindows(parent,(h,l)=>{var c=new StringBuilder(128);GetClassName(h,c,128);if(c.ToString()==cls&&GetDlgCtrlID(h)==id){result=h;return false;}return true;},IntPtr.Zero);return result;}
 [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h,out uint pid);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr h,StringBuilder s,int n);
 [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
 [DllImport("user32.dll",EntryPoint="SendMessageW",CharSet=CharSet.Unicode)] static extern IntPtr ReadText(IntPtr h,uint m,IntPtr w,StringBuilder text);
 public static string Text(IntPtr h){var s=new StringBuilder(32768);ReadText(h,13,new IntPtr(s.Capacity),s);return s.ToString();}
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr SendMessage(IntPtr h,uint m,IntPtr w,string text);
 public static IntPtr FindDialog(int pid,string title){
  IntPtr result=IntPtr.Zero;EnumWindows((h,l)=>{uint owner;GetWindowThreadProcessId(h,out owner);if(owner==pid){var s=new StringBuilder(256);GetWindowText(h,s,256);if(s.ToString()==title){result=h;return false;}}return true;},IntPtr.Zero);return result;
 }
}
'@
function Wait-State([string]$re){
 $deadline=[DateTime]::UtcNow.AddSeconds(15)
 do{$p.Refresh();if($p.HasExited){throw "Unexpected exit $($p.ExitCode)"};if($p.MainWindowTitle -match $re){return};Start-Sleep -Milliseconds 35}while([DateTime]::UtcNow -lt $deadline)
 throw "Expected $re; title=$($p.MainWindowTitle)"
}
function Root{return [System.Windows.Automation.AutomationElement]::FromHandle($h)}
function Element($id){$c=New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::AutomationIdProperty,('kui-'+$id));return (Root).FindFirst([System.Windows.Automation.TreeScope]::Descendants,$c)}
function Button($id){(Element $id).GetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern).Invoke()}
function Wait-Dialog($title){
 $deadline=[DateTime]::UtcNow.AddSeconds(15)
 do{$dialog=[KuiWorkspaceQA]::FindDialog($p.Id,$title);if($dialog -ne [IntPtr]::Zero){return $dialog};Start-Sleep -Milliseconds 50}while([DateTime]::UtcNow -lt $deadline)
 throw "Missing owned dialog $title"
}
function Select-DialogFile($dlg,[string]$file,[bool]$save){
 $deadline=[DateTime]::UtcNow.AddSeconds(10)
 do{
  $edit=[KuiWorkspaceQA]::FindChild($dlg,'Edit',$(if($save){1001}else{1148}))
  if($edit -eq [IntPtr]::Zero){$edit=[KuiWorkspaceQA]::FindChild($dlg,'Edit',$(if($save){1148}else{1001}))}
  $ok=[KuiWorkspaceQA]::FindChild($dlg,'Button',1)
  if($edit -ne [IntPtr]::Zero -and $ok -ne [IntPtr]::Zero -and [KuiWorkspaceQA]::IsWindowEnabled($ok)){
   Start-Sleep -Milliseconds 400
   [void][KuiWorkspaceQA]::SendMessage($edit,0x000C,[IntPtr]::Zero,$file)
   Start-Sleep -Milliseconds 200
   if([KuiWorkspaceQA]::Text($edit) -ceq $file -and [KuiWorkspaceQA]::IsWindowEnabled($ok)){
    [void][KuiWorkspaceQA]::SendMessage($ok,0x00F5,[IntPtr]::Zero,$null)
    return
   }
  }
  Start-Sleep -Milliseconds 80
 }while([DateTime]::UtcNow -lt $deadline)
 throw 'Owned dialog file field did not stabilize'
}
function Launch($name){
 $args='--dialog-dir "'+$dir+'"'
 if($name){$args+=' --workspace "'+$name+'"'}
 $script:p=Start-Process -FilePath (Resolve-Path -LiteralPath $Exe) -ArgumentList $args -PassThru
 Wait-State 'workspace .*, cursor'
 $script:h=$p.MainWindowHandle
}
function Close-App{if(!$p.CloseMainWindow() -or !$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Close failed'}}
$dir=Join-Path (Split-Path -Parent (Resolve-Path -LiteralPath $Exe).Path) 'qa-workspace'
New-Item -ItemType Directory -Force $dir|Out-Null
$path=Join-Path $dir (([Guid]::NewGuid().ToString('N'))+'.kuiwork')
$other=Join-Path $dir (([Guid]::NewGuid().ToString('N'))+'.kuiwork')
$invalid=Join-Path $dir (([Guid]::NewGuid().ToString('N'))+'.kuiwork')
$otherRaw=@('KUIWORK1','450','20','302','60','0','0','') -join [char]10
[IO.File]::WriteAllText($other,$otherRaw)
[IO.File]::WriteAllText($invalid,'INVALID fixture')
$p=$null
try{
 Launch $path;Wait-State 'workspace not-saved'
 Button 2;Wait-State 'ratio 37\d,'
 Button 1001;Wait-State 'menu 1/11/0';Button 110;Wait-State 'tab 110, menu 0/0/0'
 Button 1003;Wait-State 'menu 3/3/0';Button 300;Wait-State 'density 300,'
 Button 7;Wait-State 'slider 55,'
 (Element 10000).GetCurrentPattern([System.Windows.Automation.TogglePattern]::Pattern).Toggle();Wait-State 'row 0,'
 Button 9;Wait-State 'workspace saved'
 $saved=[IO.File]::ReadAllText($path)
 if($saved -cne (@('KUIWORK1','370','110','300','55','1','0','') -join [char]10)){throw "Saved state mismatch: $saved"}
 Close-App
 Launch $path;Wait-State 'ratio 37\d,.*tab 110,.*row 0,.*density 300, slider 55,.*workspace loaded'
 Button 11;$dlg=Wait-Dialog 'KovaUI - Open file'
 if(![KuiWorkspaceQA]::PostMessage($dlg,0x0010,[IntPtr]::Zero,[IntPtr]::Zero)){throw 'Cancel message failed'}
 Wait-State 'tab 110,.*density 300, slider 55,.*workspace canceled'
 # Only the self-owned dialog and known test fixture path are selected.
 Button 11;$dlg=Wait-Dialog 'KovaUI - Open file'
 Select-DialogFile $dlg $other $false
 Wait-State 'ratio 45\d,.*tab 20,.*density 302, slider 60,.*workspace loaded'
 if([IO.File]::ReadAllText($other) -cne $otherRaw){throw 'Open modified file'}
 Close-App
 Launch $invalid;Wait-State 'workspace invalid'
 Button 9;Wait-State 'workspace refused-existing'
 if([IO.File]::ReadAllText($invalid) -cne 'INVALID fixture'){throw 'Invalid file overwritten'}
 Close-App
 Launch '';Wait-State 'workspace not-saved'
 Button 9;$dlg=Wait-Dialog 'KovaUI - Save file'
 if(![KuiWorkspaceQA]::PostMessage($dlg,0x0010,[IntPtr]::Zero,[IntPtr]::Zero)){throw 'Save cancel failed'}
 Wait-State 'workspace canceled'
 $new=Join-Path $dir (([Guid]::NewGuid().ToString('N'))+'.kuiwork')
 Button 9;$dlg=Wait-Dialog 'KovaUI - Save file';Start-Sleep -Milliseconds 300
 Select-DialogFile $dlg $new $true
 Wait-State 'workspace saved'
 if([IO.File]::ReadAllText($new) -cne (@('KUIWORK1','320','10','301','50','0','0','') -join [char]10)){throw 'Dialog save exact output failed'}
 Close-App
 [pscustomobject]@{exactSave='pass';restart='pass';dialogOpenCancel='pass';dialogOpenFixture='pass';invalidPreserved='pass';dialogSaveCancel='pass';dialogSaveFixture='pass'}|ConvertTo-Json
}finally{if($p -and !$p.HasExited){foreach($name in @('KovaUI - Open file','KovaUI - Save file')){$dlg=[KuiWorkspaceQA]::FindDialog($p.Id,$name);if($dlg -ne [IntPtr]::Zero){[void][KuiWorkspaceQA]::PostMessage($dlg,0x0010,[IntPtr]::Zero,[IntPtr]::Zero)}};$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}}}
