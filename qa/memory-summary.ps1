param([Parameter(Mandatory=$true)][string]$ResultDir,[string]$OutputPath)
$ErrorActionPreference='Stop';[Threading.Thread]::CurrentThread.CurrentCulture=[Globalization.CultureInfo]::InvariantCulture
$d=(Resolve-Path -LiteralPath $ResultDir).Path
$files=@(Get-ChildItem -LiteralPath $d -File -Filter 'run-*-*.csv'|Sort-Object Name)
if(!$files.Count){throw 'No native memory probes'}
function Metrics($items,$field,[double]$scale=1){
 $x=@($items|ForEach-Object {if($null -ne $_.$field -and "$($_.$field)" -ne ''){[double]$_.$field/$scale}}|Sort-Object)
 if(!$x.Count){return $null}
 $m=$x|Measure-Object -Average -Minimum -Maximum
 $n=$x.Count;$center=if($n%2){$x[[int][math]::Floor($n/2)]}else{($x[$n/2-1]+$x[$n/2])/2}
 return [ordered]@{n=$n;mean=[math]::Round($m.Average,4);median=[math]::Round($center,4);min=[math]::Round($m.Minimum,4);max=[math]::Round($m.Maximum,4)}
}
$rows=[Collections.Generic.List[object]]::new()
foreach($f in $files){
 if($f.BaseName -notmatch '^run-(\d+)-(on|off)$'){throw 'Invalid probe name'}
 $run=[int]$Matches[1];$mode=$Matches[2]
 $rr=@(Import-Csv -LiteralPath $f.FullName)
 foreach($stage in 'before_open','opened','first_draw','idle_2s','redraw_30','cache_clear','closed'){
  if(@($rr|Where-Object stage -eq $stage).Count -ne 1){throw "Missing/duplicate stage $stage"}
 }
 foreach($r in $rr){$r|Add-Member -NotePropertyName run -NotePropertyValue $run;$r|Add-Member -NotePropertyName cache -NotePropertyValue $mode;$rows.Add($r)}
}
$result=[ordered]@{files=$files.Count;stages=[ordered]@{}}
foreach($stage in @($rows.stage|Select-Object -Unique)){
 $result.stages[$stage]=[ordered]@{}
 foreach($mode in 'off','on'){
  $rr=@($rows|Where-Object {$_.stage -eq $stage -and $_.cache -eq $mode})
  if(!$rr.Count){continue}
  $result.stages[$stage][$mode]=[ordered]@{privateCommitMiB=(Metrics $rr private_commit_bytes 1MB);workingSetMiB=(Metrics $rr working_set_bytes 1MB);privateVirtualCommittedMiB=(Metrics $rr virtual_private_committed_bytes 1MB);mappedCommittedMiB=(Metrics $rr mapped_committed_bytes 1MB);imageCommittedMiB=(Metrics $rr image_committed_bytes 1MB);handles=(Metrics $rr handles);gdi=(Metrics $rr gdi_objects);labelEntries=(Metrics $rr label_entries);ownedImageCpuMiB=(Metrics $rr image_cpu_bytes 1MB);ownedBitmapBackingMiB=(Metrics $rr image_gpu_bytes 1MB);targets=(Metrics $rr targets);bitmaps=(Metrics $rr bitmaps);resizeSkips=(Metrics $rr resize_skips)}
 }
}
$json=$result|ConvertTo-Json -Depth 10
if($OutputPath){if(Test-Path -LiteralPath $OutputPath){throw 'Output exists'};[IO.File]::WriteAllText([IO.Path]::GetFullPath($OutputPath),$json)}
$json
