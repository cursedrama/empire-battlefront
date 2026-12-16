# Individual movement research

## Desktop soldier control

[Enter soldier control](../README.md#control-a-soldier) starts the native
observer with `--soldier-control ID` for the selected member. The panel
checks the selection and the observer rechecks the ID at startup. This mode
uses the hold and recall behavior below without the initial tap or timed
input window. Camera acquisition still times out after 20 seconds.

Focus loss releases the hold. Return with movement keys released and let
the squad settle before walking again. F8, Exit, or a disconnected control
pipe ends the session. The native fixture verified camera restoration on
STOP and pipe closure. Extended play in FoC remains unverified.

### Camera-relative steering

During desktop control, hold numpad 8 and rotate the mouse to steer.
The active render matrix supplies horizontal forward and right at every
movement callback. Pitch does not change walking distance. The sampled
log includes bearing and pitch in degrees. The native fixture checks a
90-degree turn while holding forward, right movement and diagonal length.
See [mouse orbit](camera-control.md#soldier-control-camera).

Live steering on 16 December 2026. While holding numpad 8, member
40174 moved from (1212.00, 3101.49) at 13.328 s to (1217.85, 3082.48)
at 13.844 s. Measured travel bearing was -72.9 degrees versus sampled
camera bearings -72.48 and -73.08. The same session switched to 40173.
All eight other members had zero measured peak drift. All 6,885 custom
copies verified and the RTS camera resumed. The final sample was a hold
31.91 units out, so this run did not verify final formation return.

### Desktop hotkeys

Keep one updated desktop dashboard open and FoC in the foreground. The
controller watcher samples F8 with camera capture, refreshes selection on
press and emits a transient event. Only the first connected dashboard
receives entry. It uses the current dropdown choice with the existing
start request. No key events are stored for replay. The observer checks
F8 independently for emergency exit. Release each key before pressing
again. Keys are observed, not suppressed. Native FoC bindings may also run.

F9 requests one switch while armed. The observer stops supplying movement,
waits for released movement keys and 300 ms in state 0 within 3.9 units
of the original destination, then checks the same team, manager, roster,
outgoing identity and next locomotor. The outgoing member becomes the
stationary reference at its settled position. Input rearms through the
usual one-second baseline. Focus loss cancels a pending switch. A ten-second
timeout checked at movement callbacks ends control. F8 remains available.
The original capture order wraps. No team orders are issued.

The 16 December hotkey trial on team 40176 began with 40174. The first
hold was 9.29 units out. The observer switched to 40173, 40172, 40171,
40170 and 40169 in one session. The last soldier recalled from 33.86
units to 0.0077. Peak measured XY drift across the eight non-controlled
members was zero. All 10,409 custom copies verified, with restoration,
zero errors and clean detach. This run did not exercise wraparound.

After the run, a per-process named event was added so only one updated
desktop watcher can offer F8 entry. Other watchers retry once per second.
The native self-test checks exclusive acquisition and transfer after close.
Look for F8 entry active in the panel log.

### Untimed session report

After exiting, export panel JSON. Run node tools/soldier-report.mjs PATH
with the export path. Each retained native launch starts a separate table.
The observer logs the first sampled movement callback at zero milliseconds,
then samples at roughly 500 ms and on key, recall or status changes. XY
and error are actual position and horizontal distance to the unmodified
formation destination before the override. Peak drift covers the other
validated squad members since binding. The panel retains 2,000 log lines.
Export promptly. A missing launch or interval limits what can be concluded.

Walk diagonally, hold at least five seconds, then resume in a different
direction after 30 seconds. Keep the second leg going for several samples.
For each input phase, travelAfter30 is the greatest XY displacement from
its first sample strictly past 30 seconds. A gap above one second breaks
the phase. Compare xy in the raw samples across release and resume.
Check maxTravel during hold, then recall and watch endError settle. Walk
and hold again, switch away, return with keys up and check for an unfocused
sample with hold cleared. Rendering may pause while unfocused. Missing
samples cannot establish that the hold cleared. Check F8, re-enter, exit
via panel and inspect each restoration summary and the visible RTS view.
The report is descriptive and cannot attribute motion to input by itself.

### Alderaan desktop trial

16 December 2026, pinned retail build, team 40175, member 40165. The
first diagonal (keys 9) reached 71.97 units. Sampled hold from 18.469 to
37.250 seconds had zero measured drift. Opposite input (keys 6) started
at 37.312 seconds at the same reported XY (1158.87, 2591.32) and crossed
143.75 units to the other side of the radius. The second hold lasted at
least 8.125 seconds. Recall at 50.687 seconds returned to 0.13 units.
Eight teammates had zero measured peak XY drift. The observer recorded
19,105 verified custom copies, restoration and clean detach. The user
confirmed movement and the visible RTS camera return. A 9.2-second gap
after recall means this run cannot verify focus loss during a hold.

After a map restart, a fresh session bound 40165 again. The sampled hold
at 69.51 units ended with focus=0, armed=0 and hold=0 at 12.765 seconds.
After a gap of about 20 seconds the soldier returned to 0.088 units with
movement still disarmed. The user confirmed automatic return. Later input
moved the soldier again. All eight teammates stayed still. All 5,829
custom copies verified and the RTS camera was restored. This demonstrates
release when a movement callback observes focus loss. Switching away
during a complete pause in callbacks remains a separate case. In fact,
the same session showed hold=1 on both sides of a later 19.609-second
gap. There is no foreground sample inside that interval.

After these runs, the independent input poll also clears the local
baseline, arming and hold on focus loss. This can run between movement
callbacks. The native fixture checks that held keys cannot resume control
until released. This addition has not yet been verified live. Repeat the
Alt-Tab experiment while holding and check the log for the focus poll
message, or a focus=0 callback, then verify neutral recovery on return.

## Hold and recall

With the third-person setup below use -TrialHold alone as the trial switch.
Select one stationary friendly squad, enable Num Lock and tap numpad 8.
Wait two seconds after follow begins. Move with 8/4/5/6. Releasing movement
captures actual world XY once, within the 72-unit limit. A new direction
resumes walking. Numpad 0 clears the hold and yields to FoC's formation
destination. Release all keys before moving again. The hold only lasts
during the input window. Timeout or loss of eligibility stops supplying
the override. The older walking trials still return on release.

Live team 40176, target 40174. After left movement the soldier held
50.19 units from neutral for 6.20 seconds. After right movement it held
70.17 units away for 1.44 seconds. Neither hold showed measurable XY drift.
Numpad 0 recalled the soldier to within 0.12 and 0.11 units respectively.
Peak measured drift for the eight other soldiers was zero. All 12673
custom camera copies verified and the RTS camera resumed. The sampled
CSV keeps every tenth target record and changes in hold, recall, movement
mask, arming or state. No live interruption test was performed in this run.

## Extended steering trial

Use the walking instructions below with -TrialWalk -WalkRadius 72.
The default remains 36. The extended trial allows about 30 seconds of
input and nine seconds for return. It clamps the target vector radially.
Near the limit an outward diagonal can slide along the boundary.

Team 40176, member 40174, thread 3612. Holding 8+4 moved the soldier
50.91 units left and 50.91 forward, reaching 72 units from neutral.
In a separate leg the input changed directly from 8 to 8+6 at a radius
of 28.31. State went 42 → 41 → 42 over 78 ms without idle or key release.
XY went from (897.823,3100.67) at the turn to (937.962,3131.86) on
release. Final error was about 0.06 units. All eight other soldiers
had zero measured XY drift and the team center stayed fixed. All 11891
custom camera copies verified and the RTS view resumed. These results
establish held-input steering with a short native turn, not uninterrupted
forward speed. The local sampled CSV retains every tenth target record
and key, armed and state transitions. Key bits 1/2/4/8 map to 8/4/5/6.

## Continuous walking trial

Use the third-person instructions below with -TrialWalk instead of
-TrialFollowPad. Select the complete idle friendly squad. After startup,
hold a direction for three seconds and release. The desired XY is the
member's observed position plus a normalized 12-unit lead, clamped to
a 36-unit radius around FoC's current neutral destination. Blocked motion
does not accumulate. Release restores the unmodified destination. The cap
limits the proposal. Actual position can overshoot slightly. The observer
records the other members' peak horizontal displacement from initial selection
and stops shifting if any exceeds 0.5 units. FoC retains their AI and orders.

Team 40176, member 40174, thread 3612. Peak radii were 36.07 left, 36.00
right and 35.95 forward. State 42 continued past 12 until the end of each
outbound leg. Return errors were 0.12, 0.04 and 0.08 units. All eight
other members had zero measured XY drift. The observer verified 10939
custom camera copies, normal view restoration and clean detach. These are
telemetry results. Continuous direction changes and diagonals need live checks.

## Third-person numpad trial

With the build below, run the following in an offline land skirmish.
Stop existing follow or camera observers first. Select one idle friendly
squad and tap and release numpad 8 with Num Lock on to begin within 60 s.

~~~powershell
.\tools\watch-foc-camera.ps1 -GameRoot $gameRoot -FormationBuild .\build\formation-study -TrialFollowPad
~~~

The camera follows the bound target at fixed bearing 90, distance 36,
height 15. After the camera changes leave keys up for two seconds. Hold
6 or 4 for three seconds and release. Watch the target relative to its
neighbors. 8 and 5 move forward and back. About 30 seconds of input are
available, then five seconds for return. The temporary destination is
12 units from neutral, including diagonals. The observer uses separate
render and movement execution sites in one session and requires recent
verified camera copies before shifting the target.

Team 82153, soldier 82151, sibling 82150, thread 3612. First run verified
10633 custom copies and normal camera restoration. A short press produced
only 0.08 units of travel. In the second run target X reached 3773.68 and
3749.66 and settled at 3761.67 after each release. The user saw one soldier
move within the squad and reported an enemy attack. The observer verified
6292 custom copies and detached cleanly but did not observe the next normal
frame. Two later render checks saw no calls. Cause unknown. The revised
early stop path allows up to two seconds for restoration confirmation.
Retest that path in game. Telemetry alone cannot confirm visible movement.

After map restart team 40176, member 40174 and sibling 40173 completed
the full timed window. Target X reached 1252.00 and 1228.05 and settled
at 1240.06. Team and sibling stayed fixed across 1245 target observations.
All 11377 custom copies verified, followed by confirmed normal camera
restoration and clean detach. Early interruption remains a separate test.

## Numpad trial

Use the six-unit build below with -TrialNumpad in place of -TrialSix.
Select one stationary friendly Stormtrooper squad in offline land mode.
Leave follow/free camera off and Num Lock on. With FoC focused, tap and
release numpad 8 within 60 seconds to start. This tap only starts the
observer. Leave keys up for two seconds for a neutral baseline, then hold
8/4/5/6 for forward/left/back/right relative to the RTS camera. Diagonals
are normalized. A held direction shifts the temporary destination six units
from neutral. Release to let FoC return the soldier. The input window lasts
9.5 seconds after baseline within a 15-second observation budget.
The trial does not suppress game bindings. The initial two timed runs
armed but registered no keys and wrote nothing, prompting the start tap.

Live start-tap run on thread 3612, team 82133. Soldier 82131 moved from
neutral destination (3728.72,3865.03) toward +Y, +X, -Y and -X for keys
8, 6, 5 and 4 respectively. Observed excursions relative to neutral were
5.92, 5.85, 5.85 and 5.54 units along those axes. The first three returned
on release. The timer expired with 4 held and the soldier returned to
neutral at printed precision 719 ms later. Team center and 82130 were
unchanged across 709 target samples. There were 251 shifted outputs and
166 final neutral samples. No skips or errors, cleanup OK. Follow was off.

## Six-unit live trial

Pinned offline land session, thread 3612, team 82800, target 82798, sibling
82797. The explicit -TrialSix switch uses the result-pair return site.
It changes only the X float in validated temporary outputs for the bound
target, leaving the assigned base and team orders alone. After a one-second
baseline the destination shifts six units along world X away from team
center. The pulse ends after 80 successful outputs or two seconds, whichever
comes first. Subsequent calls use the engine's freshly computed destination.
No saved slot is written back. The mode requires foreground focus, stationary
parent state 22 and valid selection. Keep the squad selected and stationary
for 15 seconds. Ctrl+C stops observation. Use only in an offline land skirmish
with follow and free camera stopped. Each invocation is a separate live trial.

~~~powershell
.\tools\build-native.ps1 -OutputRoot .\build\formation-study
.\build\formation-study\x64\camera_observe.exe --trial-self-test
.\tools\watch-foc-camera.ps1 -GameRoot $gameRoot -FormationBuild .\build\formation-study -TrialSix
~~~

| Phase | Tick ms | Target XY |
| --- | ---: | --- |
| First shifted result | 71003093 | 859.902, 860.490 |
| Idle at displaced slot | 71003859 | 853.639, 861.320 |
| First unshifted result after pulse | 71004468 | 853.639, 861.320 |
| Idle after return | 71005218 | 859.489, 861.326 |

The neutral destination was (859.590, 861.327). The shifted destination was
(853.590, 861.327). Peak travel from start was 6.318 units. Final error
from neutral was 0.101 units. Both legs showed 0 → 41 → 42 → 0. The team
center and tracked sibling showed zero displacement at logged precision.
There were 80 verified shifted outputs and 407 subsequent neutral observations
counted by the pulse policy. Cleanup succeeded with zero skips or errors.
This single run demonstrates temporary movement at rest. Other squad members,
obstacles, sustained input and moving-team control remain untested here.

The desktop WASD preview checks the four keys on each follow sample and reports changes immediately while
following a selected member. A normalized XY direction gives diagonal and axial
proposals the same length. Z is copied from the member. This is a diagnostic
destination without terrain or path validation. The observer only reports it
to the panel. FoC retains movement and AI control.

## Why orders are disabled

In the Petroglyph debug build, GameObjectClass::Move_To_Position (RVA 0x714640)
gets the parent container (0x172A50). When the parent has team behavior 0x16,
the function recursively calls Move_To_Position on the parent before continuing
the member path. The two boolean parameters are forwarded. Neither guards that
recursive call. Stop_Move_To (0x715380) removes the object from movement
coordinators. Stopping movement alone does not establish independent control.

Retail Move_To registration points at 0x57E520. Its code includes a team branch
that iterates members using 0x405300 and 0x4052D0. The latter reads the owning
object through behavior +0x28, then team data at object +0x110. The array pointer
is at data +0x10 and count at +0x18. This branch does not establish which specific
orders reach the parent during ordinary gameplay.

## Live checks

The inspector compares a selected member address with the selected teams'
rosters. It also tests candidate parent and manager pointers at +0x2B0 and
+0x2B8, inferred from the debug layout relative to Type. A bare ID means
parent only, (roster) means roster only and (both) means agreement. Unknown
or conflict needs investigation. Adding a second squad should retain the same
member and team. Verify the proposal moves in the expected direction as the
camera turns. Test focus loss and deselection.

Next, verify an independent movement path and the conditions for returning
the member to formation before enabling live commands.

## Live preview result

Soldier 40194 matched team 40196 through both parent and roster checks in
95 of 95 samples. Of 90 focused samples, 43 were idle, 17 W, 15 A and 15 S.
The proposals shifted by approximately 12 units along +Y, -X and -Y respectively.
No D proposal was recorded before target loss. The cause is unknown.
Preview key transitions are now logged before selection validation. A key
transition alone does not count as a valid movement proposal.
The user confirmed that W, A, S and D all have FoC bindings. Preview defaults to numpad 8/4/5/6 with Num Lock on. It leaves all game commands active. A missing D sample alone cannot identify the cause of selection loss.

## Live numpad preview

With the camera fixed at 90 degrees, soldier 40165 stayed associated with
team 40175 by both parent and roster checks at every logged transition.
From (1108.16, 2540.84, 160.132), 8 proposed +12 Y, 4 proposed -12 X,
6 proposed +12 X and 5 proposed -12 Y. Z stayed constant. Each release
returned to idle and focus loss cleared the input. The capture ended during
follow. This verifies input proposals only. Independent movement remains open.

## Formation-relative movement preview

The debug LandTeamInfantryLocomotorBehaviorClass::Move_To (0x107D370)
checks its owner and returns true without consuming the destination. The
retail infantry primary vtable (0x8AF8D0) at slot +0xD0 points to 0x17DC70,
which simply returns true. Avoid interpreting that return value as motion.

The debug Get_Desired_Position (0x107E270) combines the parent position
and heading with the member base and jiggle offsets. Retail code at 0x62C080
projects XY displacement onto the parent's facing and perpendicular axes.
The conversion at 0x41C000 reads yaw in degrees at facing +8. The earlier
unit-vector interpretation is unreliable. Team yaw at +0x8C is a proxy for
the locomotor's effective heading, which may differ during a turn.

During Preview movement, when both membership checks agree, the observer
checks the locomotor pointer (+0xA8) and vtable (0x8998B0), then samples the
XY base (+0x114) and jiggle (+0x12C) offsets. The panel exports the latest 600
samples as formationTrace. The two errors are XY distances from the observed
local position to the base slot and to the base plus jiggle. The proposed
slot is a projection only. No AI, formation or destination values are changed.

Live check: enable Preview movement while following one member. Stand still,
move the squad using a normal RTS order, turn, then let it settle. Try a
numpad direction and export. Compare both errors at rest and during turns.
A missing or rejected field is not a zero error. No retail write path has
been verified.

## Single-order capture

Soldier 40194 and team 40196 matched both membership checks on 184 samples.
The assigned base stayed at [0,12]. The user issued one move order without a
mid-movement redirection. Team yaw changed at sample 47 on departure. Error
including jiggle peaked at 6.81 units at sample 52, then settled to 0.28.
The trace does not measure an in-motion reversal. The exported preview now
retains the observed projection and separately computes proposedBase as the
assigned base plus the requested displacement. This avoids incorporating
startup lag into a proposed formation change. No game orders are issued.

## Live redirection capture

All 243 formation samples paired member 40165 with team 40175 through both
checks. With no directional input, the assigned and proposed slots stayed
[12, -12]. The team heading went from 92.45 degrees through zero to 1.44,
then reversed and settled at 181.33. The observed local position diverged
from base plus jiggle by up to 21.83 units during the quarter turn and
26.67 during the reversal. The error stayed below one unit from sample
203 onward, ending at 0.73. Use the assigned slot as the neutral reference.
This trace does not establish whether the engine accepts independent offsets.

The final render pose had the same XY as the member, 350 units above it,
with pitch -90 degrees. Follow was still running when the file was exported.

## Disposable offset ownership fixture

`native/formation_offset.hpp` models a temporary XY offset lease without process
access. `native/formation_offset_test.cpp` runs during the x64 native build.
Each proposal is relative to the captured assigned base, with a 12-unit radial
limit; repeated input does not accumulate and reversing input crosses the
neutral slot. Key release, focus loss, selection loss, disconnect and explicit
stop restore the captured slot only while identity and the last written value
still match. Death, membership loss, changed member/team/locomotor, engine
overwrites and changed assignment generation abandon ownership without writing.
Invalid proposals release an owned offset. The fixture exercises both stale
updates and direct stale restoration, including a reassignment with the same
numeric offset (the ABA case).

The generation is a **synthetic fixture requirement**, not a discovered engine
field. Comparing addresses, IDs and offset bytes alone cannot detect all slot
reassignments. No adapter may treat these checks as sufficient for live writes.
A future adapter must observe assignment ownership and serialize validation and
mutation with the simulation update. The model does not simulate locomotion,
pathfinding, team turning, or engine thread scheduling. Existing geometry tests
cover projection across yaw changes; neither fixture proves physical movement.

## Retail formation trace

REA opened the pinned x64 PE and returned the expected SHA-256. Local Ghidra
headless analysis used a code image verified byte-for-byte at PE file offset
0x400, loaded at 0x140001000. The following static matches use retail disassembly,
RTTI, and the official debug PDB and jump thunks. All addresses below are RVAs.

| Role | Retail | Debug |
| --- | --- | --- |
| LandTeamContainerLocomotorBehaviorClass Service | 0x5AD690 (table 0x8A3630 +0x30) | 0xE48870 |
| Map_Team_Members | 0x5AC120 | 0xE4A7B0 |
| Rows (type +0x1684 equals 0) | 0x5AC970 | 0xE4A960 |
| Dartboard (value 1) | 0x5AC2A0 | 0xE4B3E0 |
| Infantry Service | 0x62CA10 (table 0x8AF8D0 +0x30) | 0x107D090 |
| Infantry GOM_Post_Load_Fixup | 0x62C080 (slot +0x58) | 0x107CF00 |
| Infantry Get_Desired_Position candidate | 0x62C180 | 0x107E270 |

Container Service calls the mapper at 0x5AD87B, 0x5ADA00 and 0x5ADAE3.
Other calls at 0x5AD2F8 and 0x5AE7A1 remain to classify. The mapper can
skip similar directions using the prior mapped axis (+0xD8) and mapped flag
(+0x2A4). Successful mapping updates both. Neither counts assignments.
The post-load fixup projects actual displacement back into the base and zeros
Z. Its slot explains why that projection alone is weak evidence for normal turns.

Both mapping paths enumerate members via 0x4052D0. Rows can visit a member
again to add an X correction while storing Y and Z back unchanged. Treating
the first store as a completed assignment would race this adjustment. The
reader combines base and jiggle and obtains facing via virtual slot +0x1F8.
For a future trial investigate a temporary contribution to the computed XY
destination on the validated member's simulation update. This could avoid
restoring persistent slot data. First check consumer lifetime, other readers
(including 0x62D931), path changes and actual thread ownership.

### Offline thread capture

Build with `.\tools\build-native.ps1 -OutputRoot .\build\formation-study`.
Stop follow/free camera and other debuggers. In an offline land skirmish run
each mode separately in the same process, replacing read with the desired mode.

~~~powershell
.\tools\watch-foc-camera.ps1 -GameRoot $gameRoot -FormationBuild .\build\formation-study -FormationProbe read
~~~

| Mode | Instruction sampled before execution | Locomotor register |
| --- | --- | --- |
| read | 0x62C268 base X load | RCX |
| layout0 | 0x5ACE8C Rows X store | RAX |
| adjust | 0x5ACFAF Rows X correction | RCX |
| layout1 | 0x5AC7EB Dartboard X store | RAX |

Each five-second sample uses the existing execution breakpoint and cleanup
path. It pauses briefly on each hit and requests no gameplay writes. Ctrl+C
ends sampling. Record the map, process session, mode and action. Repeat at
idle, on movement, turning, reversal and path diversion. Compare thread IDs
with locomotorMatches greater than zero. Require cleanup=ok and zero errors
and skipped threads. Exit 3 includes no matches, which is inconclusive.
Counts span all matching locomotors. Hits precede instruction completion.
Even consistent IDs cannot establish exclusive ownership or identify the
selected soldier. Correlate member, sibling and team in a later targeted
trace before trying movement.

### First live thread capture

Pinned retail land session PID 32620, separate five-second windows in order.
Map and player actions were unrecorded. All four probes reported cleanup=ok,
zero errors and zero skipped threads.

| Mode | Hits matching locomotor vtable / total | Thread |
| --- | --- | --- |
| read | 7368 / 7368 | 3612 |
| layout0 | 0 / 0 | unknown |
| layout1 | 45 / 45 | 3612 |
| adjust | 0 / 0 | unknown |

The observed Dartboard stores and desired-position reads shared one thread
in this process. No member IDs were sampled. Rows remains inconclusive.

### Paired capture across a map restart

Append -pair to any mode above, for example `-FormationProbe layout0-pair`.
Select one friendly Stormtrooper team. Each invocation binds the first two
eligible selected members afresh. Compare printed IDs across runs. A sampled
hit must match one bound data pointer. The observer rechecks the manager,
team, both objects, owners, parent links, rosters and locomotors before
printing all three positions. Reader output is limited to one sample per
member per 250 ms over five seconds. Writer windows last 15 seconds.
An invalid sampled pair ends capture. Missing hits alone do not establish
deselection. Success requires samples for both soldiers and clean coverage.

Before restart, team 40196 members 40194 and 40193 each produced 12 sampled
reads and one Rows X store hit on thread 3612. None of 123 Dartboard hits
matched them. After restart in PID 32620, one bind failed and one capture
lost validation after one sample each. It detached cleanly. Cause unknown.
Fresh runs bound team 40176, target 40174 and sibling 40173 on thread 3612.

| Window | Global hits | Target / sibling samples | Team Y |
| --- | ---: | ---: | --- |
| Initial read | 3853 | 14 / 14 | 2597.57 |
| Rows adjustment | 2 | 0 / 0 | unknown |
| Rows assignment | 26 | 2 / 2 | 2597.57 then 2757.37 |
| Follow-up read | 9544 | 19 / 19 | 2637.57 |

Both members reached the Rows X store at ticks 68442062 and 68447359.
Their order swapped between passes. All four windows had zero skipped threads
and errors and clean detach. Team displacement reversed along Y. Exact order
timing and map name were unrecorded. The global adjustment hits cannot be
attributed to this pair. Separate windows cannot prove ordering within a tick.

Retail disassembly shows direct calls to 0x62C180 at 0x62BCB9, 0x62C530,
0x62CE51 and 0x62D20C. In infantry Service, 0x62CE11 supplies a local
output buffer at RBP-9, separate from the current position at RBP-0x19.
0x62CE56 tests AL for success. The successful path also calls 0x62D190,
which contains the 0x62D20C call. A second computation could supersede the
first.

### Desired-position returns

Use `-FormationProbe result-pair` for 15 seconds with the same build and
selection as above. At 0x62C3A7, before restoring RSI and RDI, the probe
filters AL=1 and behavior owner (RDI +0x28) against the pair. R11+8 holds
the return address. RSI must match the caller's stack output at RBP-0x29
(0x62BCBE or 0x62D211), caller RSP+0x20 (0x62C535), or RBP-9 (0x62CE56).
Sampled results require finite XYZ and fresh pair validation. Sampling is
limited separately per member and return address to once per 250 ms.
In this mode locomotorMatches counts successful pair-owner hits with a
matching cached data vtable before sampling. Calls counts all exits.

PID 32620, thread 3612. The initial team 40176 validation failed and the
probe detached. Three clean windows on team 41653 (41644 and 41645) yielded
274, 680 and 244 matching hits and 36, 88 and 32 sampled results respectively.
All 156 samples returned to 0x62BCBE. Horizontal distance from desired to
observed was approximately 0.34 to 0.67 units using printed coordinates.
The first window had two distinct team centers and the others one each.
The team changed location between windows. Sustained travel was not captured.

At 0x62BD10 and 0x62BD1F this caller subtracts current XY from desired XY,
then squares components and compares distance. It compares another XY distance
at 0x62BE00. This supports a proximity check. No direct movement effect has
been shown. Next sample team motion independently of successful exits and
compare the inlined base reader at 0x62D931 during travel. A gap in result
samples alone cannot distinguish inactivity from another movement path.

### Long move and reversal on low-relief terrain

The independent -Units watch captured 40/40 valid, nonempty samples at
nominal 500 ms intervals for team 82133, soldier 82131 and sibling 82130.
The team went from XY (3061.89,3587.37) to about (3340,3800), paused,
then returned to (3125.39,3658.42). Summed XY segments measured 607.34,
609.66 and 611.30 units respectively. Team Z ranged from 21.49 to 22.81.
This is a normal squad order baseline. Earlier separate result-pair windows
sampled only three team centers. No simultaneous caller attribution is possible.

### Reader activity during sustained travel

Run `-FormationProbe inline-pair` and `-FormationProbe result-pair` separately
with one selected squad. Each mode now polls positions independently every
500 ms for up to 15 seconds. A failed poll prints unavailable. Pair events
still require fresh identity checks. At 0x62D931 RSI points to locomotor
data. The code loads base XY, adds jiggle and compares against local offsets.
Event samples are limited to one per member per 250 ms (per caller for results).

On team 82133, members 82131 and 82130, both windows returned 30 valid
position polls, no gaps, thread 3612, clean detach and no skipped threads or
errors. Group sampled events by consecutive position ticks [start,end).
Use team XY displacement above 10 native units per interval to isolate
sustained movement from settling in these captures.

| Separate window | Pair samples | Travel intervals with pair samples | Samples during travel |
| --- | ---: | ---: | ---: |
| Inline base read | 54 | 12/12 | 46 |
| Successful desired-position exit | 48 | 0/17 | 0 |

All 48 results returned to 0x62BCBE near stopping or at rest. The inline
reader is the stronger travel candidate. These windows cover different
maneuvers and establish correlation only.

### State, speed and steering

Use -FormationProbe state-pair with the same wrapper and build. Start
stationary, give a short order behind the team, then let it settle. This
15-second probe observes infantry Service at 0x62CB09 immediately before
0x559250 stores EDX into locomotor +0x48. State numbers below are decimal.
Speed is WalkSpeed (+0xEC), sampled before the member update, in native
units. The official debug LocomotorDataPackClass inventory names both fields.
The probe also reads five consecutive floats from RVA 0xA4430C.

Two live windows on team 82133 each gave 445 samples per member on thread
3612, with clean detach, no skips and no errors. The first caught stopping.
In the second both 82131 and 82130 followed this sequence.

| Team state | Member transition | Observation |
| --- | --- | --- |
| 22 | 0 held | Both speeds zero |
| 16 | 0 to 16 | Turn from about 175 degrees at zero speed |
| 19 | 16 to 19 | Team speed 0.078, member speed 0 then 0.078 next sample |
| 20 | 19 to 20 | Team 1.248, members 1.248 and 1.28461 before slowing |
| 22 | 20 to 0 | Team stopped, members at 0.078 then zero |

Static interpretation from retail Ghidra and disassembly, with measured
tuning values 1, 10, 10, 0.5, 4 in both windows:

- Service copies parent states 16, 19 and 20. For parent 0, 21 or 22 it
  calls 0x62BBF0 instead. That routine checks parent and mapping conditions
  including +0x2A4 and obtains the desired position at call 0x62BCB9.
  Below 4 XY units it normally returns idle, with a continuation test for
  existing state 42 based on predicted distance and speed. At exactly 4
  it returns 42. Above 4 it chooses 41 when absolute facing error exceeds
  half the turn limit from 0x62C3D0, otherwise 42. These appear to be
  recovery turning and recovery walking. Neither occurred in these windows.
- In the 0x62D931 path, let x and y be base plus jiggle minus current local
  position. For abs(x) <= 1, requested speed equals team speed. Otherwise
  let t = min(abs(x)/10,1). Positive x blends team speed toward the member
  maximum by t. Negative x scales team speed by (1 - t*t). State 16 requests
  zero. 0x62D520 clamps the request and steps WalkSpeed toward it using
  virtual slots +0x2D8 and +0x2E0 before storing at 0x62D5F5.
- Lateral error selects a signed perpendicular to the travel direction.
  The blend toward it is min(abs(y)/10,0.5). A mode-dependent adjustment
  can follow at 0x509810. Facing is derived at 0x20ACD0. After 0x5AD5A0
  the code uses member yaw and WalkSpeed to propose XY to slot +0x2F8
  at 0x62DC56. The blend is a vector weight, not an angle in degrees.

The measured normal
start followed parent state changes and does not prove a member can initiate
movement independently. The speed formulas have not been fitted to live
per-tick errors.

### Recovery comparison and reassignment

Three further state-pair windows for team 82133 yielded 444, 420 and 426
samples per soldier. Neither soldier entered 41 or 42. In the first window
82131 changed base from [0,12] to [0,-12] and 82130 from [-12,0] to [12,0].
Restoring the old base across that remapping would overwrite a team decision.
The final window included 0 → 19 → 20 → 0 without a separate state 16.

Use -FormationProbe recovery-pair for a 15-second comparison trace. At
0x62BD41 the probe recomputes XY distance from current (RBP-0x39) and
desired (RBP-0x29) stack positions, reads threshold RVA 0xA4431C and logs
current state before the decision. A gap during ordinary travel is expected.
This is a sampled comparison, not a trace of the subsequent return value.

One run stopped on pair validation loss and detached cleanly. Two fresh
windows on thread 3612 gave 213 and 444 samples per soldier, zero errors
and clean detach. Team XY changed from (3535.95,3901.37) to (3374.49,4083.93)
in the first window. All 1314 comparisons were below 4. Peak distances
were 2.07513 for 82131 and 1.99349 for 82130. Only states 0 and 20 appeared.
Obstacle contact was not verified. Next capture a visibly separated member
at a choke point and check for above-threshold comparisons followed by 41/42.

### Whole squad observations

Use -FormationProbe recovery-squad or state-squad with the same build and
one selected friendly team. Each 15-second window binds selected infantry
with matching roster and parent. Check the printed count against the squad.
The observer rechecks identity on each matching hit. It prints first samples,
state changes or threshold crossings, recovery samples and per-member totals.
The comparison and state windows are separate. Recovery sample counts include
either current or requested states 41/42 in state mode, current only in
comparison mode. A peak is the largest observed horizontal error.

Team 82133, nine members, four clean windows. Two comparison runs returned
444 and 103 checks per soldier. The highest error was 3.51774 for 82126
in the first run. The second peaked at 2.31376 for 82125. Two state runs
returned 443 observations per soldier each, including travel, stopping and
departure in the second. No sampled recovery. Obstacle contact is unknown.
Next target a stop with one member visibly separated. Avoid inferring
threshold behavior above four from these sub-threshold observations.

The build runs its native fixtures from that directory. Node tests still use
the default `build/native` executables, so report this distinction when using
an alternate output directory.
