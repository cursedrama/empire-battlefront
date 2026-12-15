# Empire Battlefront handoff

Checkpoint: 15 December 2026. Read [AGENTS.md](AGENTS.md) for build and test instructions.

## Where to resume

**Next experiment: can one selected infantry member temporarily change its formation slot while the rest of its squad keeps its orders?** No movement command has been sent by this prototype. The current preview computes destinations and records observations. The gameplay goal is temporary third-person control of an existing friendly soldier, with the RTS battle running throughout.

1. Start with [movement research](docs/movement.md), then inspect native/movement.hpp, Observer::reportIntent in native/camera_observe.cpp and src/movement-report.mjs.
2. Trace when the engine assigns or overwrites BaseOffset and which simulation thread owns it. Check the team reformation and pathfinding cases. The camera callback alone does not establish a valid movement update point.
3. First simulate a bounded offset and restoration in a disposable fixture. Test idle, key release, reversing the squad, loss of focus, loss of selection, reassignment, death and disconnect. Revalidate identity before any restoration. Never restore a stale address or overwrite a slot that FoC has reassigned.
4. For a future opt-in offline trial, measure the member, team center and at least one sibling before, during and after the change. Success requires visible independent movement, no unintended team order, and return to formation. Keep the existing diagnostic preview available.
5. Defer AI handoff, input isolation and the Battlefront adapter until those observations are reliable. A formation offset alone might only allow movement near the squad.

## What already works

| Area | Evidence and limits |
| --- | --- |
| FoC camera | Direct land controller telemetry survived a full restart. Native zoom, six-axis free camera and restoration were verified in the game. |
| Selection | A live squad returned nine SQUAD_STORMTROOPER objects plus one STORMTROOPER_TEAM. Individual ID 40165 survived movement and selection expansion in 28 nonempty samples. IDs vary per session. |
| Follow soldier | Live follow, movement-based rotation and top-down mode work. Distance defaults to 50 in the panel. Overhead uses +350 Z and pitch -90 degrees. Rotation follows travel and holds at rest. Terrain clipping remains possible. |
| Input preview | Numpad 8/4/5/6 produced correct 12-unit horizontal proposals. Both roster and parent checks agreed. WASD conflicts with RTS bindings. Input is not suppressed. |
| Formation | In the 243-sample redirection capture, the base stayed [12,-12]. Error including jiggle peaked at 26.67 units during reversal and ended at 0.73. No key input changed the proposed base. |
| Bridge | The local Node named-pipe prototype exercises roles, a single possession lease, sequence checks and release. Native game adapters have not exchanged live gameplay state. |

## Addresses and conventions

For the exact pinned x64 FoC build only. RVAs are relative to StarWarsG.exe. Field offsets are relative to the named instance. Reacquire pointers after a restart, mode change or object replacement. See [build hashes](docs/native-probe.md).

| Location | Meaning |
| --- | --- |
| RVA 0xB15418 | Active mode pointer. Land vtable RVA 0x8673A0. Mode +0x18 manager, +0x330 controller. |
| RVA 0x261BD0 | Render transform setter. Observed caller return RVA 0x2D046E. Controller +0xC8 supplies the source matrix. |
| RVA 0xA16FD0 | Player manager object. Local player getter RVA 0x294A70. |
| Manager +0x1C0 | Selection lists, stride 0x48 per player. See [selection traversal](docs/selection-discovery.md). |
| Object +0x50 / +0x58 / +0x78 | ID, raw owner and native XYZ. +0x298 type, +0x2B0 parent, +0x2B8 manager. |
| Object +0x110 | Team data pointer. Roster array +0x10 and count +0x18. |
| Object +0xA8 | Locomotor data pointer, vtable RVA 0x8998B0. Base offset +0x114 and jiggle +0x12C. |
| Object +0x8C | Yaw in degrees used in the formation experiment. Earlier unit-vector hypotheses were unreliable. |
| RVA 0x62C080 / 0x41C000 | Formation projection and angle conversion. Infantry Move_To slot +0xD0 resolves to RVA 0x17DC70, which returns true immediately. |

FoC uses native Z-up coordinates. At bearing 90 degrees, forward is +Y and right is +X. The proposed bridge coordinate system still needs calibration. Compute the local input delta as proposed minus observed, then add it to the assigned base. Adding the observed lag would move the requested slot even with no input.

## Evidence for the next session

The following local export names identify historical captures. They are optional and excluded from the source repository. Representative samples live in test/movement-report.test.mjs.

- eb-controller-1797369773027.json: all four numpad directions.
- eb-controller-1797378180387.json: single move order and startup lag.
- eb-controller-1797378684422.json: quarter turn, reversal and overhead pose.

See [architecture](docs/architecture.md), [camera control](docs/camera-control.md), [protocol](docs/protocol.md) and [references](docs/reverse-engineering-references.md). Workshop distribution and permission for native hooks remain unresolved.
