$ErrorActionPreference = 'Stop'
$url = 'http://127.0.0.1:48741/'
$page = try { Invoke-WebRequest -UseBasicParsing -Uri $url -TimeoutSec 2 -MaximumRedirection 0 } catch { $null }
if ($page -and $page.Content -like '*Fusion telemetry*') {
    Write-Host "Already running at $url"
    Start-Process $url
    return
}

function Get-FusionGameRoot([string]$Name, [string]$Folder) {
    $games = @(Get-Process -Name $Name -ErrorAction SilentlyContinue | Where-Object {
        $_.Path -and (Split-Path (Split-Path $_.Path -Parent) -Leaf) -eq $Folder
    })
    if ($games.Count -ne 1) {
        throw "Start one offline FoC land battle and one BF2 Instant Action session first. Expected one $Name.exe in $Folder."
    }
    return Split-Path (Split-Path $games[0].Path -Parent) -Parent
}

$empire = Get-FusionGameRoot 'StarWarsG' 'corruption'
$battlefront = Get-FusionGameRoot 'BattlefrontII' 'GameData'
$env:EB_OPEN_FUSION = '1'
& (Join-Path $PSScriptRoot 'fusion1.ps1') -EmpireRoot $empire -BattlefrontRoot $battlefront -Dashboard
