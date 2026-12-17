param(
    [Parameter(Mandatory)][ValidateSet('foc','bf2')][string]$Game,
    [Parameter(Mandatory)][string]$GameRoot,
    [switch]$PassThru
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$target = switch ($Game) {
    'foc' { @{ Path = 'corruption\StarWarsG.exe'; Process = 'StarWarsG'; Arch = 'x64'; SHA256 = '07DAEEAEC9D1E751383B1DB3F5847B6C66F68785440A6C52C87B85F723D018A4' } }
    'bf2' { @{ Path = 'GameData\BattlefrontII.exe'; Process = 'BattlefrontII'; Arch = 'x86'; SHA256 = '3BFDB0931885DE776126957AA4883B691FC391B58126FF639E36592309D75E90' } }
}
$exe = (Resolve-Path -LiteralPath (Join-Path $GameRoot $target.Path)).Path
$sha = [Security.Cryptography.SHA256]::Create()
try {
    $file = [IO.File]::OpenRead($exe)
    try { $hash = [BitConverter]::ToString($sha.ComputeHash($file)).Replace('-', '') }
    finally { $file.Dispose() }
} finally { $sha.Dispose() }
if ($hash -ne $target.SHA256) { throw 'Unknown executable build. No process probe performed.' }
$matches = @(Get-Process -Name $target.Process -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe })
if ($matches.Count -ne 1) { throw "Expected one running offline game from the verified path; found $($matches.Count). Launch the game manually." }
$probe = Join-Path $root "build\native\$($target.Arch)\probe.exe"
if (-not (Test-Path -LiteralPath $probe)) { throw 'Run tools/build-native.ps1 first.' }
$report = & $probe --inspect $matches[0].Id
if ($LASTEXITCODE -ne 0) { throw 'Probe failed; no game state was changed.' }
if (!$PassThru) { return $report }
$gameProcess = $matches[0]
if ($gameProcess.HasExited -or $report -notcontains "architecture=$($target.Arch)" -or
    $report -notcontains "image=$exe" -or $report -notcontains 'read_only_pe_header=verified') {
    throw 'Process changed or inspection incomplete.'
}
return $gameProcess

