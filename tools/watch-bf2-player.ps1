param([Parameter(Mandatory)][string]$GameRoot)
$ErrorActionPreference = 'Stop'
$game = & (Join-Path $PSScriptRoot 'probe-game.ps1') -Game bf2 -GameRoot $GameRoot -PassThru
$probe = Join-Path $PSScriptRoot '..\build\native\x86\probe.exe'
& $probe --bf2-player $game.Id
if ($LASTEXITCODE -ne 0) { throw 'BF2 capture incomplete or both character and camera unavailable.' }
