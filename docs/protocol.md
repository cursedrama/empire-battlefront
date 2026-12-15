# Control plane v1

Prototype only. UTF-8 newline-delimited JSON over a local named pipe. Each client sends hello with v:1 and role rts or action. The server responds ready. A role may connect once per session.

Client messages after hello include a strictly increasing nonnegative integer seq. The RTS role alone can grant control of a single entity by stable ID. The server assigns an integer lease ID. The action role alone can send motion proposals (position array of 3 finite numbers), and the RTS role alone can send state with that lease. Both roles receive release on handoff end or peer disconnect. Invalid messages produce an error. No authentication, full native integration, or real-time latency guarantee yet.

Examples:

    {"v":1,"type":"hello","role":"rts"}
    {"v":1,"seq":1,"type":"grant","entity":"test-unit-1"}
    {"v":1,"type":"granted","lease":1,"entity":"test-unit-1"}
    {"v":1,"seq":1,"type":"motion","lease":1,"position":[1,0,2]}
    {"v":1,"seq":2,"type":"state","lease":1,"position":[1,0,2]}
    {"v":1,"seq":3,"type":"release","lease":1}

Coordinates are provisional metres, Y-up, right-handed. Add camera/velocity and event identifiers only when native probes establish reliable semantics.


## Camera diagnostics

The local watcher emits @camera followed by sequence, elapsed milliseconds and either three native FoC coordinates or invalid. Each stream starts a new ordering window. Sequence must increase and elapsed time cannot decrease. The coordinator sends the local action receiver a v1 camera event with valid=true, seq, elapsedMs, position and space=foc-native. An active position expires with valid=false and reason invalid, timeout (500 ms without a frame), or closed. Discard the previous position immediately. No possession lease is involved. This event is internal and unavailable on the development pipe.

A single unpaired transform passing the additional movement check uses @candidate and cameraCandidate for both data and loss events. Matching the camera frame schema does not establish camera identity. Keep candidate events diagnostic only. A stream cannot switch between sources.
