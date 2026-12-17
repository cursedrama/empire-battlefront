# Join a foreground classification to the latest live dashboard readings.
# Persist only game labels, no window names or unrelated process IDs.
param([ValidateRange(10,300)][int]$Seconds=75,[switch]$Stream)
$ErrorActionPreference='Stop'
if (-not ('FusionFocus' -as [type])) {
    Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public static class FusionFocus {
    [DllImport("kernel32.dll")] static extern IntPtr OpenProcess(uint flags, bool inherit, uint id);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll")] static extern bool ReadProcessMemory(IntPtr h, IntPtr address, byte[] data, UIntPtr size, out UIntPtr count);
    // FrameSynchronizer candidate for the SHA-256 pinned FoC image only.
    static long Pointer(IntPtr h, IntPtr address) {
        var bytes=new byte[8];
        UIntPtr n;
        return ReadProcessMemory(h,address,bytes,(UIntPtr)8,out n) && n.ToUInt64()==8
            ? BitConverter.ToInt64(bytes,0) : 0;
    }
    static uint LandPause(IntPtr h, IntPtr image) {
        var slot=IntPtr.Add(image,0xb15418);
        long mode=Pointer(h,slot);
        if(mode<=0 || Pointer(h,new IntPtr(mode))!=image.ToInt64()+0x8673a0) return 2;
        var b=new byte[1];
        UIntPtr n;
        if(!ReadProcessMemory(h,new IntPtr(mode+0x99),b,(UIntPtr)1,out n)
            || n.ToUInt64()!=1 || b[0]>1 || Pointer(h,slot)!=mode) return 2;
        return b[0];
    }
    public static uint[] Clock(uint pid, IntPtr image) {
        IntPtr h=OpenProcess(0x10,false,pid);
        if(h==IntPtr.Zero) return null;
        try {
            var b=new byte[84];
            UIntPtr count;
            if(!ReadProcessMemory(h,IntPtr.Add(image,0xb0a320),b,(UIntPtr)84,out count)
                || count.ToUInt64()!=84 || b[52]>1) return null;
            var foreground=new byte[1];
            if(!ReadProcessMemory(h,IntPtr.Add(image,0x9cf314),foreground,(UIntPtr)1,out count)
                || count.ToUInt64()!=1 || foreground[0]>1) return null;
            var playback=new byte[4];
            uint speed=3;
            if(ReadProcessMemory(h,IntPtr.Add(image,0xb2a8c8),playback,(UIntPtr)4,out count)
                && count.ToUInt64()==4) speed=BitConverter.ToUInt32(playback,0);
            var gates=new byte[6];
            var mode=new byte[4];
            bool valid=ReadProcessMemory(h,IntPtr.Add(image,0xb153f8),mode,(UIntPtr)4,out count)
                && count.ToUInt64()==4
                && ReadProcessMemory(h,IntPtr.Add(image,0xb0a320+0xb0b0),gates,(UIntPtr)6,out count)
                && count.ToUInt64()==6;
            return new uint[]{BitConverter.ToUInt32(b,0),BitConverter.ToUInt32(b,4),b[52],foreground[0],LandPause(h,image),speed,
                valid ? 1u : 0u,BitConverter.ToUInt32(mode,0),BitConverter.ToUInt32(b,24),
                BitConverter.ToUInt32(b,80),b[55],gates[0],gates[1],gates[2],gates[3],gates[5]};
        } finally {CloseHandle(h);}
    }
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr window, out uint pid);
    [DllImport("user32.dll")] static extern bool IsIconic(IntPtr window);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr window);
    [DllImport("user32.dll")] static extern bool IsWindow(IntPtr window);
    [DllImport("user32.dll")] static extern int GetWindowLongW(IntPtr window, int index);
    public static string State(IntPtr window) {
        if (!IsWindow(window)) return "unknown";
        if (IsIconic(window)) return "minimized";
        if (!IsWindowVisible(window)) return "hidden";
        return (GetWindowLongW(window, -16) & 0x00C00000) == 0x00C00000
            ? "captioned" : "uncaptioned";
    }
    public static uint Current() {
        uint pid;
        GetWindowThreadProcessId(GetForegroundWindow(), out pid);
        return pid;
    }
}
"@
}
function Get-FusionFocus {
    $current=[FusionFocus]::Current()
    if ($current -eq $foc.Id) { return 'foc' }
    if ($current -eq $bf2.Id) { return 'bf2' }
    return 'other'
}
$foc=Get-Process -Name StarWarsG
$bf2=Get-Process -Name BattlefrontII
if (@($foc).Count -ne 1 -or @($bf2).Count -ne 1) { throw 'Expected one instance per game.' }
$probe=Join-Path $PSScriptRoot 'probe-game.ps1'
$foc=& $probe -Game foc -GameRoot (Split-Path (Split-Path $foc.Path)) -PassThru
$image=$foc.MainModule.BaseAddress
$url='http://127.0.0.1:48741/frames'
$initial=Invoke-RestMethod $url -TimeoutSec 5
if ($Stream -and (!$initial.foc.Count -or !$initial.bf2.Count -or
    $initial.now-$initial.foc[-1].t -gt 2000 -or $initial.now-$initial.bf2[-1].t -gt 2000)) {
    throw 'Stale telemetry. Check both readers and restart the Fusion dashboard before streaming.'
}
$f=$initial.foc[-1].seq
$b=$initial.bf2[-1].seq
$path=Join-Path $PSScriptRoot ('../build/focus-'+(Get-Date -Format yyyyMMdd-HHmmss)+'.local.jsonl')
$writer=[IO.StreamWriter]::new($path,$false)
$writer.AutoFlush=$true
if (!$Stream) { Write-Output $path }
$clock=[Diagnostics.Stopwatch]::StartNew()
try {
    while ($clock.Elapsed.TotalSeconds -lt $Seconds) {
        if ($foc.HasExited -or $bf2.HasExited) {throw 'Game exited'}
        $before=Get-FusionFocus
        $window=[FusionFocus]::State($foc.MainWindowHandle)
        $r=Invoke-RestMethod ("${url}?foc=$f&bf2=$b") -TimeoutSec 2
        $counters=[FusionFocus]::Clock($foc.Id,$image)
        $after=Get-FusionFocus
        if ($initial.session -ne $r.session) {throw 'Dashboard restarted'}
        if ($r.foc.Count) {$f=$r.foc[-1].seq}
        if ($r.bf2.Count) {$b=$r.bf2[-1].seq}
        if ($before -eq $after -and $window -eq [FusionFocus]::State($foc.MainWindowHandle) -and $r.foc.Count -and $r.bf2.Count) {
            $h=$r.foc[-1]; $g=$r.bf2[-1]
            if (($r.now-$h.t) -lt 100 -and ($r.now-$g.t) -lt 100) {
                $row=[ordered]@{t=$r.now;focus=$before;window=$window;clockCandidate=$null;appForeground=$null;landPause=$null;playback=$null;advance=$null;
                    member=$h.id;xy=$h.position;slot=$h.slot.xy;unit=$g.id;guest=$g.position}
                if ($null -ne $counters) {
                    $row.clockCandidate=$counters[0..2]
                    $row.appForeground=$counters[3]
                    if ($counters[4] -lt 2) { $row.landPause=$counters[4] }
                    if ($counters[5] -le 2) { $row.playback=$counters[5] }
                    if ($counters[6]) {
                        $row.advance=[ordered]@{mode=$counters[7];rate=$counters[8];last=$counters[9];
                            override30=$counters[10];gates=$counters[11..14];override120=$counters[15]}
                    }
                }
                if ($Stream) { $row.sent=[DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds() }
                $json=$row | ConvertTo-Json -Compress
                $writer.WriteLine($json)
                if ($Stream) { Write-Output $json }
            }
        }
        Start-Sleep -Milliseconds 120
    }
} finally { $writer.Dispose() }
