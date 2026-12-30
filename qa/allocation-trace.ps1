param(
 [string]$ReferenceExe=(Join-Path $PSScriptRoot '..\dist\v0.6.0\benchmark.exe'),
 [string]$CandidateExe=(Join-Path $PSScriptRoot '..\dist\v0.8.0\benchmark.exe'),
 [string]$OutputDir=(Join-Path $PSScriptRoot ('local\allocation-'+[DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss'))),
 [ValidateRange(1,3)][int]$Pairs=2
)
$ErrorActionPreference='Stop'
[Threading.Thread]::CurrentThread.CurrentCulture=[Globalization.CultureInfo]::InvariantCulture
$ReferenceExe=(Resolve-Path -LiteralPath $ReferenceExe).Path
$CandidateExe=(Resolve-Path -LiteralPath $CandidateExe).Path
if(Test-Path -LiteralPath $OutputDir){throw 'Output exists'}
New-Item -ItemType Directory -Path $OutputDir|Out-Null
$OutputDir=(Resolve-Path -LiteralPath $OutputDir).Path
Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Collections.Generic;
using System.Runtime.InteropServices;
public static class KuiAllocationTrace {
 [StructLayout(LayoutKind.Sequential)] public struct Mbi {
  public IntPtr BaseAddress, AllocationBase;
  public uint AllocationProtect;
  public ushort PartitionId,Padding;
  public UIntPtr RegionSize;
  public uint State,Protect,Type,Pad;
 }
 [StructLayout(LayoutKind.Sequential)] public struct Rect{public int L,T,R,B;}
 [DllImport("kernel32.dll",SetLastError=true)] static extern UIntPtr VirtualQueryEx(IntPtr process,IntPtr address,out Mbi info,UIntPtr length);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr h,StringBuilder b,int c);
 [DllImport("user32.dll",EntryPoint="PostMessageW")] public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h,IntPtr z,int x,int y,int w,int he,uint flags);
 [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h,out Rect r);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
 public static string Title(IntPtr h){var b=new StringBuilder(256);GetWindowText(h,b,b.Capacity);return b.ToString();}
 public sealed class RegionGroup {public ulong Private, Mapped, Image, Reserved;public uint Protection;public int Regions;}
 public sealed class Snapshot {
  public ulong Private,Mapped,Image,Reserved,PrivateExecutable,PrivateReadWrite;
  public int Regions,Allocations;
  // Kept in memory only; never serialize this field or raw addresses.
  public Dictionary<ulong,RegionGroup> Groups=new Dictionary<ulong,RegionGroup>();
 }
 public static Snapshot Read(IntPtr process){
  if(IntPtr.Size!=8||Marshal.SizeOf(typeof(Mbi))!=48)throw new InvalidOperationException("Expected x64 MBI layout");
  var s=new Snapshot();ulong cursor=0;ulong limit=0x00007fffffffffffUL;int iterations=0;
  while(cursor<limit && iterations++<1000000){
   Mbi b;var n=VirtualQueryEx(process,new IntPtr((long)cursor),out b,(UIntPtr)48);
   if(n.ToUInt64()==0){
    int e=Marshal.GetLastWin32Error();
    if(e==87&&cursor>0)break;throw new InvalidOperationException("VirtualQueryEx failed: "+e);
   }
   ulong bytes=b.RegionSize.ToUInt64(), start=(ulong)b.BaseAddress.ToInt64();
   if(bytes==0||start+bytes<=cursor)throw new InvalidOperationException("Nonadvancing region");
   cursor=start+bytes;
   if(b.State!=0x1000&&b.State!=0x2000)continue;
   var id=(ulong)b.AllocationBase.ToInt64();RegionGroup g;
   if(!s.Groups.TryGetValue(id,out g)){g=new RegionGroup();g.Protection=b.AllocationProtect;s.Groups.Add(id,g);}
   g.Regions++;s.Regions++;
   if(b.State==0x2000){g.Reserved+=bytes;s.Reserved+=bytes;continue;}
   if(b.Type==0x20000){
    g.Private+=bytes;s.Private+=bytes;
    uint p=b.Protect&0xff;
    if(p==0x04||p==0x08)s.PrivateReadWrite+=bytes;
    if(p==0x10||p==0x20||p==0x40||p==0x80)s.PrivateExecutable+=bytes;
   }else if(b.Type==0x40000){g.Mapped+=bytes;s.Mapped+=bytes;}
   else if(b.Type==0x1000000){g.Image+=bytes;s.Image+=bytes;}
  }
  if(iterations>=1000000)throw new InvalidOperationException("Region walk exceeded limit");
  s.Allocations=s.Groups.Count;return s;
 }
 public sealed class Delta {
  public long PrivateBytes,MappedBytes,ImageBytes,ReservedBytes;
  public ulong BeforePrivate,AfterPrivate,BeforeMapped,AfterMapped;
  public uint Protection;
 }
 public static Delta[] LargestChanges(Snapshot before,Snapshot after){
  var keys=new HashSet<ulong>(before.Groups.Keys);keys.UnionWith(after.Groups.Keys);
  var rows=new List<Delta>();
  foreach(ulong id in keys){
   RegionGroup a,b;before.Groups.TryGetValue(id,out a);after.Groups.TryGetValue(id,out b);
   if(a==null)a=new RegionGroup();if(b==null)b=new RegionGroup();
   long pd=(long)b.Private-(long)a.Private,md=(long)b.Mapped-(long)a.Mapped,im=(long)b.Image-(long)a.Image,rd=(long)b.Reserved-(long)a.Reserved;
   if(pd==0&&md==0&&im==0&&rd==0)continue;
   rows.Add(new Delta{PrivateBytes=pd,MappedBytes=md,ImageBytes=im,ReservedBytes=rd,BeforePrivate=a.Private,AfterPrivate=b.Private,BeforeMapped=a.Mapped,AfterMapped=b.Mapped,Protection=b.Protection==0?a.Protection:b.Protection});
  }
  // Rank by committed change (reserve changes are not actual commitment).
  rows.Sort((x,y)=>(Math.Abs(y.PrivateBytes)+Math.Abs(y.MappedBytes)+Math.Abs(y.ImageBytes)).CompareTo(Math.Abs(x.PrivateBytes)+Math.Abs(x.MappedBytes)+Math.Abs(x.ImageBytes)));
  if(rows.Count>12)rows.RemoveRange(12,rows.Count-12);return rows.ToArray();
 }
}
'@
function Wait-Title($p,$h,$pattern,[int]$timeout=12000){
 $sw=[Diagnostics.Stopwatch]::StartNew()
 do{if($p.HasExited){throw "Process exited $($p.ExitCode)"};$t=[KuiAllocationTrace]::Title($h);if($t -match $pattern){return $t};Start-Sleep -Milliseconds 5}while($sw.ElapsedMilliseconds -lt $timeout)
 throw "Timeout $pattern; got $t"
}
function Key($h,$key){if(![KuiAllocationTrace]::PostMessage($h,0x100,[IntPtr]$key,[IntPtr]::Zero)){throw 'PostMessage failed'}}
$rows=[Collections.Generic.List[object]]::new()
$changes=[Collections.Generic.List[object]]::new()
function Read-Stage($p,$h,$pair,$version,$stage,[int]$dpi,[int]$w,[int]$height){
 $p.Refresh();if($p.HasExited){throw 'Process exited'}
 $commit=$p.PrivateMemorySize64;$ws=$p.WorkingSet64
 $sw=[Diagnostics.Stopwatch]::StartNew();$map=[KuiAllocationTrace]::Read($p.Handle)
 $rows.Add([pscustomobject]@{pair=$pair;version=$version;stage=$stage;dpi=$dpi;clientWidth=$w;clientHeight=$height;foreground=([KuiAllocationTrace]::GetForegroundWindow() -eq $h);privateCommitBytes=$commit;workingSetBytes=$ws;virtualPrivateCommitBytes=$map.Private;mappedCommitBytes=$map.Mapped;imageCommitBytes=$map.Image;reservedBytes=$map.Reserved;privateReadWriteBytes=$map.PrivateReadWrite;privateExecutableBytes=$map.PrivateExecutable;regions=$map.Regions;allocations=$map.Allocations;walkMs=[math]::Round($sw.Elapsed.TotalMilliseconds,3)})
 return $map
}
function Delta($before,$after,$pair,$version,$from,$to){
 $rank=0
 foreach($d in [KuiAllocationTrace]::LargestChanges($before,$after)){$rank++;$changes.Add([pscustomobject]@{pair=$pair;version=$version;from=$from;to=$to;rank=$rank;privateDeltaBytes=$d.PrivateBytes;mappedDeltaBytes=$d.MappedBytes;imageDeltaBytes=$d.ImageBytes;reserveDeltaBytes=$d.ReservedBytes;beforePrivateBytes=$d.BeforePrivate;afterPrivateBytes=$d.AfterPrivate;beforeMappedBytes=$d.BeforeMapped;afterMappedBytes=$d.AfterMapped;allocationProtection=$d.Protection})}
}
$p=$null
try{
 for($pair=1;$pair -le $Pairs;$pair++){
  $order=if($pair%2){@('reference','candidate')}else{@('candidate','reference')}
  foreach($version in $order){
   $psi=[Diagnostics.ProcessStartInfo]::new();$psi.FileName=if($version -eq 'reference'){$ReferenceExe}else{$CandidateExe};$psi.UseShellExecute=$false;$psi.CreateNoWindow=$true;$psi.RedirectStandardOutput=$true;$psi.RedirectStandardError=$true
   $p=[Diagnostics.Process]::Start($psi);$out=$p.StandardOutput.ReadToEndAsync();$err=$p.StandardError.ReadToEndAsync()
   $sw=[Diagnostics.Stopwatch]::StartNew();$h=[IntPtr]::Zero
   do{if($p.HasExited){throw 'Startup failed'};$p.Refresh();$h=$p.MainWindowHandle;if($h -ne [IntPtr]::Zero){break};Start-Sleep -Milliseconds 5}while($sw.ElapsedMilliseconds -lt 8000)
   if($h -eq [IntPtr]::Zero){throw 'Window not found'}
   [void](Wait-Title $p $h '^KUIBENCH\|ready')
   if(![KuiAllocationTrace]::SetWindowPos($h,[IntPtr]::Zero,0,0,1280,800,0x16)){throw 'Resize failed'}
   Start-Sleep -Seconds 2
   $r=New-Object KuiAllocationTrace+Rect;if(![KuiAllocationTrace]::GetClientRect($h,[ref]$r)){throw 'Client rectangle unavailable'}
   $dpi=[KuiAllocationTrace]::GetDpiForWindow($h);$w=$r.R-$r.L;$height=$r.B-$r.T
   $initial=Read-Stage $p $h $pair $version 'initial_idle' $dpi $w $height
   for($i=1;$i -le 30;$i++){Key $h 76;[void](Wait-Title $p $h ('^KUIBENCH\|ack\|'+$i+'\|'));Start-Sleep -Milliseconds 25}
   Start-Sleep -Seconds 2
   $input=Read-Stage $p $h $pair $version 'after_input' $dpi $w $height
   Delta $initial $input $pair $version 'initial_idle' 'after_input'
   Key $h 66
   [void](Wait-Title $p $h '^KUIBENCH\|running\|2$')
   Start-Sleep -Seconds 4
   $active=Read-Stage $p $h $pair $version 'dense_active' $dpi $w $height
   Delta $input $active $pair $version 'after_input' 'dense_active'
   [void](Wait-Title $p $h '^KUIBENCH\|done\|2\|' 16000)
   Start-Sleep -Seconds 3
   $final=Read-Stage $p $h $pair $version 'after_dense' $dpi $w $height
   Delta $initial $final $pair $version 'initial_idle' 'after_dense'
   Key $h 27;if(!$p.WaitForExit(5000) -or $p.ExitCode -ne 0){throw 'Trace process failed'}
   if(!$out.Wait(2000) -or !$err.Wait(2000)){throw 'Output pipe failed'}
   $raw=$out.Result
   if($raw -notmatch '(?m)^phase,2,(\d+),(\d+),(\d+)$'){throw 'Missing dense completion'}
   $expected=[int]$Matches[3];if(@($raw -split '\r?\n'|Where-Object {$_ -match '^frame,2,'}).Count -ne $expected){throw 'Frame count mismatch'}
   $p.Dispose();$p=$null
   Write-Host "Pair $pair $version complete"
  }
 }
 $rows|Export-Csv -LiteralPath (Join-Path $OutputDir 'snapshots.csv') -NoTypeInformation -Encoding UTF8
 $changes|Export-Csv -LiteralPath (Join-Path $OutputDir 'largest-changes.csv') -NoTypeInformation -Encoding UTF8
 $summary=[ordered]@{utc=[DateTime]::UtcNow.ToString('o');referenceSha256=(Get-FileHash -LiteralPath $ReferenceExe).Hash;candidateSha256=(Get-FileHash -LiteralPath $CandidateExe).Hash;pairs=$Pairs;method='VirtualQueryEx metadata only, no content, no addresses';snapshots=$rows.ToArray()}
 $summary|ConvertTo-Json -Depth 6|Set-Content -LiteralPath (Join-Path $OutputDir 'summary.json') -Encoding UTF8
}finally{if($p){if(!$p.HasExited){$p.CloseMainWindow()|Out-Null;if(!$p.WaitForExit(2000)){$p.Kill()}};$p.Dispose()}}
