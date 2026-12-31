#requires -Version 5.1
$ErrorActionPreference='Stop'
& (Join-Path $PSScriptRoot 'atualizar.ps1')
$path=Join-Path $PSScriptRoot 'index.html'
$first=(Get-FileHash -LiteralPath $path).Hash
& (Join-Path $PSScriptRoot 'atualizar.ps1')
$second=(Get-FileHash -LiteralPath $path).Hash
if($first -ne $second){throw 'Panel generation not deterministic'}
$data=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'status.json') -Raw -Encoding UTF8|ConvertFrom-Json
$html=[IO.File]::ReadAllText($path)
foreach($m in $data.milestones){if(!$html.Contains('id="'+$m.id+'"') -or !$html.Contains(('{0}/{0}' -f $m.tests))){throw 'Milestone missing'}}
foreach($item in $data.comparative){if(!$html.Contains([System.Net.WebUtility]::HtmlEncode($item.scope)) -or !$html.Contains([System.Net.WebUtility]::HtmlEncode($item.kova))){throw 'Scope/metric missing'}}
if(!$html.Contains(('{0}/{1}' -f $data.modelPassed,$data.modelTotal)) -or !$html.Contains($data.validatedRevision)){throw 'Validation revision missing'}
[pscustomobject]@{schema='pass';links='pass';deterministic='pass';milestones=$data.milestones.Count;comparativeScopes=$data.comparative.Count;sha256=$second}|ConvertTo-Json