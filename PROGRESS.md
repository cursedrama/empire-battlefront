# Empire Battlefront handoff

Checkpoint: 17 December 2026. Read [AGENTS.md](AGENTS.md) for build and test instructions.

## Where to resume

**Next session — deployment changes and timing.** Start both offline games and launch `Fusion-Dashboard.bat`. Verify fresh timestamps and an active BF2 soldier. Run the [real-time fixture](docs/battlefront-roadmap.md#real-time-scheduling-fixture) through death, respawn and a match change. Record the last valid guest sample, first blocked tick deadline, new unit epoch and first resumed tick. Check that lost telemetry stops ticking within the 350 ms freshness window and that a new deployment starts without catch-up. Repeat ESC and Pause Battle as controls. Keep this read-only.

**Current limit.** The fixture counts local ticks. FoC still suspends its own simulation in the background. The first timing attempt encountered a stale FoC reader. Restarting the dashboard restored both feeds.

### Earlier results

**Fusion 2 — read-only preview, 17 December 2026.** The [calibration and replay](docs/battlefront-roadmap.md#fusion-2-movement-replay) used FoC member 40165. A provisional 5.251088 walking ratio predicted a second route's speed within 0.88%. Its heading differed by 14.75°. A separate fixed-view forward, right and backward trial agreed with the intended axes within 0.07°. No game movement writes. Both native architectures built and all 35 tests passed with no skips.

The dashboard now displays the validated 72-unit slot radius. On reconnect, team 40175's slot was 1.03 units from the selected member. BF2 lost the old unit at sequence 176, retained camera data for 900 of the 903 intervening samples, and reacquired a new unit epoch at 1079. The old marked start cleared. Align and mark again after deployment. The [moving formation check](docs/battlefront-roadmap.md#moving-formation-check) passed across 351 paired samples. Soldier-to-slot separation peaked at 20.55 and settled at 0.46. The read-only bounded preview respected the 72-unit limit. All 38 tests passed. Concurrent movement is blocked by the [background simulation gate](docs/battlefront-roadmap.md#background-simulation-gate). FoC movement stalled for 11.371 seconds with BF2 in front. The [windowed clock trial](docs/battlefront-roadmap.md#windowed-and-frame-counter-trials-17-december-2026) reproduced the stall without minimization. Both frame counters stopped for 8.008 seconds with BF2 in front. Manual pause left the render counter advancing. The [foreground trial](docs/battlefront-roadmap.md#foc-foreground-trial) matched Windows focus in 600/600 samples. All 43 tests passed with no skips. The [offline background replay](docs/battlefront-roadmap.md#offline-background-replay) modeled 277 ticks versus zero observed. The [pause trials](docs/battlefront-roadmap.md#tactical-pause-candidates) ruled out relying on land or playback state alone. The [ESC menu trial](docs/battlefront-roadmap.md#esc-menu-and-can_advance) linked both pauses to single-step mode. BF2 focus alone left it off. All 51 tests passed. The [focus switch trial](docs/battlefront-roadmap.md#pause-persistence-across-focus-switches) verified ESC and Pause Battle persistence. Replay excluded both and modeled 375 ticks during the unpaused control. All 53 tests passed. The [real-time fixture](docs/battlefront-roadmap.md#real-time-scheduling-fixture) counted 1,214 local ticks at 29.92–29.97 Hz and zero during Pause Battle. FoC remained suspended. All 57 tests passed. Next measure transition latency and live deployment loss. Keep movement replay read-only.

**Fusion 1 — concurrent read-only telemetry verified on 16 December 2026.** Approach B is selected. Both pinned processes passed live path, hash, architecture and module checks. Two captures in the same session returned 600 valid samples per game each. BF2 reported one local view throughout. See [live observations](docs/battlefront-roadmap.md#live-observations).

The [BF2 player probe](docs/bf2-player.md) tracked one local character through two unit gaps and reacquisitions across 1,200 live samples. Both native builds and all 28 tests passed with zero skips. The [soldier transform trial](docs/bf2-player.md#soldier-world-pose-16-december-2026) verified native position and body orientation on 484 owned frames. The [active camera trial](docs/bf2-player.md#active-camera-16-december-2026) returned position, yaw, pitch and both FOV angles alongside the soldier for all 1,200 samples. Record foreground changes and a moving squad to test background simulation. Preserve the verified FoC desktop controls. No cross-engine movement has been attempted.

The [Battlefront II roadmap](docs/battlefront-roadmap.md) breaks discovery,
replay and the first live handoff into testable milestones. Continue with B3.

1. Build both architectures and run the tests in [AGENTS.md](AGENTS.md).
   Run the [read-only bf2 probe](docs/native-probe.md) against the supported
   installation. Verify the path, hash, architecture and module before
   interpreting any gameplay state.
2. Distinguish the local player from the camera. Record stationary turns,
   straight movement, a stop and a respawn. Check that a fresh session
   reacquires the correct player and rejects stale identity.
3. Compare position, heading and camera telemetry in separate windows.
   Establish axis directions, units and timing before attempting a live
   bridge. Keep process addresses local and FoC authoritative.
4. Later, test one voluntary handoff and safe return, then collision,
   rendering and gameplay lifecycle. See the [architecture](docs/architecture.md).

FoC regression checks remain available below. Cursor picking is deferred.
The current prototype retains a 72-unit movement limit and requires the
dashboard. It does not transfer AI ownership to Battlefront II.

## FoC milestone evidence

**16 December, free mouse orbit.** [Soldier camera](docs/camera-control.md#soldier-control-camera)
uses the controlled member as the pivot. Mouse movement rotates the view,
numpad movement follows the view, and F9 preserves the angles. The native
build and all 27 tests passed with no skips. Cursor-based selection is
deferred. Live orbit confirmed with two F9 switches, 10,778 verified
copies and RTS restoration. Ground clipping and edge scrolling remain
open. The first camera trial contained no movement writes.
The subsequent [steering trial](docs/movement.md#camera-relative-steering)
matched movement to the mouse-controlled bearing, switched members and
restored the camera with zero teammate drift.

**16 December, desktop hotkeys.** Keep the updated desktop panel open.
Select a stationary squad in FoC. F8 enters or exits, F9 recalls the
current member and cycles forward. [Live trial](docs/movement.md#desktop-hotkeys)
on 40176 captured five successive switches from 40174 to 40169, zero
teammate drift, final error 0.008 and verified camera restoration. The
desktop watcher now arbitrates F8 across panels. The arbitration change
passed its native ownership fixture. Port 48733 reported F8 entry active.
One exit fixture run saw zero calls. It passed in isolation and on the
full rerun (27 passed, zero skipped). Cause unknown. Last-to-first wrap and
opposite-edge click comparisons remain unverified.

**16 December, Alderaan.** [Untimed desktop control](docs/movement.md#alderaan-desktop-trial)
resumed movement at 37.312 seconds from a stable hold. Recall, automatic
return on sampled focus loss, re-entry after restart and two camera
restorations verified. Eight teammates stayed stationary in both runs.
The first selected member was roster index 8 in 40/40 read-only samples.
On team 40196 the observer bound last-listed 40186, then 40194 in a
separate session. Both camera restorations verified with zero teammate
drift. The subsequent input-poll fix for focus loss during a simulation
pause passed fixtures only. Repeat Alt-Tab while holding before treating
that case as verified. Compare opposite-edge clicks and box selection
with the read-only roster diagnostic next.

**16 December, implementation.** [Selection order](docs/selection-discovery.md#selection-order-and-intentional-entry)
now has a static explanation for the dispatcher path. The desktop picker
can request a specific selected friendly ID before entering control. Leave
First eligible selected for the baseline run. Re-enter with a different ID
only after restoration. In-session cycling was added later the same day.
Use the [session report](docs/movement.md#untimed-session-report) on exported
JSON. The native build and 26 Node tests passed with zero skips. The
desktop launcher served the updated panel on 48733 while 48732 was in use.
The REA xref request timed out. Ghidra resolved the insertion path directly.
See the live results above.

**15 December baseline.** The native build and all
25 tests passed, including camera restoration on STOP and pipe loss.
The panel reported selection 40174. Control was left off.

### Desktop regression procedure

1. Follow the [panel procedure](README.md#control-a-soldier) in an offline skirmish.
2. Walk diagonally, release for five seconds, then resume in a different direction after 30 seconds of control. Check that the soldier starts from the held position and teammates stay still.
3. Release again and press numpad 0. Measure the distance back to the original slot.
4. Walk and hold again, switch away from FoC and verify that the hold clears. Return with keys released, then press F8 and verify the RTS camera resumes.

The panel removes the timed trial's input deadline. The 72-unit radius still applies.

### Earlier trials

**Hold and recall verified in live telemetry.** [TrialHold](docs/movement.md#hold-and-recall)
held 40174 twice after release. Numpad 0 returned it both times. All eight
teammates stayed stationary.

**Extended trial verified in telemetry.** [72-unit steering](docs/movement.md#extended-steering-trial)
reached the cap diagonally and changed direction without key release.
All eight other soldiers stayed still. State 41 briefly interrupted state
42 during steering. The final neutral error was 0.06 units. Camera restored.
The radius remains bounded. Next examine steering near the boundary.

**Bounded walking verified in live telemetry.** [TrialWalk](docs/movement.md#continuous-walking-trial)
carried 40174 through the old 12-unit boundary to about 36 units in three
directions. All eight teammates held position. Release returned the soldier
to its slot and the RTS camera resumed. Unlimited walking remains untested.

**User confirmed visible independent movement** within the squad footprint
with [third-person follow and 12-unit numpad control](docs/movement.md#third-person-numpad-trial).
Soldier 82151 moved right and left and returned after release. An enemy
attacked during the test. The second run detached before confirming normal
camera resumption. Recheck early release in a quiet skirmish. Movement
outside the squad footprint and continuous walking remain unverified.
After restart soldier 40174 repeated both directions and the full timed
trial confirmed RTS camera restoration with zero mismatches.

**Numpad movement verified live.** [TrialNumpad](docs/movement.md#numpad-trial)
moved 82131 in all four directions on team 82133. The team center and
82130 stayed still. The timer released the last held direction. Next test
rotated camera bearings and diagonals. Follow integration and movement
beyond the six-unit radius remain open.

**Live milestone achieved.** [Six-unit trial](docs/movement.md#six-unit-live-trial)
on team 82800 moved soldier 82798 independently and returned it to about
0.10 units from the neutral destination. Team center and sibling 82797 held
still. Recovery states 41 and 42 occurred both ways. Next test repeatability
with other headings before connecting held input. Earlier preview-only
statements below describe pre-trial work. Normal panel preview stays read-only.

The [whole squad probes](docs/movement.md#whole-squad-observations) covered
all nine selected soldiers. Peak error was 3.52 for 82126. None reached
the four-unit threshold. Use recovery-squad and state-squad to investigate
a stop with visible separation. No independent movement trial yet.

[Recovery comparison](docs/movement.md#recovery-comparison-and-reassignment)
confirmed a live threshold of 4. Neither selected soldier exceeded 2.08
in 1314 valid comparisons. Both changed assigned slots in a separate
state trace. Next target visible separation at a choke point. Independent
recovery remains unverified and movement is preview only.

The [state trace](docs/movement.md#state-speed-and-steering) confirmed
member states 0 → 16 → 19 → 20 → 0 under a normal team order. Ghidra
shows a separate four-unit recovery threshold for a stationary parent.
Next verify recovery states 41/42 during natural displacement and compare
speed and steering against measured local errors. No movement writes yet.

The [synchronized position captures](docs/movement.md#reader-activity-during-sustained-travel)
on team 82133 found 0x62D931 pair samples in 12/12 sustained travel intervals.
A separate result-pair run had none in 17 travel intervals.

Team 82133 completed a [long move and reversal](docs/movement.md#long-move-and-reversal-on-low-relief-terrain)
with 40/40 valid independent selection samples. The position watch ran
separately from result-pair. Simultaneous caller correlation remains open.

The [retail formation trace](docs/movement.md#retail-formation-trace) now
identifies the team Service path, Rows and Dartboard assignments, the extra
Rows adjustment and an infantry desired-position reader. In one live land
session all 7,368 reader hits and 45 Dartboard writer hits ran on thread 3612.
Later paired probes matched the Rows writer and reader on thread 3612 for
two squads across a map restart. Team 40176 reversed along Y and both
members reached the Rows assignment twice. The extra X correction only
matched other locomotors. See [paired capture](docs/movement.md#paired-capture-across-a-map-restart).
The [result probe](docs/movement.md#desired-position-returns) found 156
successful samples at return 0x62BCBE on team 41653, all close to the
assigned destination. Next correlate independent position samples with
the inlined reader at 0x62D931 during sustained travel. Exclusive
ownership and assignment generation remain open. Movement remains preview only.

**Next experiment: can one selected infantry member temporarily change its formation slot while the rest of its squad keeps its orders?** No movement command has been sent by this prototype. The current preview computes destinations and records observations. The gameplay goal is temporary third-person control of an existing friendly soldier, with the RTS battle running throughout.

The disposable offset lease policy is now implemented in
`native/formation_offset.hpp` and exercised by `native/formation_offset_test.cpp`
during the x64 build. It covers bounded nonaccumulating input, reversal,
cancellation, stale identity, death and reassignment, including same-value
reassignment using a synthetic generation. This is fixture evidence only:
retail assignment generation and the owning simulation update remain unknown.
The observer and panel still issue no movement writes. See the fixture section
of [movement research](docs/movement.md) for the next read-only experiment.

Validation: native build and self-tests passed with
`-OutputRoot .\build\offset-validation`, including 26 offset scenarios.
`npm test` passed 23 tests with zero skips using the existing default-directory
native binaries. The initial default build could not replace `camera_watch.exe`
(linker LNK1104); the running process was left alone. No live movement trial
was performed.

1. Start with [movement research](docs/movement.md), then inspect native/movement.hpp, Observer::reportIntent in native/camera_observe.cpp and src/movement-report.mjs.
2. Trace when the engine assigns or overwrites BaseOffset and which simulation thread owns it. Check the team reformation and pathfinding cases. The camera callback alone does not establish a valid movement update point.
3. Extend the disposable offset fixture with engine-derived update and reassignment semantics once known. Input reversal is covered; squad reversal remains a live research case. Revalidate identity before any restoration. Never restore a stale address or overwrite a slot that FoC has reassigned.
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
