# Empire Battlefront

**An experimental crossover between Star Wars: Empire at War – Forces of Corruption and Star Wars Battlefront II (2005).**

The goal is to fight a real-time strategy battle in Empire at War, select an infantry soldier, and take control of that soldier in third person using Battlefront II. The rest of the battle would continue around you, with other units following orders and the AI fighting independently.

Inspired by [Minecraft Ring](https://github.com/siddoff/Minecraft-Ring), Empire Battlefront aims to connect the two original Windows game engines through a compatibility layer.

> **17 December 2026** · [Third-person soldier control](#control-a-soldier) works in offline Forces of Corruption land battles. The [unified telemetry dashboard](docs/battlefront-roadmap.md#unified-telemetry-dashboard) reads both games and previews ground alignment. Cross-engine control remains planned.

## Fusion 2 progress

The [movement replay](docs/battlefront-roadmap.md#fusion-2-movement-replay) maps BF2 soldier movement onto FoC formation slots. The preview respects the measured 72-unit slot radius. Calibration remains provisional across maps and headings.

FoC suspends simulation when BF2 takes focus. The [real-time scheduling fixture](docs/battlefront-roadmap.md#real-time-scheduling-fixture) reads both games and counts ticks in a separate process. In the live trial it averaged 29.92 and 29.97 Hz during play and counted zero ticks during Pause Battle. FoC itself advanced zero simulation frames throughout those BF2 intervals.

See the [pause comparisons](docs/battlefront-roadmap.md#pause-persistence-across-focus-switches) and [next experiment](PROGRESS.md#where-to-resume) for the evidence and remaining work.

## What works today

To launch [Fusion telemetry](docs/battlefront-roadmap.md#unified-telemetry-dashboard), start an offline FoC land battle and BF2 Instant Action, then double-click **Fusion-Dashboard.bat**. It uses built-in Windows PowerShell and the native build, detects both game folders and opens the dashboard in your browser. Keep the launcher window open.

The current prototype runs alongside the original Forces of Corruption game. A local browser dashboard lets you inspect and control its camera during an offline land battle.

| Feature | Status |
| --- | --- |
| Automatically connect to the FoC camera | Working |
| Live camera position, rotation, zoom and focus readings | Working |
| Change the game's zoom from the dashboard | Working |
| Independent free-camera position, yaw, pitch and roll | Working |
| Navigate the free camera with the numpad | Working |
| Exit free-camera mode and restore the RTS view | Working |
| Export camera readings and diagnostic logs | Available |
| Track a selected Stormtrooper | Verified in FoC |
| Follow soldier camera | Verified in FoC with a Stormtrooper |
| Preview movement and inspect squad formation | Verified in FoC |
| Walk, hold and recall within 72 units of the formation slot | Verified in untimed desktop control |
| Choose a member by ID, toggle control with F8 and cycle with F9 | Verified in FoC |
| Orbit with the mouse and steer relative to the view | Verified in FoC |
| Connect Battlefront II to a live RTS battle | Planned |

Zoom and free camera have been tested in the original game. Automatic camera tracking has also been verified after a full game restart. The project is experimental and currently targets a specific 64-bit Steam build of Forces of Corruption. Other builds need separate verification.

## How it works

### Current prototype

1. The dashboard finds the running FoC process and verifies that the game version is supported.
2. A native Windows tool reads the game's camera controller, including its position and orientation. The dashboard receives these readings continuously.
3. When you start free-camera mode, the native tool intercepts the game's rendering-camera update. It supplies a custom camera position and orientation to the engine's existing camera function.
4. FoC continues to update the RTS simulation. When you exit free-camera mode, the original camera transform is restored.

Soldier control follows a validated member of one stationary friendly squad. It temporarily adjusts that member's desired destination. FoC still handles locomotion, combat and simulation. The separate movement preview remains read-only. See [live results and limitations](docs/movement.md).

Camera control currently uses temporary debugger interception. This can introduce some stuttering. A permanent native adapter is planned to improve responsiveness and reduce overhead.

### Planned crossover

Empire at War will remain responsible for the battlefield, units, AI and combat rules. Battlefront II will handle the third-person player experience. A separate bridge will coordinate which soldier the player controls, synchronize movement and gameplay state, and return control to the RTS engine when the player exits possession.

The bridge simulator already tests basic message exchange and control handoff using mock game adapters. Connecting the two real game processes is a future milestone.

## Try the current prototype

### Requirements

- Windows 10 or 11.
- A legally installed copy of Star Wars: Empire at War – Gold Pack on Steam, including Forces of Corruption.
- Node.js 22 or newer.
- Visual Studio C++ Build Tools with x86/x64 tools and a Windows SDK to compile the native utilities.

Battlefront II is not required to try the current camera dashboard. Use an offline single-player land skirmish. Avoid multiplayer sessions.

### Setup

Open PowerShell on your Windows desktop, then clone and build the project:

```powershell
git clone https://github.com/cursedrama/empire-battlefront.git
cd empire-battlefront
.\tools\build-native.ps1
npm test
```

Start Forces of Corruption and enter an offline land skirmish.

Launch the dashboard from the project folder:

```powershell
$env:EB_DESKTOP = '1'
node .\src\panel.mjs "C:\Program Files (x86)\Steam\steamapps\common\Star Wars Empire at War"
```

Replace the example path with your own Empire at War installation directory. Keep the terminal open and visit [http://127.0.0.1:48732](http://127.0.0.1:48732) in your browser.

The desktop server starts at port 48732 and tries successive ports if occupied. Open the URL printed in the terminal. Camera readings start automatically. You can also use `Debug-Panel.cmd` if the default installation path in `src/panel.mjs` matches your game location.

### Control a soldier

1. In an offline land skirmish, select one stationary, full friendly Stormtrooper squad.
2. Keep the desktop dashboard open. Leave **Member for control** on **First eligible** or choose a listed ID. With FoC focused, tap **F8** to enter. Alternatively click **Enter soldier control** in the panel and return to FoC. Turn Num Lock on and leave keys released for two seconds.
3. Move the mouse to orbit the soldier. Walk with numpad **8/4/5/6** relative to the current view. Hold **8** and turn the camera to steer. Combine directions to move diagonally. Release to hold position within 72 units of the formation slot. Press **0** on the numpad to return to formation.
4. Tap **F9** to recall the current soldier and follow the next member. Release movement keys, wait for the switch and let the new soldier arm before walking. The last member wraps to the first.
5. Press **F8** or click **Exit soldier control** to restore the RTS camera. Switching away from FoC releases the hold.

This experimental panel mode has no input timer. See [movement research](docs/movement.md) for validation status.

### Follow a soldier

1. Start the desktop panel and select a Stormtrooper squad in an offline FoC land battle.
2. Click **Follow soldier**, then return to FoC. The panel shows the tracked member ID.
3. Give the squad a movement order. Adding more squads keeps the original target as long as it remains selected.
4. Click **Stop following** or deselect the target to restore the RTS view.

You can adjust distance and height in FoC units, bearing in degrees (0 faces +X, 90 faces +Y), and smoothing in milliseconds while following. Zero smoothing follows immediately. The initial view looks five units above the soldier's position. **Fixed bearing** keeps the camera aligned to the map. Choose **Follow movement** under **Rotation** to turn along the path of the selected member. You can switch while following. Smoothing affects both movement and turns.

After 0.75 units of horizontal travel, **movement** takes priority. When the soldier stops, **last movement** holds the previous direction. Turning in place after movement has no effect. Before the first movement, **display** and **gameplay** are readings that still need live verification. **holding** keeps the last angle if the reading drops out. **unavailable** uses your fixed bearing until a reading is available.
 The camera has no terrain collision yet. Increase height if the view goes underground. The normal RTS controls still direct the squad.

Check **Top-down view** in Follow soldier to look straight down from 350 units above the tracked member. The map stays aligned with +Y at the top. Toggle it during a recording without stopping follow. Uncheck it to resume your third-person settings.

### Preview movement

While following a Stormtrooper, click **Preview movement** and switch back to FoC.
Enable Num Lock. Numpad 8, 4, 5 and 6 mean forward, left, back and right. Check your bindings first. All four WASD keys have FoC commands in the tested setup. The preview reads the chosen keys only while FoC has focus. It shows a proposed
point 12 units from the soldier relative to the camera, plus a candidate team ID.
The last proposal stays visible when you switch back. The preview sends no
movement orders and leaves existing game shortcuts active. Click **Stop preview** to finish. See [movement research](docs/movement.md).

### Using the free camera

Click **Start free camera** in the dashboard, then switch back to the game. Enable Num Lock to use the following controls:

| Numpad keys | Action |
| --- | --- |
| 8 / 2 | Move forward / backward |
| 4 / 6 | Strafe left / right |
| 9 / 3 | Move up / down |
| 7 / 1 | Turn left / right |
| Multiply / Divide | Tilt up / down |
| Decimal / 0 | Roll |

You can also edit the six pose values directly in the dashboard. The free camera stays active until you click **Exit free camera**. The telemetry graphs currently show the underlying RTS camera, while the free-camera section displays the custom render pose.

### Troubleshooting

- If the dashboard is waiting for FoC, check that a supported offline land skirmish is running and that the installation path is correct.
- If camera controls are unavailable at first, wait for the live capture to connect.
- Switch back to FoC after starting camera control. Rendering may pause while the game is in the background.
- Use **Exit free camera** before closing the dashboard to allow the native tool to detach cleanly.

## Development roadmap

| Stage | Goal |
| --- | --- |
| Complete | FoC camera telemetry, native zoom control and interactive free camera |
| Verified in FoC | Track one Stormtrooper through movement and multi-selection, then release on deselection |
| Verified in FoC | Follow a selected Stormtrooper with the third-person camera |
| Verified in FoC | Rotate the camera with the direction of travel of a tracked Stormtrooper |
| In progress | [Fusion 1](docs/battlefront-roadmap.md) — observe FoC and BF2 together in offline play |
| Planned | Investigate terrain clipping |
| Planned | Develop the native Battlefront II (2005) adapter and calibrate both coordinate systems |
| Planned | Transfer player control of one existing soldier while the RTS battle continues |
| Planned | Synchronize movement, animation and combat events between engines |
| Planned | Investigate collision proxies, camera alignment and depth-aware rendering |

The first playable milestone is a single controllable infantry soldier within a running FoC land battle. Vehicle possession, large-scale multiplayer and broader game modes are beyond that initial goal.

## Further reading

Start with [current progress and next experiment](PROGRESS.md) and [development instructions](AGENTS.md).

For contributors interested in the technical implementation:

- [Project architecture and milestones](docs/architecture.md)
- [Native development probes and supported builds](docs/native-probe.md)
- [Camera discovery and live telemetry research](docs/camera-discovery.md)
- [Native camera control](docs/camera-control.md)
- [Selected-object discovery and live test](docs/selection-discovery.md)
- [Debug-symbol mapping](docs/debug-symbol-mapping.md)
- [Bridge protocol](docs/protocol.md)
- [External reverse-engineering references](docs/reverse-engineering-references.md)

Run `npm run demo` to try the mock bridge without either game. The diagnostic dashboard can also be started with `npm run panel` on port 48731 for offline replay and synthetic tests.

## Acknowledgements

This project benefits from the work of other game-modding and reverse-engineering communities. Thank you to the authors and contributors of these projects.

| Project | Contribution to our research |
| --- | --- |
| [Minecraft Ring](https://github.com/siddoff/Minecraft-Ring) by siddoff | Inspiration for connecting two running game engines through a shared compatibility layer. |
| [FoCAPI](https://github.com/drewcav96/FoCAPI) by drewcav96 | Native FoC function references, Lua hooks and engine structure research. Its approach to using debug symbols helped guide our own investigation. |
| [Empire at War Revised](https://github.com/EaW-Revised/EaW-Revised) | In-depth research into the original engine's camera behavior, unit movement, frame scheduling and Lua interfaces. |
| [Empire at War Browser Edition](https://github.com/Glenn332/Empire-At-War-Browser-Edition) by Glenn332 | References for tactical camera parameters, original file formats and RTS engine behavior. |
| [SWBF2O](https://github.com/adesas/swbf2o) by adesas | Background research into Battlefront II's browser implementation and potential integration approaches. |
| [EaW EmmyLuaDoc](https://github.com/AlamoEngine-Tools/eaw-emmyluadoc) and [EaW modding documentation](https://github.com/AlamoEngine-Tools/eaw-doc-pages) | Documentation of the original game's Lua commands, object methods and modding interfaces. |
| [PetroglyphTools](https://github.com/AlamoEngine-Tools/PetroglyphTools), [EaW Schema](https://github.com/AlamoEngine-Tools/eaw-schema) and [EaW Edit](https://github.com/AlamoEngine-Tools/pg-starwarsgame-lsp) | References for game file formats, XML schemas and Lua development tools. |
| [REA](https://github.com/morluto/rea) and [Ghidra](https://github.com/NationalSecurityAgency/ghidra) | Reverse-engineering tools used during development. |

Special thanks to [Petroglyph Games](https://www.petroglyphgames.com/eawmodtool/) for providing the official 64-bit FoC debug kit and symbols, which made identifying engine classes and camera functions possible.

The projects above have informed our research and design. Their source is not bundled as a runtime dependency. See [external reverse-engineering references](docs/reverse-engineering-references.md) for the technical details and distinctions between verified findings and future research.

## Note

Empire Battlefront is an independent fan project. It contains original bridge and diagnostic code. It does not distribute the games, their assets or their debug executables. A legitimate copy of each game will be required for the intended crossover.
