# Working on Empire Battlefront

## Start here

Read [PROGRESS.md](PROGRESS.md) and the relevant technical notes before editing. Preserve the user-confirmed behavior of the original Windows games. The current host is 64-bit Forces of Corruption in an offline land skirmish. The intended guest is 32-bit Battlefront II Classic (2005). Keep FoC authoritative and running during any future possession.

## Build and test

Use Windows x64, 64-bit PowerShell, Node.js 22 or newer, MSVC C++ Build Tools with x86/x64 support and the Windows SDK. Run from the repository root. No npm packages are required.

~~~powershell
.\tools\build-native.ps1
npm test
~~~

- Build before testing. Some native tests skip when their executables are absent. Check the skipped count as well as the exit code.
- The build exercises disposable native fixtures. The Node tests include the renderer, selection UI, geometry and captured formation regressions. They do not prove behavior in a live game.
- Stop follow/free camera and allow normal restoration before closing the desktop panel or replacing a running executable. A separate clean build folder is useful if the panel is in use.
- Run npm run demo for the mock bridge. Use npm run panel on port 48731 for replay. For live testing launch .\Debug-Panel.cmd and open the printed loopback URL. The launcher tries port 48732 first and advances when occupied. Restart the server after server changes and refresh after UI changes.

## Live checks

1. Start a supported offline land skirmish as Empire. Confirm live controller capture. Verify the executable path and SHA-256 using tools/watch-foc-camera.ps1. Do not weaken the build check.
2. Select a friendly Stormtrooper squad. Verify READY, follow one member, add another squad and verify the ID remains stable. Toggle top-down and back. Deselect and check that the normal camera returns.
3. For movement diagnostics enable Preview movement with Num Lock on. Check that 8/4/5/6 do not trigger other commands on the test machine. Test idle, normal RTS movement, a quarter turn, reversal and settling. Export JSON. Inspect formationTrace, team agreement and restoration logs.
4. Distinguish live results, fixture results and hypotheses in reports. Record the map, build and reproduction steps when available. Do not assume a missing sample is a deselection.

## Code map and constraints

- native/camera_watch.cpp and controller.inc handle read-only discovery and telemetry. selection.inc validates lists and target identity. camera_observe.cpp drives the existing render interception. follow.hpp and movement.hpp contain geometry and diagnostics.
- src/panel.mjs serves the local UI and owns child lifetimes. panel/ui.mjs and panel/index.html expose controls. Keep native, HTTP and UI bounds and option order consistent. Test both initial settings and live changes.
- src/bridge.mjs and src/server.mjs implement the prototype protocol. Keep process pointers local. Distinguish native units from future cross-engine coordinates.
- Use disposable fixtures before live experiments. Keep camera restoration, target validation, stop controls and disconnect handling intact. No multiplayer tests, game file edits or implicit movement writes.
- Keep game files, debug kits, symbol databases, local exports, generated binaries and machine-specific paths out of commits. Credit upstream research and document new evidence.
- Check the actual working tree and branch before publishing. A workspace copy may lack .git. In that case compare with the remote baseline, preserve unrelated files and verify the published commit. Avoid force pushes.
- Update PROGRESS.md and the relevant docs when a milestone changes. Record remaining limitations and the next reproducible experiment.
