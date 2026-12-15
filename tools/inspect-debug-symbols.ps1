param(
    [Parameter(Mandatory)][string]$DebugExe,
    [Parameter(Mandatory)][string]$Pdb,
    [string[]]$Filters = @('TacticalCamera','GamePlayUIClass','GameObjectClass','GameObjectWrapper','SelectionDataPackClass','Locomotor'),
    [string]$Output
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$DebugExe = (Resolve-Path -LiteralPath $DebugExe).Path
$Pdb = (Resolve-Path -LiteralPath $Pdb).Path
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ Build Tools and DIA SDK required.' }
$dia = Join-Path $vs 'DIA SDK'
$dll = Join-Path $dia 'bin\amd64\msdia140.dll'
if (!(Test-Path -LiteralPath $dll)) { throw 'DIA SDK x64 DLL not found.' }
$out = Join-Path $root 'build\native\x64'
New-Item -ItemType Directory -Force $out | Out-Null
Push-Location $out
try {
    $dev = Join-Path $vs 'Common7\Tools\VsDevCmd.bat'
    $source = Join-Path $root 'native\symbol_inventory.cpp'
    $cmd = 'call "' + $dev + '" -arch=x64 -host_arch=x64 && cl /nologo /std:c++17 /EHsc /W4 /O2 /I"' + (Join-Path $dia 'include') + '" /Fe:symbol_inventory.exe "' + $source + '" ole32.lib oleaut32.lib'
    & cmd.exe /d /c $cmd
    if ($LASTEXITCODE -ne 0) { throw 'Symbol inventory build failed.' }
    if (!$Output) {
        $runtime = Join-Path $root 'runtime'
        New-Item -ItemType Directory -Force $runtime | Out-Null
        $Output = Join-Path $runtime 'debug-symbol-inventory.tsv'
    } else { $Output = [IO.Path]::GetFullPath($Output) }
    & .\symbol_inventory.exe $dll $DebugExe $Pdb @Filters | Set-Content -Encoding utf8 -LiteralPath $Output
    if ($LASTEXITCODE -ne 0) { throw 'Symbol inventory failed. Inspect stderr for details.' }
    "Symbol inventory saved to $Output"
} finally { Pop-Location }
