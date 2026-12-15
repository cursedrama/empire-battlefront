# Native camera control

The user chose native engine function hooks for camera editing. Direct controller telemetry remains read-only. The camera control dispatcher and its mock fixture are implemented. There is no live hook or game mutation in this checkpoint.

## Engine evidence

The addresses below are RVAs in the SHA-256-pinned FoC build. The camera itself is located through the active land mode, as described in camera-discovery.md.

| Function RVA | Observed behavior |
|---|---|
| 0x2D03D0 | Sets controller focus from position data; computes terrain height |
| 0x2D0DF0 | Recomputes controller camera transform |
| 0x2D0600 | Sets normalized zoom target and optionally updates immediately |
| 0x44BFC0 | Sets up a relative rotation request in the tactical command manager |
| 0x44BAC0 | Resolves current camera, calls focus method and recomputes transform |

The raw code section was examined locally in Ghidra. A cross-reference search found callers of the transform update in routines at 0x2CCD80 and 0x49EBB0, among others. Both use the camera result and consume eye/focus coordinates. Neither has been proven to execute once per simulation frame or on the correct owner thread. Some PE unwind entries identify fragments rather than independent function entries, so they cannot be treated as independent hook targets without further analysis.

The rotate request uses the manager at image RVA 0xA28C10 and checks its active state and mode reference. That manager's ownership and timing must be validated before calling it. Focus Z is derived by the engine from terrain; arbitrary eye XYZ or pitch needs a different interface.

## Control path

- Panel submits bounded camera requests when Apply is clicked.
- The coordinator queues a request for the game-thread adapter.
- An established in-process callback checks the current land-mode identity and dispatches one request through engine methods. It must not be a network thread or a foreign thread.
- Existing controller telemetry confirms the resulting movement. Disabling control or changing mode discards queued requests.

The C++ CameraDispatch fixture tests mock function calls, input bounds, owner-thread checks, repeated sequence rejection and disarm behavior. The fixture has no attachment or game addresses. Build-native.ps1 includes it.

Next integration milestone is an observational hook at a proven recurring camera-update callback, with game thread identity and teardown tested before enabling mutation. The hook implementation and UI write controls remain pending. Initial testing is offline land skirmish only.

## Execution observer

The first native hook investigation now includes camera_observe.exe. It is a short-lived Windows debugger observer, distinct from the read-only telemetry scanner. It installs a hardware execution breakpoint at the verified transform update entry (RVA 0x2D0DF0) on threads without existing hardware breakpoints. It does not patch executable bytes or set camera values.

Each hit records the thread ID and return address. The activeController count requires RCX to match the controller currently resolved from the land mode. Return addresses refer to the instruction immediately after the call, not necessarily the start of the caller function. Repeated hits on the same active controller and thread are needed to determine a candidate recurring hook site.

With an offline land skirmish active, run in normal 64-bit PowerShell:

    & .\tools\watch-foc-camera.ps1 -GameRoot "E:\SteamLibrary\steamapps\common\Star Wars Empire at War" -Observe

The wrapper verifies the executable and the observer checks the land vtable and entry bytes before attachment. The observation lasts approximately five seconds. Debugger events briefly pause the game and can impact frame timing. Switch back to the game and move/zoom as convenient. Do not force-close the observer while it is attached. Ctrl+C requests cleanup. Wait for cleanup=ok. If no active hits occur, the investigated function may only be invoked on certain camera transitions; use that result to choose the next function.

The native fixture intentionally calls the target from two threads. The final local test observed 220 calls, split 79/141 across threads, with zero skipped threads or errors and clean detach. Both fixture threads exited normally. Live observer validation remains outstanding because the interactive FoC process is outside the development environment's process view. The observer is diagnostic only and does not install a persistent hook or enable UI mutation.

## Recurring rendering handoff and native callback

The user's live observation returned 1685/1685 active-controller calls on one thread (4944) with return RVA 0x2D043D and clean detach. This identifies the call at 0x2D0438 within function 0x2D03F0. Ghidra confirms that the caller copies the controller's matrix at +0xC8 into the rendering camera through 0x261BD0 and calls 0x261A80 with a projection angle derived from controller +0x44 and display aspect. This identifies a likely FOV source, but the final effective FOV has not been measured.

The new camera_hook_probe.dll provides a temporary native WH_GETMESSAGE callback. The host first observes the active camera and detaches the debugger. If there is exactly one thread with active-controller calls, it installs a thread-specific hook, posts a private message with a randomized shared-memory name, waits for a validated reply, and removes the hook. The callback checks its PID and thread, current executable and land controller identity and matrix. No game code bytes are patched. If the observed thread does not pump messages, the hook reports failure and is removed.

- HookProbe samples controller eye, rotation and zoom from inside the observed thread without altering the camera.
- HookZoom accepts a normalized 0 to 1 target. After the same checks it validates the zoom function entry bytes and calls the engine zoom method 0x2D0600 with immediate=false. It reads the resulting target at +0xFC and reports it. This changes the game camera; it does not directly assign camera fields. Test in an offline land battle.
- Focus and rotation commands remain pending live verification. The UI is still read-only. One-shot callback validation precedes persistent UI integration.

The disposable native fixture verified 141 calls and a callback on the same thread with successful unhook. A separate zoom handshake fixture verified 139 calls, requested/returned zoom 0.65 and successful unhook; the fixture simulates the zoom response and does not invoke game code. Live callback and zoom validation remain pending.

## Camera thread without a message pump

The live -HookZoom 0.65 run observed 1493/1493 calls on thread 4944 at return RVA 0x2D043D, then the message callback stayed pending and was removed. No engine command executed. This suggests the camera-update thread does not consume the posted messages. Keep that experiment as a diagnostic fallback.

The new -EntryZoom diagnostic uses a temporary hardware execution breakpoint instead of a message callback. It observes at least 50 active-controller hits on one thread, checks the known rendering return address and exact entry bytes, and intercepts at the controller transform entry. It then executes the existing direct zoom CALL at RVA 0x44D15B with controller, target and immediate=false. The paired return breakpoint verifies target read-back and restores the saved register context so the original transform update executes. This uses the game's original CALL/RET sequence. It does not patch game instructions or assign camera fields directly. The debugger is removed at completion. The experiment temporarily redirects thread execution and could cause instability; test only in an offline land battle and do not close the observer while a call is in progress.

The native fixture verifies a real function call on an observed thread without a message pump, target=0.65, restored original update, clean detach and normal child exit after further updates. The live game call remains unverified. Persistent DLL-based hooks and UI control remain future integration work.

## First live native camera control

The user confirmed the zoom changed in-game. The EntryZoom run reported Requested=0.65, target=0.65, verified=1, originalUpdate=resumed, 50/50 active-controller hits, zero errors and cleanup=ok on thread 4944. This validates the native engine zoom call on the update thread for the pinned build.

The desktop panel now includes Native camera control. Enter a target and click Apply zoom. The server runs the same bounded EntryZoom command, permits one in-flight operation, and publishes the outcome in the log. Current telemetry may continue during the command. No zoom is applied merely by moving the slider. Success requires native read-back and successful cleanup. The development server permits only the disposable fixture, which exercises the same observer and updates its own float. The HTTP/SSE fixture and disabled development live control have been verified; the user has confirmed live dashboard zoom control with FoC. Focus/rotation and persistent native DLL control are not implemented yet.

### Dashboard zoom reliability

The user reported FAILED from the panel although command-line EntryZoom worked. The supplied JSON contained a successful manual discovery capture but no zoom command output, so the precise failure was not established. Updated panel separates PID/build verification from direct native process launch, permits control during both direct and fully established manual recordings, logs rejected requests, and exports the last complete control operation with stdout/stderr and exit status. EntryZoom now allows up to 20 seconds for active update calls (returns sooner on success). Background FoC may stop updating, so the panel asks the user to switch back to the running battle immediately after Apply. The disposable native fixture and HTTP fixture pass; The user confirmed the updated live dashboard works. The separate arm checkbox has been removed at the user's request.

