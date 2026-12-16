param(
    [Parameter(Mandatory)][string]$GameRoot,
    [string[]]$Addresses,
    [ValidateSet('layout0','layout1','adjust','read','layout0-pair','layout1-pair','adjust-pair','read-pair','result-pair','inline-pair','state-pair','recovery-pair','state-squad','recovery-squad')][string]$FormationProbe,
    [string]$FormationBuild,
    [switch]$TrialSix,
    [switch]$TrialNumpad,
    [switch]$TrialFollowPad,
    [switch]$TrialWalk,
    [switch]$TrialHold,
    [ValidateSet(36,72)][int]$WalkRadius = 36,
    [switch]$Rotation,
    [switch]$RenderProbe, [double[]]$PreviewPose, [ValidateRange(1,15)][double]$PreviewSeconds = 8, [switch]$HookProbe, [ValidateRange(0,1)][double]$EntryZoom, [ValidateRange(0,1)][double]$HookZoom, [switch]$Observe, [switch]$Controller, [switch]$Units, [switch]$VerifyOnly, [switch]$Heading, [switch]$Stream, [switch]$Discover
)
$ErrorActionPreference = 'Stop'
$root = [IO.Directory]::GetParent($PSScriptRoot).FullName
$exe = [IO.Path]::GetFullPath([IO.Path]::Combine($GameRoot, 'corruption\StarWarsG.exe'))
$sha = [Security.Cryptography.SHA256]::Create()
try {
    $file = [IO.File]::OpenRead($exe)
    try { $hash = [BitConverter]::ToString($sha.ComputeHash($file)).Replace('-', '') }
    finally { $file.Dispose() }
} finally { $sha.Dispose() }
if ($hash -ne '07DAEEAEC9D1E751383B1DB3F5847B6C66F68785440A6C52C87B85F723D018A4') { throw 'Unknown executable build.' }
$visible = [Diagnostics.Process]::GetProcessesByName('StarWarsG')
$matches = @(foreach ($proc in $visible) {
    try { if ($proc.MainModule.FileName -eq $exe) { $proc } } catch { continue }
})
if ($matches.Count -ne 1) { throw "Build verified. Expected one running FoC process at $exe. Visible by name = $($visible.Length). Matching path = $($matches.Count)." }
$watcher = [IO.Path]::Combine($root, 'build\native\x64\camera_watch.exe')
if (-not [IO.File]::Exists($watcher)) { throw 'Run tools/build-native.ps1 first.' }
if ($PSBoundParameters.ContainsKey('WalkRadius') -and !$TrialWalk) { throw 'WalkRadius requires TrialWalk.' }
if ($TrialSix -or $TrialNumpad -or $TrialFollowPad -or $TrialWalk -or $TrialHold) {
    $trials = @($TrialSix,$TrialNumpad,$TrialFollowPad,$TrialWalk,$TrialHold) | Where-Object { $_.IsPresent }
    if (@($trials).Count -ne 1 -or ($PSBoundParameters.Keys | Where-Object { $_ -notin 'GameRoot','TrialSix','TrialNumpad','TrialFollowPad','TrialWalk','TrialHold','WalkRadius','FormationBuild' })) {
        throw 'Use one trial with -GameRoot and optionally -FormationBuild.'
    }
    if (!$FormationBuild) { $FormationBuild = Join-Path $root 'build\native' }
    $observer = Join-Path $FormationBuild 'x64\camera_observe.exe'
    $option = if ($TrialWalk) { '--trial-walk' } elseif ($TrialFollowPad) { '--trial-follow-pad' } elseif ($TrialNumpad) { '--trial-numpad' } else { '--trial-six' }
    if ($TrialWalk -and $WalkRadius -eq 72) { $option = '--trial-walk72' }
    if ($TrialHold) { $option = '--trial-hold' }
    & $observer $matches[0].Id $matches[0].MainModule.BaseAddress.ToInt64() $option
    exit $LASTEXITCODE
}
if ($FormationProbe -or $FormationBuild) {
    if (!$FormationProbe -or ($PSBoundParameters.Keys | Where-Object { $_ -notin 'GameRoot','FormationProbe','FormationBuild' })) {
        throw 'Use -FormationProbe with -GameRoot and optionally -FormationBuild.'
    }
    if (!$FormationBuild) { $FormationBuild = Join-Path $root 'build\native' }
    $observer = Join-Path $FormationBuild 'x64\camera_observe.exe'
    & $observer $matches[0].Id $matches[0].MainModule.BaseAddress.ToInt64() "--formation-$($FormationProbe.ToLowerInvariant())"
    exit $LASTEXITCODE
}
if ($VerifyOnly) {
    if ($Controller) { "$($matches[0].Id) $($matches[0].MainModule.BaseAddress.ToInt64())" }
    else { $matches[0].Id }
    return
}
if ($PreviewPose -or $RenderProbe -or $Observe -or $HookProbe -or $PSBoundParameters.ContainsKey("HookZoom") -or $PSBoundParameters.ContainsKey("EntryZoom")) {
    if ($Units -or $Controller -or $Heading -or $Stream -or $Discover -or $Addresses -or $Rotation) { throw "Use -Observe alone with -GameRoot." }
    $observer = [IO.Path]::Combine($root, 'build\native\x64\camera_observe.exe')
    if (-not [IO.File]::Exists($observer)) { throw 'Run tools/build-native.ps1 first.' }
    $base = $matches[0].MainModule.BaseAddress.ToInt64()
    if ($PreviewPose) {
        if ($PreviewPose.Count -ne 6 -or $RenderProbe -or $Observe -or $HookProbe -or $PSBoundParameters.ContainsKey("EntryZoom") -or $PSBoundParameters.ContainsKey("HookZoom")) { throw "Use -PreviewPose with six values (X,Y,Z,bearing,pitch,roll)." }
        $argsText = @(foreach($n in $PreviewPose) { $n.ToString([Globalization.CultureInfo]::InvariantCulture) })
        & $observer $matches[0].Id $base --render-preview @argsText ($PreviewSeconds.ToString([Globalization.CultureInfo]::InvariantCulture))
    } elseif ($RenderProbe) {
        if ($Observe -or $HookProbe -or $PSBoundParameters.ContainsKey("EntryZoom") -or $PSBoundParameters.ContainsKey("HookZoom")) { throw "Use -RenderProbe alone." }
        & $observer $matches[0].Id $base --render-probe
    } elseif ($PSBoundParameters.ContainsKey("EntryZoom")) {
        if ($PreviewPose -or $RenderProbe -or $Observe -or $HookProbe -or $PSBoundParameters.ContainsKey("HookZoom")) { throw "Use -EntryZoom alone." }
        & $observer $matches[0].Id $base --entry-zoom ($EntryZoom.ToString([Globalization.CultureInfo]::InvariantCulture))
    } elseif ($PSBoundParameters.ContainsKey("HookZoom")) {
        if ($Observe -or $HookProbe) { throw "Use -HookZoom alone." }
        & $observer $matches[0].Id $base --hook-zoom ($HookZoom.ToString([Globalization.CultureInfo]::InvariantCulture))
    } elseif ($HookProbe) {
        if ($Observe) { throw "Use -HookProbe alone." }
        & $observer $matches[0].Id $base --hook-probe
    } else { & $observer $matches[0].Id $base }
} elseif ($Units) {
    if ($Controller -or $Heading -or $Stream -or $Discover -or $Addresses -or $Rotation) { throw "Use -Units alone with -GameRoot." }
    & $watcher $matches[0].Id --selection $matches[0].MainModule.BaseAddress.ToInt64()
} elseif ($Controller) {
    if ($Heading -or $Stream -or $Discover -or $Addresses -or $Rotation) { throw "Use -Controller alone with -GameRoot." }
    & $watcher $matches[0].Id --controller $matches[0].MainModule.BaseAddress.ToInt64()
} elseif ($Heading) {
    if ($Stream -or $Discover -or $Addresses -or $Rotation) { throw 'Use -Heading alone with -GameRoot.' }
    & $watcher $matches[0].Id --heading
} elseif ($Stream) {
    if ($Discover -or $Addresses -or $Rotation) { throw 'Use -Stream alone with -GameRoot.' }
    & node (Join-Path $root 'src\camera.mjs') $matches[0].Id
} elseif ($Discover) {
    if ($Addresses -or $Rotation) { throw 'Use -Discover alone with -GameRoot.' }
    & $watcher $matches[0].Id --discover
} elseif ($Rotation) {
    if ($Addresses.Count -ne 3) { throw 'Rotation mode requires three camera positions.' }
    & $watcher $matches[0].Id --rotation @Addresses
} elseif ($Addresses) {
    & $watcher $matches[0].Id @Addresses
} else {
    $moduleBase = $matches[0].MainModule.BaseAddress.ToInt64()
    if (!$moduleBase) { throw 'Use 64-bit PowerShell to resolve the FoC module.' }
    & $watcher $matches[0].Id --base "$moduleBase"
}
if ($LASTEXITCODE -ne 0) { throw 'Camera diagnostic or control operation failed. See output above.' }
