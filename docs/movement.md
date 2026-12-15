# Individual movement research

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
