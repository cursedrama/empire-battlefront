param([string]$OutputRoot = '')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $OutputRoot) { $OutputRoot = Join-Path $root 'build\native' }
$OutputRoot = [IO.Path]::GetFullPath($OutputRoot)
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) { throw 'Visual Studio Installer not found.' }
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Install Visual Studio C++ x86/x64 Build Tools and the Windows SDK.' }
$dev = Join-Path $vs 'Common7\Tools\VsDevCmd.bat'
$source = Join-Path $root 'native\probe.cpp'
foreach ($arch in @('x86','x64')) {
    $out = Join-Path $OutputRoot $arch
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
            $offsetSource = Join-Path $root 'native\formation_offset_test.cpp'
            $offsetCommand = 'call "' + $dev + '" -arch=x64 -host_arch=x64 && cl /nologo /std:c++17 /EHsc /W4 /O2 /Fe:formation_offset_test.exe "' + $offsetSource + '"'
            & cmd.exe /d /c $offsetCommand
            if ($LASTEXITCODE -ne 0) { throw 'Formation offset fixture build failed.' }
            & .\formation_offset_test.exe
            if ($LASTEXITCODE -ne 0) { throw 'Formation offset fixture failed.' }
            $cameraSource = Join-Path $root 'native\camera_scan.cpp'
            $cameraCommand = 'call "' + $dev + '" -arch=x64 -host_arch=x64 && cl /nologo /std:c++17 /EHsc /W4 /O2 /Fe:camera_scan_steps.exe "' + $cameraSource + '"'
            & cmd.exe /d /c $cameraCommand
            if ($LASTEXITCODE -ne 0) { throw 'Camera scanner build failed.' }
            & .\camera_scan_steps.exe --self-test
            if ($LASTEXITCODE -ne 0) { throw 'Camera scanner self-test failed.' }
            $watchSource = Join-Path $root 'native\camera_watch.cpp'
            $watchCommand = 'call "' + $dev + '" -arch=x64 -host_arch=x64 && cl /nologo /std:c++17 /EHsc /W4 /O2 /Fe:camera_watch.exe "' + $watchSource + '"'
            & cmd.exe /d /c $watchCommand
            if ($LASTEXITCODE -ne 0) { throw 'Camera watcher build failed.' }
            & .\camera_watch.exe --self-test
            if ($LASTEXITCODE -ne 0) { throw 'Camera watcher self-test failed.' }
            $dispatchSource = Join-Path $root 'native\camera_dispatch_test.cpp'
            $dispatchCommand = 'call "' + $dev + '" -arch=x64 -host_arch=x64 && cl /nologo /std:c++17 /EHsc /W4 /O2 /Fe:camera_dispatch_test.exe "' + $dispatchSource + '"'
            & cmd.exe /d /c $dispatchCommand
            if ($LASTEXITCODE -ne 0) { throw 'Camera dispatch build failed.' }
            & .\camera_dispatch_test.exe
            if ($LASTEXITCODE -ne 0) { throw 'Camera dispatch fixture failed.' }
            $hookSource = Join-Path $root 'native\camera_hook_probe.cpp'
            $hookCommand = 'call "' + $dev + '" -arch=x64 -host_arch=x64 && cl /nologo /std:c++17 /EHsc /W4 /O2 /LD /Fe:camera_hook_probe.dll "' + $hookSource + '" user32.lib'
            & cmd.exe /d /c $hookCommand
            if ($LASTEXITCODE -ne 0) { throw 'Camera callback DLL build failed.' }
            $observeSource = Join-Path $root 'native\camera_observe.cpp'
            $observeCommand = 'call "' + $dev + '" -arch=x64 -host_arch=x64 && cl /nologo /std:c++17 /EHsc /W4 /O2 /Fe:camera_observe.exe "' + $observeSource + '"'
            & cmd.exe /d /c $observeCommand
            if ($LASTEXITCODE -ne 0) { throw 'Camera observer build failed.' }
            & .\camera_observe.exe --follow-self-test
            if ($LASTEXITCODE -ne 0) { throw 'Follow camera self-test failed.' }
            # Debugger attachment is tested explicitly with --self-test.
            $refsSource = Join-Path $root 'native\camera_refs.cpp'
            $refsCommand = 'call "' + $dev + '" -arch=x64 -host_arch=x64 && cl /nologo /std:c++17 /EHsc /W4 /O2 /Fe:camera_refs.exe "' + $refsSource + '"'
            & cmd.exe /d /c $refsCommand
            if ($LASTEXITCODE -ne 0) { throw 'Camera reference scanner build failed.' }
            & .\camera_refs.exe --self-test
            if ($LASTEXITCODE -ne 0) { throw 'Camera reference scanner self-test failed.' }
        }
    } finally { Pop-Location }
}
