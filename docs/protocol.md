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
