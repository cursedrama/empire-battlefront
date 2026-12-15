param([Parameter(Mandatory)][string]$GameRoot)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$exe = (Resolve-Path -LiteralPath (Join-Path $GameRoot 'corruption\StarWarsG.exe')).Path
if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne '07DAEEAEC9D1E751383B1DB3F5847B6C66F68785440A6C52C87B85F723D018A4') {
    throw 'Unknown executable build. Scan refused.'
}
$matches = @(Get-Process -Name StarWarsG -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe })
if ($matches.Count -ne 1) { throw 'Expected one running offline FoC process from the verified path.' }
$scanner = Join-Path $root 'build\native\x64\camera_scan_steps.exe'
if (-not (Test-Path -LiteralPath $scanner)) { throw 'Run tools/build-native.ps1 first.' }
& $scanner $matches[0].Id
if ($LASTEXITCODE -ne 0) { throw 'Read-only camera scan failed.' }

