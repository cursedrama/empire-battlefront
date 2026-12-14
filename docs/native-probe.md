# Native read-only probe

Phase 1 establishes the native build pipeline, executable identity and safe live process inspection before any camera or unit field is identified.

## Supported initial builds

| Target | Executable | PE architecture | SHA-256 |
|---|---|---|---|
| Forces of Corruption | corruption/StarWarsG.exe | x64 | 07DAEEAEC9D1E751383B1DB3F5847B6C66F68785440A6C52C87B85F723D018A4 |
| Battlefront II (2005) | GameData/BattlefrontII.exe | x86 | 3BFDB0931885DE776126957AA4883B691FC391B58126FF639E36592309D75E90 |

These fingerprints refer to the initial development installations. Other builds are unsupported until separately validated. The PowerShell wrapper verifies the disk hash and exact running process path before using the native probe.

## Build

Use Visual Studio Build Tools 2019 or newer with C++ x86/x64 tools and Windows 10+ SDK.

    powershell -ExecutionPolicy Bypass -File tools/build-native.ps1

Both executable architectures run a read-only self-test and a separate child-process coordinate-vector test on original synthetic data. No DLL injection or executable patching is performed.

## Inspect a running offline game

Launch the game manually, offline single-player only. Then run:

    powershell -ExecutionPolicy Bypass -File tools/probe-game.ps1 -Game foc -GameRoot 'C:\Games\Empire at War'
    powershell -ExecutionPolicy Bypass -File tools/probe-game.ps1 -Game bf2 -GameRoot 'C:\Games\Battlefront II'

This validates process architecture, main module and in-memory PE header through query/read-only access. It does not read gameplay state, assets or source and does not yet link with the coordinator. The returned module base is process-specific (ASLR); it is not a stable gameplay pointer.

## Live verification

The first Forces of Corruption offline process inspection succeeded (x64, main module and in-memory PE header verified). Battlefront II live inspection is still pending. Camera and unit positions remain unverified.

## Next gate

See [camera discovery](camera-discovery.md) for the controlled camera-motion candidate scanner.

Identify camera and controlled/selected unit position fields in reproducible offline observations. A candidate must follow multiple independent movements, survive restart through module-relative or pointer-chain resolution, distinguish camera from actual unit position and pass finite/range checks. Do not add guessed offsets. Only after validation add a narrow telemetry adapter.

