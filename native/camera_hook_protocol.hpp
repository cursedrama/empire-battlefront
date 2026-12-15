// Private one-shot handshake between the observer and its callback DLL.
#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdint>
#include <cwchar>
namespace eb {
constexpr DWORD probeVersion=2;
constexpr LONG pending=0,running=1,success=2,rejected=-1,cancelled=-2;
constexpr wchar_t probeMessage[]=L"EmpireBattlefront.CameraProbe.v2";
struct HookProbe {
    DWORD version,pid,tid,fixture,command;
    volatile LONG state;
    DWORD observedPid,observedTid;
    uint64_t controller;
    float focus[3],eye[3],rotation,zoom,requestedZoom,zoomTarget;
};
inline void mappingName(wchar_t (&name)[96],DWORD pid,uint64_t nonce){
    swprintf_s(name,L"Local\\EmpireBattlefront.CameraProbe.%lu.%016llx",pid,static_cast<unsigned long long>(nonce));
}
}

