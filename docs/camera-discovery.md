# FoC camera discovery (experimental)

The developer reported the live x64 FoC probe succeeded: read-only PE header verified, main module found. The process-base address is session-specific and is intentionally not recorded as a stable offset. This confirms process access, not a gameplay field.

Run the new scanner from normal PowerShell while an offline land skirmish is active. Follow the A-G prompts: stationary twice, pan horizontally, stationary again, pan in a different direction, stay stationary, then reverse the second pan. Stop camera movement completely before each sample. Avoid zoom, ordering units, menus, and camera tracking. Use a quiet part of the battlefield if possible.

    & tools/scan-foc-camera.ps1 -GameRoot 'C:\Games\Empire at War'

The scanner samples at most 512 MiB of committed writable private/image memory, skips guarded pages, and reports coverage and candidate truncation. It compares aligned float triples that stay stable at rest, move during both pans, and reverse direction during the final pan. Scoring favors continuous, world-sized motion over Boolean/normalized fields. It prints at most 30 ranked candidate triples; raw memory is not saved or exported. It opens the process with read-only and query permissions, not write access. Candidate addresses are temporary; this is a heuristic, not a verified offset. A capped scan may miss the camera entirely. The first live A-E experiment returned 3,059 candidates, dominated in its top results by small, zero/one-like values; none were verified camera coordinates.

Next: verify candidates against reverse-direction movement, zoom, and multiple independent camera locations, then establish restart-stable references. The official FoC Lua API has a position wrapper with Get_XYZ, which may be useful for unit telemetry via an original test mod later. Retail Lua debugging availability is not assumed. No native game hooks are implemented yet.

## Browser edition research

The browser edition reconstructs the tactical camera using the original `TacticalCameras.xml` settings, a horizontal target position, yaw, pitch and distance, and terrain-relative height. Its Three.js camera uses Z-up. This is evidence for likely semantic fields and coordinate conventions, not proof of the retail engine memory layout. In particular, native target X/Y and distance may be stored together rather than as an XYZ eye position, and a view matrix may be a separate representation. No native offsets were found in the inspected files. Validate the original engine independently rather than treating JavaScript fields as addresses.

References: [camera configuration parser](https://github.com/Glenn332/Empire-At-War-Browser-Edition/blob/main/public/js/game/tacticalcameradata.js), [land camera implementation](https://github.com/Glenn332/Empire-At-War-Browser-Edition/blob/main/public/js/game/landgame.js), [chase camera](https://github.com/Glenn332/Empire-At-War-Browser-Edition/blob/main/public/js/game/chaseview.js).

A live browser land-skirmish inspection confirmed Z-up, horizontal positions in the hundreds/thousands of world units, and a camera distance of 460 at the observed zoom. The scanner now softly favors candidates with two horizontal-like components in that magnitude range while retaining other candidates. Those observations are not native offsets or proof that the two coordinate conventions match.

## Matching native camera candidate

A subsequent live scan returned 785 candidates, including several duplicates whose initial height matched the browser camera to three decimal places (536.771). Several candidates retained that height through pans; others changed sign, suggesting different transform conventions or cached rendering matrices. This is strong but not conclusive evidence. Session addresses are deliberately not committed as offsets.

The read-only camera watcher accepts up to eight session candidate addresses and samples each through stationary, pan, zoom and rotation/return stages. It also checks the preceding 12 floats plus the candidate XYZ and following float for an orthonormal affine 4x4 matrix (translation at indices 12-14). A valid matrix is evidence of a camera/world transform, not proof of the authoritative camera object. Build with tools/build-native.ps1, then use tools/watch-foc-camera.ps1 from normal PowerShell with the verified game root and candidate Addresses array from the same live session. Restarting the game invalidates the candidate addresses.

Live watcher results: four candidates tracked pan and zoom, with transient divergence during zoom and agreement after settling. The affine candidate had an identity basis at every sample, indicating a translation-only transform rather than verified camera orientation. The next gate is module-rooted reference discovery. The reference scanner searches aligned x64 pointer values within a 0x1000 nonnegative offset of the target or referencing slots, with a 768 MiB read-only private/image scan cap and one- or two-dereference module-relative paths. These paths are hypotheses until independently verified after a restart and throughout camera motion. It does not export raw memory or write game state.

