# Empire Battlefront

Experimental, offline-only interoperability research for two separately installed Windows games. This repository contains original bridge code only; it does not distribute either game's executable, assets, or reconstructed content.

## Goal

A real-time RTS simulation with a third-person controlled soldier inhabiting the same battlefield. The first milestone is a native-engine integration proof of concept, not a playable crossover yet.

## Quick start (bridge simulator)

Requires Node.js 22+ on Windows. No game files are used by the simulator.

```powershell
npm test
npm run demo
npm start
```

See [architecture](docs/architecture.md) for ownership, rendering, native integration and milestones. The demo runs mock RTS and action adapters over a real Windows named pipe. Native DLL adapters have not yet been implemented or validated.

Only use offline single-player installations. Do not attach to online sessions. No executable modifications, offsets, or game assets are included.
