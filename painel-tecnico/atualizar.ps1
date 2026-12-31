#requires -Version 5.1
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$data=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'status.json') -Raw -Encoding UTF8|ConvertFrom-Json
function HtmlEncodeLocal($value){[System.Net.WebUtility]::HtmlEncode([string]$value)}
function Assert-Link([string]$rel){
 if(!$rel -or [IO.Path]::IsPathRooted($rel) -or $rel -match '[:?#<>"]'){throw 'Invalid panel link'}
 $full=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot $rel))
 $rootFull=[IO.Path]::GetFullPath($root).TrimEnd([IO.Path]::DirectorySeparatorChar)+[IO.Path]::DirectorySeparatorChar
 if(!$full.StartsWith($rootFull,[StringComparison]::OrdinalIgnoreCase) -or !(Test-Path -LiteralPath $full -PathType Leaf)){throw "Link missing/outside project: $rel"}
}
$config=Get-Content -LiteralPath (Join-Path $root 'kova.toml')
$expectedVersion='version = "'+$data.sourceVersion+'"'
if($config -notcontains $expectedVersion){throw 'Source version changed; update status with verified evidence'}
if($data.schema -ne 1 -or $data.validatedRevision -notmatch '^[a-f0-9]{40}$' -or $data.modelPassed -gt $data.modelTotal -or $data.modelTotal -lt 1){throw 'Status invalid'}
if(@($data.milestones).Count -lt 1 -or @($data.milestones.id|Sort-Object -Unique).Count -ne @($data.milestones).Count){throw 'Milestone IDs missing or duplicate'}
if(@($data.milestones)[-1].tests -ne $data.modelTotal){throw 'Last milestone and test count differ'}
$cards=foreach($m in $data.milestones){
 if($m.id -notmatch '^KUI-[0-9]+$' -or $m.commit -notmatch '^[a-f0-9]{40}$'){throw 'Invalid milestone'}
 Assert-Link $m.link
 $testTag=('{0}/{0}' -f $m.tests);if($m.PSObject.Properties['testScope']){$testTag+=' '+$m.testScope}
 '<article id="'+(HtmlEncodeLocal $m.id)+'"><h3><span>'+(HtmlEncodeLocal $m.id)+' · '+(HtmlEncodeLocal $m.title)+'</span><span class="tag">'+(HtmlEncodeLocal $testTag)+'</span></h3><code>'+(HtmlEncodeLocal $m.commit.Substring(0,7))+'</code><p>'+(HtmlEncodeLocal $m.description)+'</p><p><strong>Evidência:</strong> '+(HtmlEncodeLocal $m.proof)+'</p><p class="limit">'+(HtmlEncodeLocal $m.limit)+'</p><a href="'+(HtmlEncodeLocal $m.link)+'">Detalhes técnicos</a></article>'
}
$rows=foreach($m in $data.comparative){
 $link=''
 if($m.link){Assert-Link $m.link;$link=' <a href="'+(HtmlEncodeLocal $m.link)+'">Fonte</a>'}
 '<tr><td>'+(HtmlEncodeLocal $m.scope)+'</td><td>'+(HtmlEncodeLocal $m.scenario)+'<br><small>'+(HtmlEncodeLocal $m.metric)+'</small></td><td>'+(HtmlEncodeLocal $m.kova)+'</td><td>'+(HtmlEncodeLocal $m.tauri)+'</td><td>'+(HtmlEncodeLocal $m.note)+$link+'</td></tr>'
}
$refs=foreach($m in $data.references){Assert-Link $m.href;'<li><a href="'+(HtmlEncodeLocal $m.href)+'">'+(HtmlEncodeLocal $m.label)+'</a></li>'}
$validation=foreach($m in $data.validation){'<li>'+(HtmlEncodeLocal $m)+'</li>'}
$next=foreach($m in $data.next){'<li>'+(HtmlEncodeLocal $m)+'</li>'}
$modelScope='Todos os testes release deste checkpoint';if($data.PSObject.Properties['modelScope']){$modelScope=$data.modelScope}
$repl=[ordered]@{
 SUBTITLE=(HtmlEncodeLocal $data.subtitle);PUBLICATION=(HtmlEncodeLocal $data.publication);DATE=(HtmlEncodeLocal $data.date);TESTS=('{0}/{1}' -f $data.modelPassed,$data.modelTotal);MODEL_SCOPE=(HtmlEncodeLocal $modelScope);VERSION=(HtmlEncodeLocal $data.sourceVersion);CHECKPOINT=(HtmlEncodeLocal $data.checkpoint);NATIVE=(HtmlEncodeLocal $data.nativeChecks);REVISION=(HtmlEncodeLocal $data.validatedRevision);MILESTONES=($cards -join [char]10);VALIDATION=($validation -join [char]10);COMPARATIVE=($rows -join [char]10);NEXT=($next -join [char]10);REFERENCES=($refs -join [char]10)
}
$html=[IO.File]::ReadAllText((Join-Path $PSScriptRoot 'template.html'))
foreach($key in $repl.Keys){$token='{{'+$key+'}}';if(!$html.Contains($token)){throw "Missing token $token"};$html=$html.Replace($token,[string]$repl[$key])}
if($html.Contains('{{')){throw 'Unexpanded template token'}
if($html -match '(?i)<script|<iframe|<link[^>]+http|(?:src|href)="https?://'){throw 'External/active content not allowed'}
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'index.html'),$html,[Text.UTF8Encoding]::new($false))
Write-Host 'Painel KovaUI regenerado; dados locais validados.'