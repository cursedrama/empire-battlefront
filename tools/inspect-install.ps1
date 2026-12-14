param(
    [Parameter(Mandatory)][string]$BattlefrontRoot,
    [Parameter(Mandatory)][string]$EmpireRoot
)
$ErrorActionPreference = 'Stop'
$targets = @(
    (Join-Path $BattlefrontRoot 'GameData\BattlefrontII.exe'),
    (Join-Path $EmpireRoot 'GameData\StarWarsG.exe'),
    (Join-Path $EmpireRoot 'corruption\StarWarsG.exe')
)
foreach ($path in $targets) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        Write-Warning "Executable not found: $path"
        continue
    }
    $item = Get-Item -LiteralPath $path
    $reader = [IO.BinaryReader]::new([IO.File]::OpenRead($item.FullName))
    try {
        if ($reader.ReadUInt16() -ne 0x5A4D) { throw "Invalid MZ signature" }
        $reader.BaseStream.Position = 60
        $offset = $reader.ReadInt32()
        $reader.BaseStream.Position = $offset
        if ($reader.ReadUInt32() -ne 0x4550) { throw "Invalid PE signature" }
        $machine = $reader.ReadUInt16()
        $architecture = switch ($machine) {
            0x014C {'x86'}; 0x8664 {'x64'}; default {'unknown'}
        }
    } finally { $reader.Dispose() }
    [pscustomobject]@{
        Path = $item.FullName
        Architecture = $architecture
        Version = $item.VersionInfo.FileVersion
        SHA256 = (Get-FileHash -LiteralPath $item.FullName).Hash
        Bytes = $item.Length
    }
}
