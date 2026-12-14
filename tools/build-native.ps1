$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) { throw 'Visual Studio Installer not found.' }
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Install Visual Studio C++ x86/x64 Build Tools and the Windows SDK.' }
$dev = Join-Path $vs 'Common7\Tools\VsDevCmd.bat'
$source = Join-Path $root 'native\probe.cpp'
foreach ($arch in @('x86','x64')) {
    $out = Join-Path $root "build\native\$arch"
    New-Item -ItemType Directory -Force -Path $out | Out-Null
    Push-Location $out
    try {
        $command = 'call "' + $dev + '" -arch=' + $arch + ' -host_arch=x64 && cl /nologo /std:c++17 /EHsc /W4 /O2 /Fe:probe.exe "' + $source + '"'
        & cmd.exe /d /c $command
        if ($LASTEXITCODE -ne 0) { throw "Native $arch build failed." }
        & .\probe.exe --self-test
        if ($LASTEXITCODE -ne 0) { throw "Native $arch self-test failed." }
        & .\probe.exe --cross-process-test
        if ($LASTEXITCODE -ne 0) { throw "Native $arch cross-process test failed." }
        if ($arch -eq 'x64') {
            $cameraSource = Join-Path $root 'native\camera_scan.cpp'
            $cameraCommand = 'call "' + $dev + '" -arch=x64 -host_arch=x64 && cl /nologo /std:c++17 /EHsc /W4 /O2 /Fe:camera_scan.exe "' + $cameraSource + '"'
            & cmd.exe /d /c $cameraCommand
            if ($LASTEXITCODE -ne 0) { throw 'Camera scanner build failed.' }
            & .\camera_scan.exe --self-test
            if ($LASTEXITCODE -ne 0) { throw 'Camera scanner self-test failed.' }
            $watchSource = Join-Path $root 'native\camera_watch.cpp'
            $watchCommand = 'call "' + $dev + '" -arch=x64 -host_arch=x64 && cl /nologo /std:c++17 /EHsc /W4 /O2 /Fe:camera_watch.exe "' + $watchSource + '"'
            & cmd.exe /d /c $watchCommand
            if ($LASTEXITCODE -ne 0) { throw 'Camera watcher build failed.' }
            & .\camera_watch.exe --self-test
            if ($LASTEXITCODE -ne 0) { throw 'Camera watcher self-test failed.' }
            $refsSource = Join-Path $root 'native\camera_refs.cpp'
            $refsCommand = 'call "' + $dev + '" -arch=x64 -host_arch=x64 && cl /nologo /std:c++17 /EHsc /W4 /O2 /Fe:camera_refs.exe "' + $refsSource + '"'
            & cmd.exe /d /c $refsCommand
            if ($LASTEXITCODE -ne 0) { throw 'Camera reference scanner build failed.' }
            & .\camera_refs.exe --self-test
            if ($LASTEXITCODE -ne 0) { throw 'Camera reference scanner self-test failed.' }
        }
    } finally { Pop-Location }
}

