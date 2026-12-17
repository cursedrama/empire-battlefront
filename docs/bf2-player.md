# BF2 local player discovery

Run the native build, then use 64-bit PowerShell in an offline Instant Action match. Start as infantry, respawn, wait on the spawn screen and redeploy. Record the map, class and timing separately.

~~~powershell
.\tools\watch-bf2-player.ps1 -GameRoot 'C:\Games\Battlefront II' > player.local.jsonl
~~~

The reader takes 1,200 samples at nominal 50 ms intervals. It requires one local view and repeats each lookup to reject changing snapshots. No camera target participates in ownership.

## Source and binary checks

[Gametoast Steam reconstruction](https://github.com/Gametoast/swbf2decomp/tree/0c1bbd3e555ea0e7930f9293bcb5d4b08fbdec15/src/Battlefront2/Source), compared with the pinned x86 executable. Globals below are relative to the loaded module. Member offsets are relative to their owning object.

| Source | Observed layout |
| --- | --- |
| NetGame.cpp GetLocalPlayer and NetComm.cpp GetLocalIndex | View zero reads the first signed index at RVA 0x1ba3d58. |
| Character.h FindPlayer | Limit and table pointer at RVAs 0x1a30330 and 0x1a30334. Character stride 0x1b0. Require the ID at +0x130 to match the bounded local index. |
| Character.cpp SetUnit, SetVehicle and SetRemote | Unit +0x148, vehicle +0x14c, remote +0x150. Exclude vehicle and remote control. |
| Controllable.cpp SetCharacter | Require the character back-reference at +0xcc and the player ID at +0xd4 to agree. |

An owned-unit row confirms reciprocal ownership only. It does not establish soldier type, health or position. A no-unit row has a validated character with an empty unit field. An unavailable row means the read or validation failed. Epochs label uninterrupted observations within this capture. Zero means absent or unverified. A failed read breaks continuity. Reused storage without an observed gap may hide a change of life. Do not use these counters as persistent IDs.

## Live observation, 16 December 2026

The same player ID (0) and character epoch (1) persisted for 1,200 samples. Reciprocal ownership passed for 880 samples. The other 320 had an empty unit field. No reads were unavailable.

| Elapsed seconds | Observation |
| --- | --- |
| 0.000 | Owned unit, epoch 1 |
| 23.281 | No unit |
| 32.453 | Owned unit, epoch 2 |
| 41.672 | No unit |
| 48.672 | Owned unit, epoch 3 |

The two gaps lasted 9.172 and 7.000 seconds. The pattern is consistent with respawn. No independent event timestamps, map or class were recorded. Verify entity type and position against a marked walk, turn and stop, then repeat after restarting BF2.
## Soldier world pose, 16 December 2026

The same watcher now emits pose alongside ownership. A null pose invalidates the previous observation immediately. To reproduce, deploy offline, hold still, walk forward, stop, turn in place, walk again, strafe and jump. Record any respawn separately.

[EntitySoldier.cpp](https://github.com/Gametoast/swbf2decomp/blob/0c1bbd3e555ea0e7930f9293bcb5d4b08fbdec15/src/Battlefront2/Source/EntitySoldier.cpp#L227-L254) and the pinned constructor establish the layout. Subtract 0x240 from the owned Controllable to reach the soldier. Validate the primary, Controllable and CollisionObject virtual tables at module RVAs 0x39d114, 0x39cf2c and 0x39d250. The initial probe incorrectly applied the getter displacement 0xe4 to the full object and rejected the transform. CollisionObject starts at +0xc. The constructor writes four rows from full-object offset 0xf0.

Read a single 64-byte matrix between ownership checks. Require finite, approximately orthonormal, positively oriented affine rows and a usable horizontal heading. The first three rows give xAxis, up and forward. The fourth gives position in BF2 native units. Y is vertical. yawRad is atan2(forward.x, forward.z), zero at +Z increasing toward +X. This describes body orientation. View and aiming angles require separate measurements.

The corrected live trial recorded 484 owned frames with valid poses, then 716 no-unit frames with null poses from 24.547 seconds onward. No subsequent deployment was observed. These are selected windows from one run, without synchronized input logs.

| Sequence | Measurement |
| --- | --- |
| 320–340 | Yaw 163.903°, travel bearing 163.910° |
| 351–366 | Turn of 87.234° with 0.0075 horizontal units of drift |
| 380–400 | Yaw 76.669°, travel bearing 76.574° |
| 420–440 | Yaw 76.669°, sideways travel bearing -13.178° |
| 440–480 | Peak Y rose 1.781 native units with 0.122 horizontal units of net displacement |

Repeat after restart and across redeployment. Check the active camera independently during vertical look and third-person transitions. Cross-engine scale and heading remain uncalibrated.
## Active camera, 16 December 2026

Run the same watcher. Hold position, look up and down, turn in place, walk, stop and toggle the view. Each JSON line includes an independent camera object or null. Discard the previous camera on null. A valid view does not imply possession.

[CameraManager](https://github.com/Gametoast/swbf2decomp/blob/0c1bbd3e555ea0e7930f9293bcb5d4b08fbdec15/src/Battlefront2/Source/CameraManager.cpp#L72-L111) supplies the single render camera. The pinned x86 build stores the manager at module RVA 0x1a30324. Check its virtual table at RVA 0x3970c8, count at +0x1c and view zero at +0x24. Recheck view identity after reading.

[RedCamera](https://github.com/Gametoast/swbf2decomp/blob/0c1bbd3e555ea0e7930f9293bcb5d4b08fbdec15/src/RedEngineFL/Graphics/RedCamera.cpp#L472-L503) uses the world matrix at +0x30. Its fourth row gives position and its negative third row gives forward. Yaw is atan2(forward.x, forward.z). Pitch is atan2(forward.y, horizontal length), positive up. Both are radians. The camera and soldier use the same world axes but opposite local Z conventions. Reject near-vertical views with indeterminate yaw.

Read effective half-angle tangents at +0x144 and +0x148. Convert each with twice the arctangent for horizontalFovRad and verticalFovRad. Check against the projection diagonal at +0xb0 and the unzoomed tangents divided by zoom. These are native lens angles before any host alignment.

All 1,200 samples contained both camera and soldier poses. Selected observations follow.

| Sequence | Observation |
| --- | --- |
| 260 to 300 | Pitch +53.02° to -55.82°. Soldier endpoint displacement 0.0175 native units. |
| 340 to 400 | Yaw -88.71° to -6.94° while nearly stationary. |
| 480 to 500 | Camera distance from soldier changed from 3.85 to 1.71. Horizontal and vertical FOV changed from 80.69° by 51.08° to 86.07° by 55.41°. |

The lens returned to the initial setting. Zoom stayed at 1 throughout. The offset change is consistent with switching perspective. View mode and input events were not logged. Repeat across deployment, death and process restart. Test a non-unit zoom separately before relying on zoom transitions.
