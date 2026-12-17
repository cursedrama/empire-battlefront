# Battlefront II Classic (2005) roadmap

The first playable demo is one round trip. Select a friendly Stormtrooper in FoC, enter third person, walk and turn using BF2, then return to the RTS and give the same squad an order. A second squad should keep moving throughout. Use separate windows and flat, open ground for this demo.

FoC owns the unit, simulation and accepted position. BF2 supplies the local player's view and proposed movement. Keep the [verified FoC controls](../PROGRESS.md) available independently, including the 72-unit formation limit, member switching and camera restoration. The x86 fixture and [mock protocol](protocol.md) are starting points. Concurrent status capture passed. Local ownership was observed across two unit gaps. [Soldier type, world position and body orientation](bf2-player.md#soldier-world-pose-16-december-2026) passed a live movement trial. The [active camera](bf2-player.md#active-camera-16-december-2026) passed a live infantry trial. A later player loss and reacquisition retained camera samples independently.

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
4. Manual walk uses archived FoC member 40174 samples 20–30 (46.41 units in 1.141 seconds) and the earlier BF2 pose trial windows 320–340 and 380–400 (6.874 and 6.830 units per second). The two speed ratios are 5.92 and 5.96. Their mean 5.94 is a gameplay speed estimate only. Different terrain, simulation speed and movement modes can change it.

**16 December 2026.** After BF2 restarted, both verified readers ran together. The dashboard reacquired the BF2 soldier and camera. FoC bearing 90° and BF2 yaw 155.157° gave a session rotation of -155.157°. Pitch differed by -40.56°. The resulting zero heading difference is by construction. FoC reported an empty selection during this check. The subsequent Fusion 2 trial below includes two live routes.
## Fusion 2 movement replay

The dashboard now projects BF2 movement onto the marked FoC member in world XY. Use Align view headings with infantry deployed in both games, RTS walk, then Mark starts. A marked start expires on loss of either soldier. Recheck both views after deployment. Rotation is relative to this pair of headings and must not be hard-coded across sessions.

The dashed radius uses the validated team position and yaw to transform the member's assigned local slot into world coordinates. It excludes jiggle. A missing slot suppresses the ring. It does not change any game state or constrain the preview. The Manual walk preset is for manual FoC movement. Native RTS orders produced a different speed ratio.

### First two live routes

FoC member 40165 stayed selected. The games moved at different times. Compare velocities over straight, settled intervals using each reader's elapsed milliseconds. Exclude the BF2 descent before the first flat interval. These estimates describe gameplay motion in this session. They do not establish physical scale.

| Measurement | Fit interval | Independent interval |
| --- | --- | --- |
| FoC sequence | 1200–1320 | 2600–2680 |
| BF2 sequence | 1640–1662 | 2840–2880 |
| FoC horizontal units/s | 36.771 | 36.794 |
| BF2 horizontal units/s | 7.003 | 6.945 |
| Projected FoC units/s | 36.771 | 36.471 |

The frozen fit used 5.251088 FoC units per BF2 unit and a -126.642° rotation after reflecting BF2 X. The second walk was 0.88% slower than the FoC member. The two actual turns differed by 14.752°, leaving a 19.23-unit gap after 2.031 seconds with linear interpolation. The subsequent backward leg moved at 5.272 BF2 units/s. Do not fit a second scale just to make reverse speed equal forward speed.

The full capture had maximum coordinator arrival gaps of 66 ms for FoC and 69 ms for BF2. Arrival time minus source elapsed time varied by 24 and 27 ms respectively. Absolute transport delay is unknown. Inverse conversion rotates by the negative angle, divides by scale and reverses the X reflection. Maximum round-trip error on the replay was below 1e-12 native units.

For a separate fixed-camera trial, align to the FoC bearing of 90° and BF2 yaw of 3.559°. FoC remained stationary. The three BF2 legs projected to 89.988° forward, 0.038° right and -89.939° backward. This checks handedness separately from manually matching turns. It does not retroactively adjust the independent walk.

### Reproduce a replay

Save a dashboard JSON export before the 3,600-frame history rolls over. From the repository root run the following with the capture path and inclusive sequence ranges from that export. The example ranges belong to the first capture only.

~~~powershell
node tools/replay-fusion.mjs build/fusion-three.local.json 1200:1320 1640:1662 2600:2680 2840:2880 2950
~~~

The first two intervals fit velocities. The next pair checks them. The optional final BF2 sequence extends the replay through a reversal without changing the metrics. Open build/fusion-replay.html locally. Only contiguous samples of one identity are used per interval. Samples over 500 ms apart are rejected. The offline circle is centered on the starting position because the first recording predates slot capture.

Keep steering disabled until safe handoff and release have their own checks.
## Moving formation check

The dashboard shows a read-only geometric correction when a BF2 target exceeds the assigned slot radius. The point on the circle is the nearest point to the raw target. It does not account for terrain, collision or AI orders. Target and slot use FoC XY. Both identities, matching team, valid slot and a coordinator receipt gap of at most 100 ms are required. A missing slot hides the correction. A team change invalidates the marked pair.

On 17 December 2026, FoC member 40165 stayed on team 40175 through a two-leg RTS move. BF2 remained stationary. The 351 FoC observations from sequences 6100–6450 covered 17.80 seconds. The largest gap to the preceding BF2 receipt was 51 ms. The member was farthest from its assigned slot at sequence 6241 (20.55 units) and settled 0.46 units from it. The raw target stayed fixed. It exceeded the moving radius on 267 frames. The final correction was 218.22 units and the corrected distance never exceeded 72 within 1e-9. No movement was sent to either game.

The local replay can be regenerated with a dashboard export and inclusive FoC sequence range. Use the following example with the original local capture or substitute a new export and its sequence numbers.

~~~powershell
node tools/replay-formation.mjs build/turn.local.json 6100 6450
~~~

Open build/formation-replay.html. The first matched pair is the replay origin. Each FoC sample uses the most recent BF2 observation already received. Dashboard exports supply the model. Raw captures use the first camera alignment and provisional RTS speed scale. Scrub or use Peak separation to inspect the largest member-to-slot error. Missing or mismatched frames invalidate the run. Defer simultaneous movement until the background simulation gate passes.
## Background simulation gate

**Blocked in the tested configuration, 17 December 2026.** A long FoC move by member 40165 was in progress before switching windows. Across 92 fresh paired samples spanning 11.371 seconds of BF2 foreground focus, the member and assigned slot each had exactly one position. The member and slot moved again on the first observed return to FoC. This demonstrates a movement stall. Its cause and the state of unrelated subsystems are unverified.

The [BF2 Windows activation handler](https://github.com/Gametoast/swbf2decomp/blob/0c1bbd3e555ea0e7930f9293bcb5d4b08fbdec15/src/Battlefront2/Source/pcMain.cpp#L300-L347) requests pause on deactivation when the match is loaded and pausing is allowed. Windowed mode changes minimization behavior. The [inactive branch](https://github.com/Gametoast/swbf2decomp/blob/0c1bbd3e555ea0e7930f9293bcb5d4b08fbdec15/src/Battlefront2/Source/pcMain.cpp#L482-L524) still calls the state update function. This is source evidence. The trial measured FoC movement and did not separately establish BF2 pause timing.

With the dashboard running, use tools/watch-fusion-focus.ps1 -Seconds 75. It records FoC, BF2 or other foreground labels and recent dashboard observations under build. Issue a long FoC order, switch to BF2 mid-move for at least eight seconds, then return. Repeat with both windows visible and FoC windowed. Record display mode, order progress, an independent timer or second squad and whether explicit resume was needed. Distinguish minimization from focus loss. Fresh reads alone never establish simulation progress.

For the first possession experiment, keep BF2 in front and require FoC to advance at normal speed in the background. Check host rendering separately before compositing. BF2 may pause during RTS-only play. Invalidate old motion on focus changes and re-anchor on handoff. Until verified, test mirroring with recorded BF2 paths and foreground FoC. Do not bypass input release or camera restoration.

### Windowed and frame counter trials, 17 December 2026

FoC Profile0 had Windowed enabled. Windows reported the FoC window as captioned, visible and not minimized. This does not measure occlusion. Member 40165 traveled 185.666 XY units in a foreground interval, then the member and slot each stayed fixed across 104 observations spanning 12.879 seconds while a different application had focus. Both moved upon return. Selection was lost after that first sample, so the later BF2 segment in that recording does not establish movement.

The [debug mapping](debug-symbol-mapping.md) identified separate Frame and RenderFrame fields on FrameSynchronizerClass. The pinned retail candidate at module RVA 0xB0A320 uses two adjacent counters at +0 and +4. A third candidate at +0x34 remained zero throughout the trial. Do not treat it as a reliable pause indicator.

| Trial | Interval | Simulation counter change | Render counter change |
| --- | ---: | ---: | ---: |
| Manual pause, FoC foreground | 7.126 s | 0 | 1,277 |
| BF2 foreground, FoC captioned | 8.008 s | 0 | 0 |
| FoC foreground after return | 28.636 s | 848 | 4,965 |

The counters support a distinction between an in-game pause and inactive application processing. They do not identify the specific wait condition or prove GPU presentation. No game options were changed. No supported background switch was established in the local settings or command-line strings examined.

Run the watcher from a fresh 64-bit PowerShell process with both games and the dashboard running. It prints the capture path. Use that path with the report.

~~~powershell
.\tools\watch-fusion-focus.ps1 -Seconds 85
node tools/focus-report.mjs build/focus-YYYYMMDD-HHMMSS.local.jsonl
~~~

Leave FoC running for five seconds, pause manually, resume, switch to BF2 for eight seconds and return. The report measures the longest continuous run of an unchanged simulation counter in each interval and the render counter change over that run. It splits on focus changes, unavailable clocks, resets and sampling gaps over 500 ms. The report also splits on FoC foreground flag changes when available. Do not infer background progress from an unchanging flag or a readable camera.

### FoC foreground trial

On 17 December 2026 the read-only watcher sampled the retail foreground byte at module RVA 0x9CF314. It agreed with Windows focus in all 600 samples. The pause candidate stayed zero.

| Active window | Seconds | Simulation frames | Render frames |
| --- | ---: | ---: | ---: |
| Other | 19.180 | 0 | 78 |
| FoC | 9.366 | 271 | 1632 |
| Other | 0.877 | 0 | 4 |
| BF2 | 9.264 | 0 | 0 |
| Other (one sample) | 0 | 0 | 0 |
| FoC | 35.625 | 1053 | 6105 |

Static comparison with the symbolized debug build gives these module-relative locations. Retail names are inferred from matching control flow and references.

| Operation | Debug RVA | Retail RVA |
| --- | --- | --- |
| WndProc clears / sets IsForegroundApp near audio focus handling | 0x19FD9A / 0x19FE30 | 0x60EAB / 0x60F39 |
| Main loop checks foreground | 0x19D999 | 0x5F0BB |
| Active path calls FrameSynchronizerClass::Can_Advance | 0x19DA1E | 0x5F111 |
| Inactive offline path calls WaitMessage | 0x19DEA7 | 0x5F0E9 |
| Render path checks windowed mode and foreground | 0x19DEBA / 0x19DEC5 | 0x5F421 / 0x5F42A |

The inactive path can skip simulation and wait for messages. Windowed mode can still allow occasional rendering after wakeup. The capture measured state and counters without tracing individual calls. No supported background simulation setting was identified.

Next, model simulation scheduling in a disposable offline fixture. Preserve real focus for audio, UI and input. Verify normal pacing, manual pause, suspension on switching to a third app and clean shutdown before considering an opt-in live experiment. Keep movement replay read-only.

### Offline background replay

Run `node tools/simulate-background.mjs build/focus-YYYYMMDD-HHMMSS.local.jsonl --assume-unpaused` on a known unpaused capture. The 17 December trace yielded 277 hypothetical ticks at an assumed 30 Hz over 9.264 seconds with BF2 focused. FoC actually advanced zero. This measures eligible time only and cannot verify live pacing.

The fixture counts complete ticks separately for each continuous interval with a captioned host, BF2 focus, inactive host flag, valid clocks and a tracked guest. Pause, unknown pause state, loss of focus or telemetry, and deployment changes break continuity. Stop ends eligibility for the rest of the replay. The CLI assumption fills missing pause data only. Before any live scheduling experiment, identify a reliable manual pause signal and validate it across repeated pause, resume and focus transitions.

### Tactical pause candidates

The debug LandModeClass::Is_Paused getter at RVA 0x80B4A0 reads mode + 0x99. Retail land vtable slots 0x38, 0x40 and 0x48 set, clear and read that byte. The watcher checks the active mode pointer and land vtable before sampling. During a focused 7.876 s simulation stall with 1,417 render advances, both this byte and the frame synchronizer flag stayed zero.

Debug CommandBarClass::Is_VCR_Paused at 0x212B30 compares the DWORD at +0x2968 to zero. Retail command handlers at 0x3477B0 and 0x3477C0 pass the global object at 0xB27F60 to routines at 0x31F870 and 0x31FCD0 that select zero and one respectively. The pinned watcher reads the resulting RVA 0xB2A8C8 as playback. Values outside 0–2 and failed reads produce null. Treat 2 as unverified.

In the second 90 s trial, focused stalls of 4.998 s, 4.879 s and 21.253 s advanced rendering by 893, 878 and 3,820 respectively. The 3.998 s BF2 stall advanced rendering by zero. All four showed land 0 and playback 1. Neither field reliably identifies these stops. The focus report lists individual stalls lasting at least one second. Counter patterns alone cannot establish intent. Keep the explicit offline assumption and trace the frame advance decision next.

### ESC menu and Can_Advance

On 17 December 2026 the operator confirmed use of the ESC menu. The command bar pause button remains untested. The symbolized debug Can_Advance at RVA 0x5E90B0 matches retail 0x27C5F0 called at 0x5F111. For observed mode 3 (DWORD at 0xB153F8), the retail path checks the +0x34 pause byte, then the frame rate (+0x18) and last advance time (+0x50). After the timing check, 0x27C92F tests single-step mode (+0xB0B0). If enabled without a pending step (+0xB0B1), the function returns false. Debug Is_Single_Step_Mode_Enabled at 0x11DDA0 and Step_Advance at 0x1B4B80 identify those fields. The watcher records these as advance.gates[0] and [1]. Sampling cannot rule out brief step requests between reads.

| Window and action | Seconds | Single-step | Simulation | Render |
| --- | ---: | ---: | ---: | ---: |
| FoC running | 4.746 | 0 | 141 | 814 |
| ESC menu | 4.500 | 1 | 0 | 809 |
| FoC resumed | 3.879 | 0 | 115 | 663 |
| ESC menu | 4.122 | 1 | 0 | 742 |
| BF2 after resuming FoC | 8.500 | 0 | 0 | 0 |
| FoC regained focus | 4.996 | 0 | 147 | 844 |

Last advance time held steady during both menu pauses and BF2 focus. The earlier foreground check can skip Can_Advance altogether. This is sampled evidence plus static analysis, without instruction tracing.

Run `node tools/simulate-background.mjs build/focus-YYYYMMDD-HHMMSS.local.jsonl` for timing-aware captures. The replay accepts the observed mode 3 at 30 Hz with clear scheduling gates, normal playback and valid focus and guest evidence. It excludes unavailable timing reads. Only older captures lacking advance throughout can use --assume-unpaused. The BF2 interval yielded 255 hypothetical ticks and zero actual ticks. Next compare switching to BF2 with ESC already open and with the command bar paused before considering live scheduling changes.

### Pause persistence across focus switches

On 17 December 2026 the operator used ESC, then the **Pause Battle** button without opening a menu, then left FoC playing. All three BF2 intervals had zero FoC simulation advances. The table excludes a preliminary 743 ms switch while single-step was already enabled.

| FoC before switching to BF2 | BF2 seconds | Single-step | Playback | FoC render advances | Modeled ticks |
| --- | ---: | ---: | ---: | ---: | ---: |
| ESC menu | 11.131 | 1 | 1 | 0 | 0 |
| Pause Battle | 7.366 | 1 | 0 | 1 | 0 |
| Playing | 12.510 | 0 | 1 | 3 | 375 |

Both pauses persisted after returning to FoC until resumed. The land and frame pause flags stayed zero. In this skirmish, either single-step or playback zero should prevent background scheduling. Other features may also set single-step, so the report labels the recorded state without guessing which control was used. Occasional render advances during focus loss do not demonstrate simulation progress.

The offline replay CLI now lists blocked BF2 intervals with valid counters alongside eligible intervals. The regression uses synthetic samples matching the three durations and states. No elapsed time from pauses carries into resumed play. Next exercise a disposable timed loop with a separate focus source and a stop control. Check actual tick spacing and recovery after lost telemetry before considering live scheduling.

### Real-time scheduling fixture

With both offline games and the dashboard active, run from a fresh 64-bit PowerShell session.

~~~powershell
.\tools\watch-fusion-focus.ps1 -Seconds 120 -Stream | node tools/background-fixture.mjs
~~~

The watcher still saves local JSONL. Node counts only its own ticks. It shares replay eligibility checks, requires live timing data, expires samples after 350 ms and discards missed ticks. EOF, Ctrl+C or a stop row ends scheduling. The watcher polls about every 125 ms. Focus and pause changes take effect on receipt. This can include a partial sampling period after the last eligible reading, whereas offline replay ends at that reading.

On 17 December 2026 the first attempt had stale FoC telemetry and no paired samples. Restarting the dashboard restored fresh inputs. The 120 s trial then measured 359 local ticks in 11.998 s (29.92 Hz), zero during 14.499 s of Pause Battle, and 855 in 28.531 s (29.97 Hz). Tick gaps ranged from 28.87 to 36.63 ms. Outside BF2 the fixture counted zero. FoC advanced zero simulation frames in all three BF2 intervals. A separate injected stream gap produced an expired interval with zero ticks and resumed without a burst. After the trial we added a startup freshness check, match reset recovery and 2 ms tolerance for local timestamp rounding. These changes have automated coverage for reset and skew. The next experiment should measure input transition latency and match loss with a real deployment change before connecting any scheduling decisions to FoC.
