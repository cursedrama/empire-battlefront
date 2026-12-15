# Official debug symbol mapping

The official 64-bit debug kit was downloaded from Petroglyph and extracted outside the game installation. Local FoC debug executable and PDB sizes were 27,704,832 and 208,154,624 bytes. DIA validated the CodeView signature from the executable against the PDB (GUID 4C246806-DA38-4CD3-9837-1F99E7DF5A90, age 49). The scanner uses the installed Visual Studio DIA SDK without registering COM classes or connecting to symbol servers. Debug files and full inventories are not distributed.

The following names and debug RVAs are selected observations from that matching symbol database. The retail build remains pinned independently. Retail matches are based on the existing Ghidra disassembly and live telemetry; provisional data needs live verification.

| Debug function | Debug RVA | Retail RVA |
| --- | --- | --- |
| TacticalCameraControllerClass::Set_Camera_Look_At_Point | 0x673430 | 0x2D03D0 (candidate, X/Y native setter) |
| TacticalCameraControllerClass::Set_View_Distance | 0x673710 | 0x2D0600 (validated zoom call) |
| TacticalCameraControllerClass::Update_Camera_Transform | 0x672910 | 0x2D0DF0 (validated recurring call) |
| TacticalCameraControllerClass::Set_Camera_Transform | 0x6720C0 | 0x2D03F0 (static render handoff match) |
| LandModeClass::Get_RTS_Camera | 0x80B2B0 | 0x3B8190 (validated controller getter) |

| Controller member | Debug offset | Retail offset |
| --- | --- | --- |
| m_fCameraPitch | 0x50 | 0x10 |
| m_fCameraYaw | 0x54 | 0x14 |
| m_cCameraLocation | 0x58 | 0x18 |
| m_cCameraLocationConstrained | 0x64 | 0x24 |
| m_smoothCameraDistance (current) | 0x70 | 0x30 |
| m_smoothCameraFOV (current) | 0x84 | 0x44 |
| m_cCameraTransform | 0x108 | 0xC8 |
| m_smoothSplinePos (current) | 0x138 | 0xF8 |

The observed offset difference is 0x40 for these members only. It must not be applied to unrelated classes. Controller pitch, distance and FOV are now streamed as raw named fields. The final renderer's effective projection can differ from the controller FOV. The pose protocol accepts both old nine-value recordings and twelve-value extended frames.

## Selection and soldier research

| Debug symbol | RVA or field offset |
| --- | --- |
| GamePlayUIClass::Get_Selected_Objects_Count | 0x149C80 |
| GamePlayUIClass::Set_Selected_Objects_List | 0x14A900 |
| GamePlayUIClass::SelectionList | +0x40 |
| GameObjectClass::Get_Position | 0x11D1C0 |
| GameObjectClass::Get_ID | 0x1722C0 |
| GameObjectClass::ID | +0x90 |
| GameObjectClass::Owner | +0x98 |
| GameObjectClass::Position | +0xB8 |
| GameObjectClass::LocomotorData | +0xE8 |
| GameObjectClass::SelectionData | +0xF0 |
| GameObjectClass::Type | +0x2D8 |
| GameObjectWrapper::Suspend_Locomotor | 0xD9BB20 |

The selection and object values are debug-only evidence. Identify and validate corresponding retail locations and distinguish squad objects from individual infantry before publishing soldier telemetry.

Use tools/inspect-debug-symbols.ps1 with the locally extracted debug executable and PDB to regenerate targeted inventories. FoCAPI's existing named Lua/player RVAs are independent candidate anchors for retail mapping. The Lua declarations and EaW Revised's behavioral research guide subsequent tests; neither is assumed to supply retail object layouts.

## FoCAPI cross-check

Compared selected candidate RVAs from FoCAPI's rvas.h with the official debug PDB and the installed retail executable. lua_open (debug 0x12AB790; retail candidate 0x7B8930) and lua_pushcclosure (debug 0x12AC6E0; retail candidate 0x7B9340) have identical first 12 code bytes across the binaries. LuaScriptClass::Get_Script_From_State at debug 0x537BB0 matches FoCAPI exactly; its retail candidate 0x245790 has a different optimized prologue. FoCAPI's debug PlayerListClass::Get_Player_By_Index RVA 0xB0E1 is a direct jump to the named PDB function at 0x6FA990; retail candidate 0x294BC0 is not yet semantically verified. These comparisons identify anchors for future Ghidra analysis, not authorization to call unverified addresses.

## Render camera transform research

Ghidra comparison using the official matching debug symbols:
- CameraClass::Set_Transform (debug RVA 0x5947A0) copies a Mat3DClass into CameraClass::Transform at +0x50, then forwards it to the internal alCamera at +0x80.
- Retail RVA 0x261BD0 has the corresponding inlined behavior. It copies 12 floats into the wrapper at +0x10 and to the object referenced at +0x40, then recomputes view-related and frustum data. The transform is a 3 by 4 row-major matrix, with translation at indices 3, 7, 11 and basis at indices 0..2, 4..6, 8..10.
- The known tactical render handoff calls this setter at RVA 0x2D0469 (return RVA 0x2D046E), immediately after deriving the controller transform. Retail RVA 0x261A80 appears to correspond to CameraClass::Set_Field_Of_View (debug RVA 0x594C20). It copies projection parameters to the internal object and refreshes derived state. Effective FOV remains unverified.
- A future free camera can intercept the particular tactical render handoff and supply a valid orthogonal transform with independent translation and orientation. The native setter should update the renderer's derived state, although visibility/culling and input behavior need separate validation. A persistent hook is not implemented here.

The new -RenderProbe option observes the setter with a hardware execution breakpoint. It validates the specific call site, matches the incoming matrix to the live land controller, observes the return, and compares both actual render copies with the incoming matrix. It prints eye position, determinant, renderer identities and copy verification. The probe does not change camera data, redirect execution or install a persistent hook. It stops after up to 30 successful copies or five seconds and restores debugger registers.

    & .\tools\watch-foc-camera.ps1 -GameRoot "E:\SteamLibrary\steamapps\common\Star Wars Empire at War" -RenderProbe

The disposable fixture produced 30/30 verified copies, zero mismatches/rejections and cleanup=ok. Live retail confirmation is still required.

## Live rendering confirmation and free-camera preview

User supplied 30/30 active-controller copies on thread 33596 at return RVA 0x2D046E, with zero mismatches, rejected samples, skipped threads or errors, and cleanup=ok. The observed matrix's orientation was [1,0,0; 0,0.819152,-0.573577; 0,0.573577,0.819152], determinant +1, and translation (2626.07,3243.06,398.294). Local -Z is the look axis. For this orientation the bearing is +90 degrees from world +X and elevation is approximately -55 degrees.

The temporary preview builds a rigid row-major transform from eye XYZ and bearing, elevation, and roll. It first observes five ordinary setter returns, then intercepts only the established land render callsite. The retail argument must be the caller's verified 48-byte stack temporary (RDX = entry RSP + 0x28) and contained in committed writable memory. The original controller matrix must match the argument. Only that transient argument is replaced, and the native setter processes it normally. At the return breakpoint, the observer checks the wrapper and inner-camera copies, then restores the original argument. No controller fields or executable bytes are patched. A subsequent ordinary call confirms restoration, then the observer detaches. The underlying RTS controller still updates during preview.

    & .\tools\watch-foc-camera.ps1 -GameRoot "E:\SteamLibrary\steamapps\common\Star Wars Empire at War" -PreviewPose 2626.07,3243.06,398.294,90,-20,0 -PreviewSeconds 8

Duration 1 to 15 seconds. After launching, switch to the offline land battle. Ctrl+C requests an early stop. Do not close the console while attached. As with EntryZoom, the debugger briefly interrupts each observed update, and live game validation is outstanding. The tested fixture saw 47 custom copies with restoration, 53 total verified setter returns, zero mismatches/rejections/errors and cleanup=ok. Final free-camera gameplay and culling are not yet verified.
