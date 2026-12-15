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

## Read-only camera diagnostics

Build the x64 watcher with tools/build-native.ps1. Run the synthetic stream with
`node src/camera.mjs --fixture`. For an offline FoC land skirmish, run from the project directory in PowerShell

    & .\tools\watch-foc-camera.ps1 -GameRoot "E:\SteamLibrary\steamapps\common\Star Wars Empire at War" -Stream

Hold still during discovery. At the prompts move right, then zoom, stopping before each Enter. After discovery move freely for about 30 seconds. The console prints every twentieth valid sample and any loss of tracking. A normal close clears the last position. This uses an in-process diagnostic action receiver only. It does not connect to Battlefront or change either game.
If prompted after zoom, move LEFT without rotating or zooming, stop for two seconds and press Enter. The cameraCandidate event marks an unpaired diagnostic reading.
Use -Heading instead of -Stream for a guided test of planar movement directions after rotation. See docs/camera-discovery.md.
Heading mode proceeds directly from zoom to rotation, then right and screen-up movement. Only -Stream may ask for a left move.
Convert one saved heading log into planar unit vectors with Get-Content -Raw .\heading.txt | node .\src\heading.mjs from the repository root. The calibration applies only at the measured orientation.

## Local camera dashboard

For live testing double-click Debug-Panel.cmd on the Windows desktop and open http://127.0.0.1:48732. The separate development server started with npm run panel uses http://127.0.0.1:48731 and may have limited process visibility. Use Node 22 and the rebuilt x64 watcher. To override the default E: Steam location pass the game root as the first argument to node src/panel.mjs. Stop the server with Ctrl+C.

The initial trace is 30 rounded console observations from the 600-frame single-transform run. Its map was not recorded. The reference angles come from a separate heading run. Replay is accelerated. Gap test uses a synthetic native fixture (2 accepted frames, 21 rejected). These modes require no game. Export JSON saves the current observations and log locally. Export before switching modes.

The desktop panel automatically starts continuous Direct capture when opened and retries if a land battle is not yet available. Use Stop to pause acquisition and Resume direct capture to restart. Manual discovery and Calibrate remain available after stopping. The panel verifies the path and build using tools/watch-foc-camera.ps1. Perform each displayed movement in FoC, wait for it to settle and click Sample now in the dashboard. Use Stop to cancel. Closing all dashboard tabs stops acquisition after five seconds. All tabs share one session.

The interval sets the sampling rate. Live dashboard capture has no recording timeout; only the latest 12,000 points are retained in browser exports. Settle tolerance controls stationary checks, pair tolerance bounds per-axis disagreement, and stale time clears the displayed position when data stops. The plot shows the most recent 600 points. Acquisition settings apply at session start. The editable angles and move inputs transform planar displacements locally. They never change the game. Calibration loads only on a successful consistent result. Manual calibration needs refreshing after turning; Direct capture derives angles continuously. The heading and position panels do not provide a live Battlefront connection.

An experimental read-only -Controller mode samples the FoC land camera without calibration prompts. See docs/camera-discovery.md for evidence and validation steps.
Direct capture is now the preferred telemetry mode (user-confirmed after a full game restart) in the desktop panel (port 48732). It uses the verified camera controller, requires no calibration, and reports eye/focus coordinates, raw rotation, derived look angles and zoom. Pose test checks the stream without a game. Restart the panel launcher after updating.

Native function-based camera control is under development. See docs/camera-control.md for the dispatcher fixture and engine function evidence; the live dashboard remains read-only.
Use -Observe in the offline game when investigating native camera-update calls. See docs/camera-control.md for debugger behavior and cleanup. It is separate from Direct capture.
Use -HookProbe to verify an in-process camera callback, or -HookZoom 0.65 for an explicit one-shot zoom change through the engine method. Both start with a short observer run. See docs/camera-control.md.
If the native message callback does not respond, use -EntryZoom 0.65 for the temporary debugger-based engine-call test. It is an experimental offline diagnostic, not a persistent hook.
The first live EntryZoom command succeeded. Use the desktop dashboard Native camera control section to apply a normalized zoom target. A temporary debugger runs one command; position and rotation remain read-only. Restart Debug-Panel.cmd to load the updated server.

The official debug kit and verified DIA symbol inventory now identify controller pitch, distance and FOV. Direct capture includes these provisional raw fields. See docs/debug-symbol-mapping.md; retail unit selection mapping is next.

The retail render setter passed 30/30 live read-only copies. An experimental -PreviewPose X,Y,Z,bearing,pitch,roll -PreviewSeconds 8 test supplies a custom rigid transform through the verified native setter; see docs/debug-symbol-mapping.md.
Live free-camera preview passed 2647/2647 custom transforms. The desktop dashboard now exposes six editable pose values under Free-camera preview. Select a duration, copy the current pose if desired, then Preview pose and switch back to FoC.
Interactive free camera now has no duration cap. Start it in the desktop panel, edit pose values or use the foreground numpad controls, then select Exit free camera. Timed preview is still available. See docs/camera-control.md.
The user confirmed persistent interactive free-camera mode works in the original FoC engine. The next gameplay milestone is identifying a selected infantry member and linking the rendering camera to that unit.
