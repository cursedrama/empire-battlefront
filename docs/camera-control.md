# Native camera control

Controller telemetry is read-only. Live zoom, free camera and follow mode use the pinned native observer. Earlier experiments below explain how the current render path was chosen.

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

The render handoff is now statically mapped. Use -RenderProbe for a read-only input/return-copy check; see docs/debug-symbol-mapping.md. A free-camera hook is not installed yet.

## Live free-camera validation and dashboard

The user confirmed the view changed and supplied a full live run: 2,653/2,653 verified native render copies, 2,647/2,647 custom argument copies, zero mismatches/rejections/errors, original transform resumed and cleanup=ok. This establishes the native rendering transform override for the pinned retail build. It does not establish all culling and input interactions or arbitrary camera poses.

The desktop panel exposes a Free-camera preview with X, Y, Z, bearing, pitch and roll, a current-pose copy button and preview duration of 1–15 seconds. Apply through Preview pose, then switch to the game. The native observer checks and restores each temporary argument and confirms the original render pose after the preview. During preview, direct capture still reports the underlying RTS controller (not the overridden render view). Zoom and preview share a single exclusive control operation. The probe now prints progress once per second and allows cleanup if the camera stops updating; if the return to a normal pose is not observed, the result is reported as unconfirmed and the debugger detaches. The next normal rendering update supplies the original controller pose. The end-to-end panel preview and zoom fixtures passed. Persistent continuous free-camera control and independent render telemetry are subsequent work.

## Interactive free camera

The bounded live preview was verified by the user. The desktop dashboard now starts a persistent native observer session using a dedicated input pipe. Unlike the timed preview, the interactive operation has no duration cap after the initial camera resolution. It accepts validated POSE requests (XYZ, bearing, elevation, roll), coalesced at the panel, applies them at the verified render setter, and reports read-back revisions. STOP ends the replacement and verifies normal render behavior. Closing all panel clients or losing the command pipe ends the session. A mode/controller change disables the override. No camera controller fields or executable bytes are patched. This is still a temporary hardware-breakpoint implementation rather than a permanent in-process DLL.

Start the session from Interactive free camera. The current pose is used when possible unless the user has edited the pose. Numeric inputs send live updates. For foreground FoC with Num Lock enabled, numpad 8/2 moves along forward/back, 4/6 strafes, 9/3 moves vertically, 7/1 turns, multiply/divide tilts and decimal/0 rolls. Keyboard polling is limited to the target foreground process; game input is not suppressed. Exit free camera ends the session. Telemetry remains the underlying RTS controller.

The native and HTTP fixture applied a second pose after 1.8 seconds (beyond the previous fixture observation cap), then restored on STOP. The dashboard run verified 175 custom copies, zero errors and cleanup=ok. The user subsequently confirmed the interactive free-camera mode works perfectly in the original FoC game. Live interactive validation is user-confirmed; no additional per-command sample counts were supplied.


## Soldier control camera

F8 and panel soldier entry use a free third-person orbit around the validated
member, aiming five units above the current position. The initial eye is
36 units back and 15 above the member. Mouse right decreases bearing and
mouse up raises pitch. Sensitivity is 0.12 degrees per relative count.
Pitch is limited to -70 through +4 degrees. The horizontal movement basis
comes from the latest camera matrix and ignores pitch. F9 preserves the
view direction and radius and changes the pivot to the new member. The
soldier's own movement and facing do not rotate the camera.

The observer uses a message-only window for relative Windows mouse input
while FoC is foreground. Absolute pointing devices are ignored. The
observer does not confine or reposition the cursor, suppress FoC bindings
or solve terrain collision. Check screen edges and RTS input conflicts
in an offline battle. Timed trials and Follow soldier retain their previous
camera behavior.

Live orbit test, 16 December 2026. The user confirmed mouse look.
Team 40176 switched from 40174 to 40173 and then 40172. The second
switch preserved bearing 68.64 and pitch -14.32 degrees across the
target change. All 10,778 camera copies verified, with restoration,
clean detach and zero measured teammate drift. The run recorded zero
movement writes, so it establishes orbit while stationary and switching.

## Follow mode and overhead view

Follow uses one locally owned Stormtrooper member. The panel starts the observer with distance, height, bearing, smoothing, automatic rotation and top-down flags. The FOLLOW command changes these values without releasing the target. The panel defaults are 50, 12, 90, 80 ms, fixed rotation and third person.

Movement rotation follows horizontal travel and holds at rest. Top-down overrides the render pose with the member XY, Z plus 350, bearing 90 and pitch -90. The controller graphs still show the RTS pose. See [movement](movement.md) for input preview and [selection](selection-discovery.md) for target loss behavior.
