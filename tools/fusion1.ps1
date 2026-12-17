param(
    [Parameter(Mandatory)][string]$EmpireRoot,
    [Parameter(Mandatory)][string]$BattlefrontRoot,
    [switch]$Dashboard
)
$ErrorActionPreference = 'Stop'
if (![Environment]::Is64BitProcess) { throw 'Run from 64-bit PowerShell.' }
$probe = Join-Path $PSScriptRoot 'probe-game.ps1'
$guest = & $probe -Game bf2 -GameRoot $BattlefrontRoot -PassThru
$hostGame = & $probe -Game foc -GameRoot $EmpireRoot -PassThru
if ($guest.HasExited -or $hostGame.HasExited) { throw 'Restart capture after both games are ready.' }
$base = $hostGame.MainModule.BaseAddress.ToInt64()
$scriptName = if ($Dashboard) { 'fusion-dashboard.mjs' } else { 'fusion1.mjs' }
& node (Join-Path $PSScriptRoot $scriptName) $hostGame.Id $base $guest.Id
if ($LASTEXITCODE -ne 0) { throw 'Fusion 1 capture failed.' }
