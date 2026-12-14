# FoC camera discovery (experimental)

The developer reported the live x64 FoC probe succeeded: read-only PE header verified, main module found. The process-base address is session-specific and is intentionally not recorded as a stable offset. This confirms process access, not a gameplay field.

Run the new scanner from normal PowerShell while an offline land skirmish is active. Follow the A-E prompts: stationary twice, pan horizontally, stationary again, then pan in a different direction. Stop camera movement completely before each sample. Avoid zoom, ordering units, menus, and camera tracking. Use a quiet part of the battlefield if possible.

    & tools/scan-foc-camera.ps1 -GameRoot 'C:\Games\Empire at War'

The scanner samples at most 512 MiB of committed writable private/image memory, skips guarded pages, and reports coverage and candidate truncation. It compares aligned float triples that stay stable at rest and move during both pans. It prints at most 30 ranked candidate triples; raw memory is not saved or exported. It opens the process with read-only and query permissions, not write access. Candidate addresses are temporary; this is a heuristic, not a verified offset. A capped scan may miss the camera entirely.

Next: verify candidates against reverse-direction movement, zoom, and multiple independent camera locations, then establish restart-stable references. The official FoC Lua API has a position wrapper with Get_XYZ, which may be useful for unit telemetry via an original test mod later. Retail Lua debugging availability is not assumed. No native game hooks are implemented yet.

