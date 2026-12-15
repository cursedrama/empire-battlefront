# FoC selected-object discovery

The first live FoC capture verified selection and movement for Stormtroopers. A second live capture verified single-soldier tracking through two movement orders, a selection change and deselection.

## How to try it

In a supported 64-bit Forces of Corruption offline land skirmish, run the following in PowerShell from the project directory:

```powershell
.\tools\watch-foc-camera.ps1 -GameRoot "E:\SteamLibrary\steamapps\common\Star Wars Empire at War" -Units
```

The diagnostic runs for 20 seconds (40 samples, approximately twice per second).
Start with nothing selected, select one infantry squad, order it to move, select another
unit or multiple units, and finally clear the selection. If necessary, build the native
tools first with `.\tools\build-native.ps1`.

Each valid sample reports local player ID, selected-object count, object ID, raw owner,
candidate XML type name, and native XYZ position. An unavailable sample is not an empty
selection. A valid empty selection explicitly says count=0. No camera calibration,
memory writes, hooks or game-side commands are used.

## Static mapping

The official Petroglyph x64 debug kit identifies manager and object classes. Ghidra
inspection and RTTI extraction from the supported retail executable establish the
following module-relative addresses and object offsets. Retail file SHA-256:
`07DAEEAEC9D1E751383B1DB3F5847B6C66F68785440A6C52C87B85F723D018A4`.

| Retail RVA / field | Evidence |
| --- | --- |
| 0xB15418 | Active game-mode global, used by Select_Object wrapper |
| 0x8673A0 | LandModeClass primary vtable (RTTI) |
| mode + 0x18 | Game-object manager, passed to selection functions |
| 0x85B9A8 | GameObjectManagerClass primary vtable (RTTI) |
| manager + 0x18 / + 0x1C0 | MaxPlayers / SelectedObjectLists, debug layout and retail constructor |
| 0xA16FD0 | Player manager global object passed to local-player getter |
| 0x294A70 | Local-player getter: vector begin/end at +0/+8, slot at +0x30, player ID at player +0x4C |
| 0x603F60 | Lua Select_Object wrapper |
| 0x2BD2F0 | Selection dispatcher called by wrapper |
| 0x2AD080 | Selected-list getter: lists + player ID * 0x48 |
| list + 0x10 | First node; list + 8 is end sentinel |
| node + 8 / + 0x18 | Next node / object secondary-subobject pointer; wrapper subtracts 0x18 for object base |
| 0x8661B8 / 0x866200 | GameObjectClass primary and +0x18 secondary vtables (RTTI) |
| object + 0x50 / + 0x58 | Object ID passed to selection dispatcher / raw owner used by Get_Owner (0x5792E0) |
| object + 0x78 | XYZ read by Get_Position wrapper (0x57D220) |
| object + 0x298 | Type pointer; Suspend_Locomotor wrapper (0x5815E0) uses type + 0xF8 as name and +0x110 as string capacity |

The type name is treated as optional diagnostic data because the string layout and
type identity still need live validation. The reader checks class identity, bounds,
list cycles and duplicate IDs, and rechecks roots and links before publishing a sample.
These checks mitigate concurrent changes but do not constitute an atomic engine snapshot.

## Live Stormtrooper capture

All 40 sample headers were valid. Samples 0–5 and 26–39 were empty. Samples 6–15
contained nine SQUAD_STORMTROOPER objects and one STORMTROOPER_TEAM. Samples 16–25
contained 27 members and three teams. ID 40185 moved from [1025.02,2526.74,159.961]
to [1002.76,2628.87,159.032] while the team object 40195 had separate coordinates.

The read-only -Units diagnostic now prints trackedSoldier for the first locally owned
SQUAD_STORMTROOPER. It keeps the same object ID and address within the same manager
and player even when selection order changes. If that object disappears, clear the
selection for at least one sample to allow a new target. An unavailable read skips
the update. Other infantry types still require verification.

## Live tracking test

All 40 samples were valid. Samples 6–19 contained one squad. Samples 20–33
contained two. Soldier 40165 matched the selected member position in all 28
nonempty samples, including after 40174 became the first list entry. Samples
34–39 reported no target. The native self-test reproduces these transitions
using synthetic addresses. This run sampled twice per second. Target loss during combat still needs separate testing.

## Follow soldier

The desktop panel uses the same verified interactive renderer as free camera.
The observer selects a local Stormtrooper before attachment and refreshes the
selection during rendering. It aims five native units above the smoothed member
position. A confirmed empty selection, missing member, changed controller or
persistent unreadable selection ends the override. A failed read can retain
the last pose for up to 200 ms. The fixture tests geometry, smoothing, live
settings and restoration after simulated target loss. The user confirmed that Follow soldier works in a live FoC battle. Fixed bearing remains the default. Terrain collision is still open.

## Experimental automatic rotation

The debug PDB lists Position at +0xB8, Facing at +0xC4 and DisplayFacing at +0xD0.
Get_Facing_Vector at debug RVA 0x11CDB0 returns the vector at +0xC4.
Applying those relative offsets to the verified retail position (+0x78) suggests
Facing at +0x84 and DisplayFacing at +0x90. This layout is an inference.

The observer checks for finite, near-unit vectors with a horizontal component.
It prefers DisplayFacing and falls back to Facing. A valid length alone cannot
establish that a vector points forward. The angle uses atan2(Y,X) and follows
the shortest arc. Try two perpendicular moves and a reversal on flat ground.
Compare the view with the visible member, check for a constant angle offset,
and switch back to fixed bearing before stopping. Report the source label and
camera angle if the view points sideways, backwards or stays fixed.

The first live test followed position but kept a fixed rotation. A constant
unit vector can pass the length check. Follow movement now uses XY travel
after 0.75 units of displacement and retains the last travel bearing while
stationary. The candidate vectors only initialize the angle before movement.
This estimates travel direction and cannot resolve stationary turns or strafing.
The user confirmed in FoC that Follow movement rotates with the troop at the updated panel distance of 35. Stationary facing remains unverified.
