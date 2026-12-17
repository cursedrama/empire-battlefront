# Battlefront II Classic (2005) roadmap

The first playable demo is one round trip. Select a friendly Stormtrooper in FoC, enter third person, walk and turn using BF2, then return to the RTS and give the same squad an order. A second squad should keep moving throughout. Use separate windows and flat, open ground for this demo.

FoC owns the unit, simulation and accepted position. BF2 supplies the local player's view and proposed movement. Keep the [verified FoC controls](../PROGRESS.md) available independently, including the 72-unit formation limit, member switching and camera restoration. The x86 fixture and [mock protocol](protocol.md) are starting points. Concurrent status capture passed. Local ownership was observed across two unit gaps. [Soldier type, world position and body orientation](bf2-player.md#soldier-world-pose-16-december-2026) passed a live movement trial. The [active camera](bf2-player.md#active-camera-16-december-2026) passed a live infantry trial. Verify camera continuity through death and respawn next.

## Approach B · Hybrid rendering

FoC renders the world and remains authoritative. BF2 renders the animated player. Fusion numbers track demos. B0–B4 below describe the engineering checks leading to the first playable demo.

| Fusion | Exit demonstration |
| --- | --- |
| 1 · Observe | Capture both games together. Verify pause transitions first, then distinguish BF2 player and view across respawn (B0–B2). |
| 2 · Mirror | Replay a BF2 walk as a FoC path preview with no writes. Compare against an independent route (B3). |
| 3 · Align | Match camera direction and pitch at multiple headings in separate windows. Check yaw wrap and projection. |
| 4 · Possess | Complete the B4 round trip on open ground with FoC rendering everything. |
| 5 · Composite | Isolate the BF2 character over FoC. Hide the duplicate host model only during composition. Restore it on failure. |
| 6 · Occlude | Test a wall, doorway and near-plane crossing. Verify depth ordering and measure frame time and latency. |
| 7 · Collide | Reproduce nearby host ground, slopes and obstacles in BF2. Cross a proxy boundary without snapping or oscillation. |
| 8 · Complete | Reconcile AI handback, duplicate events, death, respawn and interrupted transitions. |

## Fusion 1 capture

After building, run from the repository root in 64-bit PowerShell. The fixture needs no games. For live capture start an offline FoC land skirmish and BF2 single-player Instant Action, then substitute the two installation roots.

~~~powershell
node tools/fusion1.mjs --fixture
.\tools\fusion1.ps1 -EmpireRoot 'C:\Games\Empire at War' -BattlefrontRoot 'C:\Games\Battlefront II' > fusion1.local.jsonl
~~~

During the roughly 30-second run, move the FoC camera, switch to BF2, pause for three seconds, resume and switch back. Record focus changes separately. Expect 600 rows per source, FoC eye/focus changes and a BF2 pause flag transition 0 → 1 → 0. Repeat after restart. If focus changes cause automatic pauses, record them separately. A steady flag or continuing reads cannot establish simulation progress. Check an independent squad order and a moving BF2 actor before claiming background progress.

Each JSON line carries a fixture marker, source sequence, source-relative elapsed milliseconds and coordinator receipt milliseconds. Only receipt time shares an origin. A null pose is unavailable. A successful exit requires at least one valid pair received within 100 ms and both streams completing. This is a transport check only. Keep local captures out of commits.

**Static evidence.** On the pinned x86 image (preferred base 0x400000), the [Gametoast reconstruction](https://github.com/Gametoast/swbf2decomp/blob/0c1bbd3e555ea0e7930f9293bcb5d4b08fbdec15/src/Battlefront2/Source/GameLoop.cpp#L604-L614) matches the installed Pause and Resume stores to a byte at RVA 0x1a5605e. The first call in [GetLocalPlayer](https://github.com/Gametoast/swbf2decomp/blob/0c1bbd3e555ea0e7930f9293bcb5d4b08fbdec15/src/Battlefront2/Source/NetGame.cpp#L2990-L2997) reads a DWORD at RVA 0x3e668c, matching GameLoop's local view count. The reader requires one view. Neither value identifies a deployed soldier.

### Live observations

16 December 2026, pinned x64 FoC and x86 BF2, same processes for both runs. Both passed inspection. Each run returned 600 sequential valid FoC poses and 600 BF2 status samples with one local view. Times use coordinator receipt time.

| Run | FoC camera | BF2 pause flag | Largest time to nearest BF2 sample for any FoC row |
| --- | --- | --- | --- |
| 1 | 228 eye position changes | Initially 1, then 0 at 11.514 s and 1 at 15.991 s | 40 ms |
| 2 | Eye stationary | Initially 1, then 0 at 13.147 s, 1 at 19.278 s and 0 at 24.557 s | 15 ms |

Receipt spacing measures collection timing only. Neither foreground ownership nor map names were logged. The observed pause transitions support the candidate flag. They do not establish which transitions came from focus loss. A [subsequent player capture](bf2-player.md) verified local ownership in this session. Independent simulation progress and restart recovery remain open.

## B0 · Establish a repeatable offline session

1. Build and run the [baseline tests](../AGENTS.md). Record failures and skips. Launch BF2 alone in offline Instant Action. Choose one stock land map, one standard infantry class and a spawn with a straight path and recognizable landmarks. Record the choices.
2. Run the [BF2 probe](native-probe.md) with the local installation root. Confirm the pinned path, SHA-256, x86 architecture and loaded main module. Stop on mismatch.
3. Observe the spawn screen, deployed player, pause, respawn and map exit. Repeat after fully restarting BF2. Record whether the game advances while unfocused. Later repeat the focus check with FoC issuing a long squad order.

**Pass when** both launches identify the supported build and another tester can reproduce the sequence. Record background simulation as a separate result. If either engine freezes on focus loss, solve that before simultaneous control. Recorded replay can proceed independently.

## B1 · Identify the player and camera independently

### Source map for the first investigation

Start with [Gametoast's Steam decompilation](https://github.com/Gametoast/swbf2decomp), a fork of [OpenSWBF2](https://github.com/OpenSWBF2/swbf2decomp). These are reconstructed names and relationships. Record the upstream revision and compare with the pinned x86 build before treating any layout as verified.

1. [NetGame.cpp](https://github.com/Gametoast/swbf2decomp/blob/main/src/Battlefront2/Source/NetGame.cpp#L2990-L2997) resolves a local view through GetLocalIndex and Character::FindPlayer. Test view zero in offline single-player. Check whether the Character persists across respawn while the unit changes.
2. [Character.h](https://github.com/Gametoast/swbf2decomp/blob/main/src/Battlefront2/Source/Character.h#L108-L154) distinguishes remote control, vehicle and unit. For infantry discovery, flag remote or vehicle control as out of scope. Check the entity type as in [PlayerController.cpp](https://github.com/Gametoast/swbf2decomp/blob/main/src/Battlefront2/Source/PlayerController.cpp#L192-L198).
3. Trace the view separately through [CameraManager](https://github.com/Gametoast/swbf2decomp/blob/main/src/Battlefront2/Source/CameraManager.cpp), [ChaseCamera](https://github.com/Gametoast/swbf2decomp/blob/main/src/Battlefront2/Source/ChaseCamera.cpp#L139-L203) and [DeathCamera](https://github.com/Gametoast/swbf2decomp/blob/main/src/Battlefront2/Source/DeathCamera.cpp). Chase mode can select a teammate. During death or spectating, verify that a changing view target never transfers local ownership.

Cross-check build differences against [BF2GameExt](https://github.com/S1thK3nny/BF2GameExt). Use [Gametoast's Lua API](https://github.com/Gametoast/SWBF2-Lua-API) for script terminology. These are research references only. B0 and B1 require no third-party game modifications.

Continue with the [read-only x86 player diagnostic](bf2-player.md). Trace local player ownership to the current infantry instance and separately identify the active view. Compare candidate values against the following annotated observations. Keep addresses local. Record build, map, trial, elapsed time, sequence, phase, validity and native values. Label uncertain fields as candidates.

| Trial | Evidence to look for |
| --- | --- |
| Stay idle while another soldier moves past | Local position stays put despite nearby motion. |
| Look up and down, then turn in place | View pitch changes independently of foot position. Record whether body and view yaw diverge. |
| Walk forward, stop, strafe, then backtrack | Position follows the path and settles. Separate camera lag from body movement. |
| Switch first/third person if available | View origin changes while the stationary soldier stays in place. |
| Die, wait at spawn selection, then redeploy | A continuing camera cannot keep the previous soldier valid. Reacquire a new life even if storage is reused. |
| Exit and relaunch | Rediscover both sources without carrying over a previous session's identity. |

**Pass when** a second launch reproduces the observations and the diagnostic distinguishes a missing read, an absent soldier and a valid new life. If identity remains ambiguous, repeat a discriminating trial before publishing player telemetry.

## B2 · Make observations replayable

Build a guest watcher, a parser and a minimal panel trace with separate player and camera validity, age and loss reasons. Keep guest coordinates in BF2 native units. Use synthetic fixtures for reordered samples, invalid numbers, stalls, respawn and reconnect. Replay a local recording with both games closed.

**Pass when** replay reproduces the marked transitions, stale poses disappear and an old life cannot become active again. Keep raw exports out of version control. No control lease is needed for observation.

## B3 · Compare motion without moving FoC

Use each game's own starting pose as an anchor. Measure forward, lateral and vertical axes, turn sign, yaw wrap and scale. Use a known distance if available, otherwise label scale provisional. Separate maps have no shared world origin. Compare relative paths and headings using one documented transform and its inverse.

Replay a right-angle route, then check a different route with a reversal. Show the proposed FoC path beside the selected member's actual position and formation boundary. Measure sample gaps, arrival delay and drift. Use a common clock or measure clock offsets first.

**Pass when** the second route has the expected direction and scale, the transform round-trips within documented tolerance and live side-by-side observation survives focus changes. Record measured error and timing before choosing expiry and correction thresholds. Verify zero movement writes.

## B4 · Prove the handoff and return

1. Exercise the existing lease with simulated peers. Add freshness checks for a connected but stalled guest and reject proposals from a prior life or lease. Test host rejection and correction. Sequence ordering alone cannot detect a stall.
2. Verify that FoC can suspend and restore orders for just the selected member while the squad continues. Separately prove that BF2 can follow an accepted host pose without persistent drift or feedback. If either fails, retain the B3 preview and investigate that capability in isolation.
3. Start with a stationary grant and voluntary release. Then allow one short walk and turn. Anchor proposals to the grant pose, enforce FoC's formation bound and reconcile against accepted state. Reserve F8 as a candidate pending focus tests. Defer switching members during a lease.

**Pass when** the demo works twice without restarting. Also test guest exit, stalled telemetry, host target death and manual cancellation. Verify proposals stop, the RTS camera and input return, surviving units obey orders and dead units stay dead. A BF2 respawn must never silently renew possession.

## After the first round trip

Follow Fusion 5–8 above. Give host-confirmed events stable IDs. Replay duplicates and late arrivals across death, release and a new grant. Verify each effect occurs once and no unit is recreated.

Expand to other classes and maps after these checks. Record each result in [the handoff](../PROGRESS.md) with its evidence type, reproduction steps, remaining uncertainty and next experiment.
## Unified telemetry dashboard

After building, launch from 64-bit PowerShell 7 with both supported games in offline play. Enter a FoC land battle and deploy in BF2 Instant Action.

~~~powershell
.\tools\fusion1.ps1 -Dashboard -EmpireRoot 'C:\Games\Empire at War' -BattlefrontRoot 'C:\Games\Battlefront II'
~~~

Open [Fusion telemetry](http://127.0.0.1:48741/). This separate read-only panel leaves the FoC controls untouched. Stop readers ends both probes. The server also stops after three minutes without browser polling. Relaunch after a game restart. Export JSON saves the last 3,600 samples per side plus the current fit and references. Receipt gap measures coordinator arrival times. It does not estimate simulation latency. The FoC camera is the underlying controller, even during a render override. Its FOV field is raw.

1. Select a friendly Stormtrooper squad. The watcher locks the first eligible member. Clear selection before switching. BF2 reports a local player, character epoch and unit epoch. Missing or changed identity breaks the affected trace and cancels paired starts.
2. Align view headings defines a temporary zero from the current views. The arrows retain their native headings. FoC bearing runs from +X toward +Y. BF2 yaw runs from +Z toward +X. Plot BF2 as (-X,Z), so its plotted angle is yaw + 90 degrees. Rotate by FoC bearing minus that angle. Check handedness with a second turn before using the transform for control.
3. Mark starts, move each soldier in turn over corresponding straight routes, then fit endpoints. The transform subtracts separate origins, rotates the guest ground displacement and scales by the ratio of horizontal lengths. Vertical alignment is excluded. Repeat Mark starts and compare the endpoint gap on an independent perpendicular route without refitting. Fitting the first endpoint guarantees agreement there.
4. Walk estimate uses archived FoC member 40174 samples 20–30 (46.41 units in 1.141 seconds) and the earlier BF2 pose trial windows 320–340 and 380–400 (6.874 and 6.830 units per second). The two speed ratios are 5.92 and 5.96. Their mean 5.94 is a gameplay speed estimate only. Different terrain, simulation speed and movement modes can change it.

**16 December 2026.** After BF2 restarted, both verified readers ran together. The dashboard reacquired the BF2 soldier and camera. FoC bearing 90° and BF2 yaw 155.157° gave a session rotation of -155.157°. Pitch differed by -40.56°. The resulting zero heading difference is by construction. FoC reported an empty selection during this check. A matched pair of live ground paths remains open.
