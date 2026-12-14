# Empire Battlefront

Experimental, offline-only interoperability research for two separately installed Windows games. This repository contains original bridge code only; it does not distribute either game's executable, assets, or reconstructed content.

## Goal

The confirmed target is the original Windows Forces of Corruption engine as the RTS host and Battlefront II (2005) as the action guest. Select an existing friendly infantry unit in the RTS battle and temporarily possess it in third person. The RTS simulation, including AI, resource production and reinforcements, continues in real time during possession. The first milestone is a native-engine integration proof of concept, not a playable crossover yet.

## Quick start (bridge simulator)

Requires Node.js 22+ on Windows. No game files are used by the simulator.

```powershell
npm test
npm run demo
npm start
```

See [architecture](docs/architecture.md) for ownership, rendering, native integration and milestones. The demo runs mock RTS and action adapters over a real Windows named pipe. Native DLL adapters have not yet been implemented or validated.

## Native read-only development probe

The [native probe guide](docs/native-probe.md) documents the pinned executable builds, x86/x64 compilation and synthetic cross-process coordinate tests. Run `tools/build-native.ps1` from PowerShell to compile both probes. The game inspection wrapper checks the installed executable identity before attempting live read-only inspection. The local development watcher identified camera XYZ candidates on Alderaan and Polus. One restart yielded no pair. See [test results and limitations](docs/camera-discovery.md). Camera orientation, unit tracking and live delivery to the coordinator remain open.

Only use offline single-player installations. Do not attach to online sessions. The probes leave game files unchanged.

