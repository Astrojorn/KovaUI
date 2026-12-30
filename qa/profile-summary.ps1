param([Parameter(Mandatory=$true)][string]$ResultDir,[string]$OutputPath)
$ErrorActionPreference='Stop'
[Threading.Thread]::CurrentThread.CurrentCulture=[Globalization.CultureInfo]::InvariantCulture
$d=(Resolve-Path -LiteralPath $ResultDir).Path
$files=@(Get-ChildItem -LiteralPath $d -File -Filter 'run-*.csv'|Sort-Object Name)
if(!$files.Count){throw 'No profiler rows found'}
function Median($a){$v=@($a|Sort-Object);if(!$v.Count){throw 'No values'};if($v.Count%2){return [double]$v[[int][Math]::Floor($v.Count/2)]};return ([double]$v[$v.Count/2-1]+[double]$v[$v.Count/2])/2}
$spatial=[Collections.Generic.List[object]]::new()
$text=[Collections.Generic.List[object]]::new()
foreach($file in $files){
 $sp=0;$tx=0
 foreach($line in Get-Content -LiteralPath $file.FullName){
  if(!$line){continue};$f=$line.Split(',')
  if($f[0] -eq 'spatial' -and $f[1] -eq 'scene'){continue}
  if($f[0] -eq 'text' -and $f[1] -eq 'pair'){continue}
  if($f[0] -eq 'spatial' -and $f.Count -eq 8){
   $r=[pscustomobject]@{file=$file.Name;scene=[long]$f[1];queries=[long]$f[2];linearTests=[long]$f[3];indexedTests=[long]$f[4];visible=[long]$f[5];linearUs=[long]$f[6];indexedUs=[long]$f[7]}
   if($r.scene -notin 10000,100000 -or $r.queries -ne 600 -or $r.linearTests -ne $r.scene*$r.queries -or $r.indexedTests -gt $r.linearTests -or $r.linearUs -le 0 -or $r.indexedUs -le 0){throw 'Invalid spatial profile'}
   $spatial.Add($r);$sp++
  }elseif($f[0] -eq 'text' -and $f.Count -eq 12){
   $r=[pscustomobject]@{file=$file.Name;pair=[int]$f[1];enabled=[int]$f[2];frames=[int]$f[3];labels=[int]$f[4];preEndDrawUs=[long]$f[5];totalUs=[long]$f[6];hits=[long]$f[7];misses=[long]$f[8];bypasses=[long]$f[9];evictions=[long]$f[10];entries=[long]$f[11]}
   if($r.pair -notin 1,2 -or $r.enabled -notin 0,1 -or $r.frames -ne 150 -or $r.labels -ne 100 -or $r.preEndDrawUs -le 0 -or $r.totalUs -lt $r.preEndDrawUs -or $r.entries -gt 256 -or $r.hits+$r.misses+$r.bypasses -ne $r.frames*$r.labels){throw 'Invalid text profile'}
   $text.Add($r);$tx++
  }else{throw "Unexpected profile line in $($file.Name)"}
 }
 if($sp -ne 2 -or $tx -ne 4){throw 'Incomplete profiler run'}
}
$report=[ordered]@{runs=$files.Count;spatial=[ordered]@{};text=[ordered]@{}}
foreach($size in 10000,100000){
 $rr=@($spatial|Where-Object scene -eq $size)
 if($rr.Count -ne $files.Count -or @($rr.indexedTests|Select-Object -Unique).Count -ne 1 -or @($rr.visible|Select-Object -Unique).Count -ne 1){throw 'Spatial results not deterministic'}
 $report.spatial["$size"]=[ordered]@{queries=$rr[0].queries;linearCardTests=$rr[0].linearTests;indexedCardTests=$rr[0].indexedTests;candidateReductionPercent=[math]::Round((1-$rr[0].indexedTests/$rr[0].linearTests)*100,5);visibleTotal=$rr[0].visible;linearMedianUs=(Median $rr.linearUs);indexedMedianUs=(Median $rr.indexedUs);speedupMedian=[math]::Round((Median @($rr|ForEach-Object {$_.linearUs/$_.indexedUs})),3)}
}
$off=@($text|Where-Object enabled -eq 0);$on=@($text|Where-Object enabled -eq 1)
if($off.Count -ne $on.Count -or $on.Count -ne $files.Count*2){throw 'Missing text pairs'}
$ratios=@(foreach($row in $on){$o=@($off|Where-Object {$_.file -eq $row.file -and $_.pair -eq $row.pair});if($o.Count -ne 1){throw 'Text pair not unique'};$o[0].preEndDrawUs/$row.preEndDrawUs})
$hits=($on|Measure-Object hits -Sum).Sum;$misses=($on|Measure-Object misses -Sum).Sum;$bypasses=($on|Measure-Object bypasses -Sum).Sum
$report.text=[ordered]@{pairs=$on.Count;framesPerPhase=$on[0].frames;labelsPerFrame=$on[0].labels;disabledPreEndDrawMedianUsPerFrame=[math]::Round((Median @($off|ForEach-Object {$_.preEndDrawUs/$_.frames})),3);enabledPreEndDrawMedianUsPerFrame=[math]::Round((Median @($on|ForEach-Object {$_.preEndDrawUs/$_.frames})),3);medianPairedSpeedup=[math]::Round((Median $ratios),3);disabledTotalMedianMs=(Median @($off|ForEach-Object {$_.totalUs/1000}));enabledTotalMedianMs=(Median @($on|ForEach-Object {$_.totalUs/1000}));warmHits=$hits;warmMisses=$misses;warmBypasses=$bypasses;hitPercent=100*$hits/($hits+$misses+$bypasses);maxEntries=($on|Measure-Object entries -Maximum).Maximum}
$json=$report|ConvertTo-Json -Depth 8
if($OutputPath){if(Test-Path -LiteralPath $OutputPath){throw 'Output already exists'};[IO.File]::WriteAllText([IO.Path]::GetFullPath($OutputPath),$json)}
$json
