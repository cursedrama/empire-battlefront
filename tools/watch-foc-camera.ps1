param(
    [Parameter(Mandatory)][string]$GameRoot,
    [Parameter(Mandatory)][string[]]$Addresses
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$exe = (Resolve-Path -LiteralPath (Join-Path $GameRoot 'corruption\StarWarsG.exe')).Path
if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne '07DAEEAEC9D1E751383B1DB3F5847B6C66F68785440A6C52C87B85F723D018A4') { throw 'Unknown executable build.' }
$matches = @(Get-Process -Name StarWarsG -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe })
if ($matches.Count -ne 1) { throw 'Expected one verified running offline FoC process.' }
$watcher = Join-Path $root 'build\native\x64\camera_watch.exe'
if (-not (Test-Path -LiteralPath $watcher)) { throw 'Run tools/build-native.ps1 first.' }
& $watcher $matches[0].Id @Addresses
if ($LASTEXITCODE -ne 0) { throw 'Read-only camera watch failed.' }

