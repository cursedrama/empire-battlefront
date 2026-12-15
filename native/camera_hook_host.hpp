// The observer invokes this only after it measures a single active controller thread.
#pragma once
#include "camera_hook_protocol.hpp"
#include <bcrypt.h>
#include <iostream>
#include <cmath>
#include <string>
#pragma comment(lib,"bcrypt.lib")
inline int hookProbe(DWORD pid,DWORD tid,bool fixture,bool editZoom=false,float zoom=0){
    uint64_t nonce=0;
    if(BCryptGenRandom(nullptr,reinterpret_cast<PUCHAR>(&nonce),sizeof(nonce),BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0||!nonce)return 2;
    wchar_t name[96]{};eb::mappingName(name,pid,nonce);
    HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(eb::HookProbe),name);
    if(!map||GetLastError()==ERROR_ALREADY_EXISTS){if(map)CloseHandle(map);return 2;}
    auto p=static_cast<eb::HookProbe*>(MapViewOfFile(map,FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof(eb::HookProbe)));
    if(!p){CloseHandle(map);return 2;}
    *p=eb::HookProbe{};
    p->version=eb::probeVersion;p->pid=pid;p->tid=tid;p->fixture=fixture?1u:0u;
    p->command=editZoom?1u:0u;p->requestedZoom=zoom;
    wchar_t exe[32768]{};DWORD n=GetModuleFileNameW(nullptr,exe,32768);
    std::wstring path=n&&n<32768?std::wstring(exe,n):L"";
    auto slash=path.find_last_of(L'\\');
    HMODULE dll=slash==std::wstring::npos?nullptr:LoadLibraryW((path.substr(0,slash+1)+L"camera_hook_probe.dll").c_str());
    HHOOK hook=nullptr;
    int result=3;
    if(dll){
        auto callback=reinterpret_cast<HOOKPROC>(GetProcAddress(dll,"CameraProbeHook"));
        if(callback)hook=SetWindowsHookExW(WH_GETMESSAGE,callback,dll,tid);
        if(hook){
            UINT id=RegisterWindowMessageW(eb::probeMessage);
            if(id&&PostThreadMessageW(tid,id,static_cast<WPARAM>(nonce),0)){
                const auto start=GetTickCount64();
                LONG state=eb::pending;
                while((state=InterlockedCompareExchange(&p->state,0,0))>=0&&state<eb::success&&GetTickCount64()-start<3000)Sleep(10);
                if(state==eb::success&&p->observedPid==pid&&p->observedTid==tid&&(!editZoom||std::abs(p->zoomTarget-zoom)<0.001f)){
                    std::cout<<"Native callback confirmed pid="<<p->observedPid<<" thread="<<p->observedTid;
                    if(!fixture)std::cout<<" controller=0x"<<std::hex<<p->controller<<std::dec<<" eye=["<<p->eye[0]<<","<<p->eye[1]<<","<<p->eye[2]<<"] rotation="<<p->rotation<<" zoom="<<p->zoom;
                    if(editZoom)std::cout<<" zoomTarget="<<p->zoomTarget<<" requested="<<zoom;
                    std::cout<<"\n";result=0;
                }else{
                    InterlockedCompareExchange(&p->state,eb::cancelled,eb::pending);
                    std::cerr<<"Native callback unconfirmed state="<<state<<". The camera thread may not pump messages.\n";
                }
            }else std::cerr<<"Post to camera thread failed: "<<GetLastError()<<"\n";
            if(!UnhookWindowsHookEx(hook)){std::cerr<<"Unhook failed: "<<GetLastError()<<"\n";result=3;}
            else std::cout<<"Native message hook removed.\n";
        }else std::cerr<<"Thread message hook installation failed: "<<GetLastError()<<"\n";
        FreeLibrary(dll);
    }else std::cerr<<"Camera callback DLL load failed: "<<GetLastError()<<"\n";
    UnmapViewOfFile(p);CloseHandle(map);
    return result;
}

