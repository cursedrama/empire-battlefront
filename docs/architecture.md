# Architecture decision record - 001

See [current progress](../PROGRESS.md) for the latest live results. FoC supports live third-person control of one selected soldier within a bounded formation offset. The separate input preview produces diagnostic proposals only. The Battlefront guest and possession handoff remain planned.

## Native target

The installed Battlefront II executable is PE x86 (32-bit). The installed Empire at War base and expansion StarWarsG.exe executables are PE x64 (64-bit). A single in-process DLL cannot serve both. Target separate x86 and x64 adapters, with Forces of Corruption as the confirmed initial RTS host. Pin executable hashes for each supported build; fail closed on unknown versions. Do not alter game files or start network play. The browser ports are useful architecture references, not runtime dependencies.

## Ownership

- RTS host owns battlefield geometry, units, AI, objectives and authoritative simulation. The simulation remains live during possession, including resource production, reinforcement arrivals and other units' AI.
- Action guest owns local input, camera, player motion proposal and player presentation.
- Coordinator owns session lifecycle, handoff token and message routing; it does not simulate either game.
- RTS host approves possession of an existing friendly infantry unit selected from the RTS view (not a newly spawned player entity) and suspends only that unit's AI during the lease. Guest sends movement/input proposals; host validates and publishes authoritative unit position. Release, death or disconnect restores RTS control.
- Damage and other gameplay events ultimately need one authoritative host implementation with deduplication, not two independent simulations of the same entity.
- Start with one unit and a small original test scene. Do not translate or reproduce proprietary game assets.

## Runtime

     RTS process (x64) <-- named pipe --> coordinator <-- named pipe --> action process (x86)
          world/state                        lease                         input/camera
          future adapter               Node.js prototype                 future adapter

Control plane: UTF-8 newline-delimited JSON, version 1, local named pipe. Use fixed-width binary packets/shared memory later if profiling shows a need; no cross-process pointers or native-sized struct fields. One writer per ring or slot, monotonic sequence numbers, explicit little-endian layout and versioning. Transport is separate from native hooks. The development pipe is not an authentication boundary; restrict it to the current user and authenticate the session before any native integration.

FoC observations suggest Z is vertical. The proposed bridge convention uses metres, Y-up, right-handed coordinates, radians. Calibrate scale, handedness, world origin and rotation empirically for each engine. No raw cross-engine positions before calibration.

Rendering: Minecraft Ring demonstrates runtime collision proxies and depth compositing. First prove host/guest coordinate agreement in separate windows, then investigate geometry query and camera hooks. Candidate final architecture is host-rendered world plus guest player layer, aligned camera and depth-aware compositing. Native graphics API/device capabilities are not yet verified; no assumption of direct texture sharing. A fallback CPU transfer is a diagnostic, not a production renderer.

## Milestones / gates

0. The mock coordinator tests role registration, lease ownership, sequence checks and disconnect release.
1. The x86/x64 probes pass fixture tests. The pinned FoC build supports direct controller capture, native camera control and single-member tracking. See [native probes](native-probe.md) and [selection](selection-discovery.md).
2. The panel records selection, pose and formation data. Live checks verified independent movement, camera-relative steering, member switching and RTS camera restoration. See [movement](movement.md). Live guest telemetry and host-to-guest synchronization remain open.
3. Handoff: host grants one existing player-owned soldier, disables its AI, validates movement proposals and resumes AI on disconnect. Use a small original test scenario.
4. Collision: host query service and guest collision proxy approximation; verify floor, wall, slope and scale. Maintain one canonical transform.
5. Rendering: synchronize cameras; demonstrate separate layers, then correct depth ordering. Profile CPU/GPU and latency.
6. Gameplay: proxy lifecycle, event deduplication, death/respawn and RTS command handback. Only then expand scenarios.

## Confirmed gameplay direction

- Native Forces of Corruption host, native Battlefront II (2005) guest, offline single-player first.
- The player temporarily possesses an existing friendly infantry unit in third person; the remainder of the RTS simulation continues uninterrupted.
- Returning to RTS mode relinquishes possession and restores normal unit control. If the selected unit dies, the host ends the lease; the original unit must not be recreated by the bridge.

## Open design decisions

- Guest test scenario and cross-engine handoff controls. The FoC prototype uses F8 to enter or exit and F9 to switch members.
- Native SDK/toolchain and supported build hashes.
- Whether to render the guest's character layer or represent the controlled unit entirely through the host.
- How to expose collision and camera data in each original engine.

References: [Minecraft Ring](https://github.com/siddoff/Minecraft-Ring), [SWBF2O](https://github.com/adesas/swbf2o), [Empire at War Browser Edition](https://github.com/Glenn332/Empire-At-War-Browser-Edition). No upstream source code copied.
