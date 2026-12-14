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
