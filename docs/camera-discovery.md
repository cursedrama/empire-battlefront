# Forces of Corruption camera discovery

## Offline tests on 14 December 2026

The local watcher found camera position candidates on two maps across separate game sessions. One restart returned zero pairs. The cause is unknown. Discovery remains experimental.

| Test | Observed result |
|---|---|
| Alderaan | 175,371 pages checked. One pair survived stationary, movement and zoom checks. X increased from 1,524 to 1,705.43 and zoom lowered Z from 906.308 to 381.751. |
| First restart check | 150,831 pages checked. No initial pair. The original watcher stopped before motion testing. |
| Polus, expanded watcher | 153,611 pages checked. One initial pair and 257 translation candidates. 207 survived the stationary check, two survived movement and zoom, and only one matched the expected spacing. Z fell from 906.308 to 429.577. |

The Polus run also matched the original spacing rule. It does not establish why the previous run failed or whether the fallback alone can identify the camera.

## Local development test

The GitHub watcher at the time of these tests supports manual addresses. The following command requires the newer local development build with `-Discover`. Run it from the project root during an offline land skirmish, substituting the installation directory.

    & .\tools\watch-foc-camera.ps1 -GameRoot 'C:\Games\Empire at War' -Discover

Hold still at first. Move right across the battlefield without rotating or zooming, stop and press Enter. Then zoom several notches, stop and press Enter. Record the map, page count, initial matches and survivors at each stage.

The local watcher checks for matching XYZ copies separated by `0x1E610`. It also tests translation matrices independently of that spacing. A surviving transform may be a rendering copy. Discard absolute addresses when the process exits.

## What remains unresolved

- A deeper reference search found 59 paths in one session. All eight tested after restart failed. The other 51 remain untested.
- Two copies agreed in all displayed rotation samples. A third remained 112.296 units away at the end. Its role is unknown.
- The suspected view matrix sometimes matched a 65-degree pitch but stayed at an identity basis with translation [0, 0, -10] throughout another test. Yaw and pitch remain unverified.
- The watcher runs separately from the named-pipe simulator. Live coordinator telemetry, infantry tracking and Battlefront II integration remain pending.

## Browser edition research

The browser edition reconstructs the tactical camera using the original `TacticalCameras.xml` settings, a horizontal target position, yaw, pitch and distance, and terrain-relative height. Its Three.js camera uses Z-up. This is evidence for likely semantic fields and coordinate conventions, not proof of the retail engine memory layout. In particular, native target X/Y and distance may be stored together rather than as an XYZ eye position, and a view matrix may be a separate representation. No native offsets were found in the inspected files. Validate the original engine independently rather than treating JavaScript fields as addresses.

References: [camera configuration parser](https://github.com/Glenn332/Empire-At-War-Browser-Edition/blob/main/public/js/game/tacticalcameradata.js), [land camera implementation](https://github.com/Glenn332/Empire-At-War-Browser-Edition/blob/main/public/js/game/landgame.js), [chase camera](https://github.com/Glenn332/Empire-At-War-Browser-Edition/blob/main/public/js/game/chaseview.js).

A live browser land-skirmish inspection confirmed Z-up, horizontal positions in the hundreds/thousands of world units, and a camera distance of 460 at the observed zoom. The scanner now softly favors candidates with two horizontal-like components in that magnitude range while retaining other candidates. Those observations are not native offsets or proof that the two coordinate conventions match.

## Stream loss and recovery

The first live stream reached sequence 220 at 11.063 seconds before an invalid event and exit 3. The original watcher stopped after 20 consecutive rejected samples. That log did not identify the cause.

The updated watcher checks the same pair for all 600 samples. Lost lines report the first rejection, changes in reason and every twentieth consecutive rejection. Pair mismatches include A minus B per axis. No unverified coordinates are forwarded. Recovered marks the next valid pair. Tracking reports valid count, longest gap and terminal gap in samples. A terminal gap of 20 or more samples or no valid samples produces exit 3. A recovered run can still contain gaps. Use node src/camera.mjs --gap-fixture to replay 21 consecutive mismatches followed by recovery.

## Single-transform diagnostics

A live run narrowed 545 transforms to 18 after moving right and one after zoom. The baseline pair did not survive movement. When no consistent pair survives and exactly one transform remains, -Stream requests a leftward move at fixed zoom and heading. Move well away from the map edge and stop for two seconds. The direction must oppose the original move (cosine below -0.9), both moves and the zoom height change must exceed five native units, and height drift during the left move must stay below five units. Two readings 200 ms apart must agree within 0.05 units. This checks motion without proving camera identity. Single samples lack continuous partner validation.

## Live single-transform result and heading calibration

One recording produced 600/600 accepted single samples with no gaps over roughly 30 seconds. The final closed event was normal. This verifies continuity for that run only. From the printed pre-left sample to frame zero, the inferred right direction was about -5.94 degrees from +X. The displacement from samples 380 to 400 was almost perpendicular to that axis. The recording has no synchronized input labels, so this is a hypothesis.

Run tools/watch-foc-camera.ps1 with -Heading instead of -Stream near the map center. Follow normal discovery, then rotate horizontally about 45 degrees, move right and finally move toward screen top. Use separate movements of at least 20 map units. The same discovered transform is reused throughout. Angles use atan2(Y,X) in degrees. A change of at least 15 degrees and final axes within 10 degrees of perpendicular pass the geometry check. This estimates planar control directions during calibration only. It cannot report continuous yaw or pitch.

## Reverse check diagnostics

The first live heading run stopped before rotation. The old combined error did not identify the failed condition. The watcher now prints the single candidate's own initial and right samples, settling drift, distances, direction cosine and height changes. Do not compare the paired baseline with a different single candidate. Settling checks repeat automatically up to ten times. After a failed movement check, up to two guided retries take fresh zoom baselines without rescanning. Keep the original heading until explicitly prompted to rotate. Use a moderate zoom and a short, straight left move. A failed initial right move or persistent instability still requires rediscovery.

## Independent heading candidates

The paired and single transforms both survived zoom in a live run, then the old heading mode exited at the first rotation prompt without a cause. Heading mode now follows all 1–20 stage-two survivors separately using their own initial and right positions. It skips the stream-only reverse check. Paired sources must keep passing pair validation. Each step allows up to two seconds for two consecutive stable readings 200 ms apart. Dropped candidates cannot rejoin mid-calibration. Closed input, rejection reasons and remaining results are printed separately. Success means at least one candidate passed geometry. No source is promoted to live control.

## Live calibration and planar conversion

Two candidates agreed on initial right 0 degrees, rotated right 58.7495 degrees and screen up 148.748 degrees. The third failed the affine check. Axis separation was 89.9983 degrees. Rounded XY positions went from (1914.49, 2405.90) to (1956.83, 2475.69) and then (1859.97, 2534.48). The regression test replays these movements. This is a consistency check using the calibration data itself.

From the repository root, feed a single saved UTF-8 heading run to the converter with PowerShell.

    Get-Content -Raw .\heading.txt | node .\src\heading.mjs

The converter uses the first consistent right direction, derives a perpendicular up vector with the observed handedness and rejects conflicting directions beyond one degree. The planarFrame methods toWorld and toControls convert XY displacements in FoC units. Discard the frame after rotation. This is an offline diagnostic with no automatic camera updates or Battlefront scale conversion.

## Direct controller diagnostic, 2026-12-15

Run from the project root in 64-bit PowerShell during an offline land skirmish.

    & .\tools\watch-foc-camera.ps1 -GameRoot "E:\SteamLibrary\steamapps\common\Star Wars Empire at War" -Controller

This is an experimental diagnostic separate from dashboard discovery. It takes 400 samples at approximately 20 Hz. There are no calibration prompts. Compare stationary readings, rotation and zoom, and repeat after restarting the game. A valid sample indicates structural consistency only. Compare with independently recorded camera positions before using the result for control.

### Static evidence

The local executable matches the wrapper SHA-256. REA did not complete. Ghidra 12.2 analyzed the raw x64 code section at its original image-relative location. PE exception ranges, strings, constants and MSVC runtime type records were checked separately. All addresses below are RVAs for this specific build.

- Tactical Lua point, rotate-by and zoom handlers at 0x5432D0, 0x5435A0 and 0x545EB0 lead to 0x44BAC0, 0x44BFC0 and 0x44D120. Point uses the active mode at 0xB15418. The other two use a mode reference from their command manager. All use virtual slot 0x1E8.
- LandModeClass vtable 0x8673A0 and SpaceModeClass vtable 0x8792F8 both reference the getter at 0x3B8190. It returns the pointer at mode + 0x330. The diagnostic accepts only the land vtable.
- Point helper 0x2D03D0 writes X and Y at controller + 0x18 and +0x1C, then derives height at +0x20. These are focus coordinates. The transform update at 0x2D0DF0 builds a 3 by 4 matrix at +0xC8. Its translation at +0xD4, +0xE4 and +0xF4 is the eye candidate. The update includes terrain clearance.
- Rotation uses +0x14 and a sign inversion before angular conversion. The relationship to screen heading needs live verification. Zoom helper 0x2D0600 clamps its input to [0,1] at +0xFC and copies it to +0xF8 for immediate changes. The diagnostic reports both separately.
- FOV, pitch and roll are not verified. No memory writes or game function calls are needed. Live and restart checks are recorded below.

### Direct controller live result

A live 20-second run returned 400/400 valid controller samples, without prompts. Position tracked panning, raw rotation changed with orbiting, and current zoom converged to the target. At sample 0, eye-to-focus XY bearing is about 88.442 degrees, matching 90 minus raw rotation (1.55807). At sample 260 the bearing is about 153.364 degrees, matching 90 minus raw rotation (-63.3636). The look elevation is approximately -55 degrees at both positions. At sample 390, bearing was 90 degrees and elevation approximately -80 degrees. These describe the controller's eye-to-focus vector, not a verified render view matrix. The last two samples show an abrupt change in height and focus; their exact game state is unknown.

The dashboard now has Direct capture. It uses the verified land controller, with adjustable sample count and interval, and no movement instructions. It reports eye, focus, raw rotation, derived bearing and pitch, current zoom and target. Pose test exercises the native data path with a deliberate missing sample. The old discovery capture remains available for comparison. The user subsequently confirmed that direct capture works perfectly after a full restart. No second-run sample count was supplied. Calibration-free resolution across a restart is now user-validated for this installed FoC build. Manual discovery remains a research fallback; direct telemetry is the preferred path.


## Continuous dashboard capture

The desktop panel starts Direct capture when its first browser client connects and retries after three seconds when FoC or a land controller is unavailable. Stop disables automatic capture for the running panel server; Resume direct capture enables it again. Manual discovery streams also run continuously until stopped or tracking fails. The standalone PowerShell diagnostics and synthetic fixtures retain their bounded defaults. No game process is launched automatically. The snapshot history is bounded, and the browser exports up to the latest 12,000 samples with retention counts. The live panel no longer displays an elapsed recording timer or sample-count limit. Native continuous-controller fixture exceeded the previous sample cap of 20, and the automatic-start/stop behavior was tested against a deliberately unavailable game directory.
