# External reverse-engineering references

Reviewed 2026-12-15. The native installed FoC executable remains the RTS host. External implementations are research references; do not assume their object layout matches the retail executable.

| Priority | Source | Use |
| --- | --- | --- |
| 1 | [FoCAPI](https://github.com/drewcav96/FoCAPI) | Native C++ Lua extension using a proxy DLL and MinHook. rvas.h catalogs both StarWarsI and StarWarsG RVAs, Lua wrappers and player/game-object-type internals. Verify the executable build and all ABI/layout assumptions locally. |
| 1 | [Petroglyph official debug kit](https://www.petroglyphgames.com/eawmodtool/) | The official mod page links EAW_FOC_Debug_Kit_64.zip. FoCAPI documents using StarWarsI.pdb and Ghidra version tracking to map debug symbols to the retail executable. Neither StarWarsI.exe nor a PDB was found in the root or corruption directory of the local Steam installation. The kit has now been downloaded separately, and its FoC executable/PDB signature was verified. See [debug-symbol-mapping.md](debug-symbol-mapping.md). |
| 2 | [EaW Revised](https://github.com/EaW-Revised/EaW-Revised) | C++ engine reimplementation with substantial documented read-only debug-build behavior research. See tactical-camera-input, tactical-camera-tether, research/land/R1-frame-map, research/land/R13-land-locomotion-animation, and research/lua-engine-surface. Public behavioral notes generally do not publish retail addresses. |
| 2 | [eaw-emmyluadoc](https://github.com/AlamoEngine-Tools/eaw-emmyluadoc) | Native Lua interface declarations for camera, objects, unit positions, movement, AI behavior and locomotor suspension. Validate semantics in our skirmish; squad and individual infantry identity are separate research questions. |
| 2 | [pg-starwarsgame-lsp](https://github.com/AlamoEngine-Tools/pg-starwarsgame-lsp) | Editor and Lua debugging protocol for debug builds, with measured Lua stubs; retail does not have that debug server. |
| 3 | [Empire at War Browser Edition](https://github.com/Glenn332/Empire-At-War-Browser-Edition) | Independent implementation of camera and battle behavior, file parsers, tests. public/js/game/tacticalcameradata.js maps TacticalCameras.xml fields. |
| 3 | [PetroglyphTools](https://github.com/AlamoEngine-Tools/PetroglyphTools) and [eaw-schema](https://github.com/AlamoEngine-Tools/eaw-schema) | Original game file formats, MEG archive reading and XML tag/type definitions. Useful for map, unit data and asset mapping over the bridge. |

## Immediate follow-up

1. Completed: obtained the official debug kit and read matching symbols using the local DIA SDK. Continue retail correspondence analysis in Ghidra.
2. Compare named camera, mode, selection, game-object and locomotor methods to the pinned StarWarsG.exe via Ghidra version tracking. Check FoCAPI's existing RVAs as candidate matches. Do not assume debug and retail layouts or RVAs are identical.
3. Investigate the engine's existing Lua camera and game-object functions (for example Point_Camera_At, Rotate_Camera_By, Camera_To_Follow, Get_Position and Suspend_Locomotor) to reduce custom native work. The existing direct telemetry and verified zoom path remain useful validation tools.
4. Use EaW Revised's behavioral descriptions to develop tests of per-unit ownership, selection, update ordering and movement. Distinguish static debug-build evidence from retail live verification.

Source references only; no third-party implementation code or game files copied.

