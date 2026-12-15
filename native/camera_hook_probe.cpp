#include "camera_hook_protocol.hpp"
#include <array>
#include <cmath>
#include <cstring>
#include <string>

template<class T> static bool readSelf(uintptr_t address,T& out){
    SIZE_T size=0;
    return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(address),&out,sizeof(out),&size)&&size==sizeof(out);
}
static bool observe(eb::HookProbe& p){
    wchar_t path[32768]{};
    DWORD length=GetModuleFileNameW(nullptr,path,32768);
    if(!length||length>=32768)return false;
    auto name=wcsrchr(path,L'\\');if(!name)return false;
    if(p.command>1||(p.command==1&&(!std::isfinite(p.requestedZoom)||p.requestedZoom<0||p.requestedZoom>1)))return false;
    if(p.fixture){
        if(_wcsicmp(name+1,L"camera_observe.exe"))return false;
        if(p.command==1)p.zoomTarget=p.requestedZoom; // Fixture exercises request/response, not game calls.
        return true;
    }
    if(_wcsicmp(name+1,L"StarWarsG.exe"))return false;
    auto base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    uintptr_t mode=0,vt=0,controller=0,getter=0;
    const std::array<unsigned char,14> expected{0x48,0x8b,0xc4,0x53,0x57,0x41,0x56,0x48,0x81,0xec,0xc0,0,0,0};
    std::array<unsigned char,14> actual{};
    if(!readSelf(base+0x2d0df0,actual)||actual!=expected||
        !readSelf(base+0xb15418,mode)||!mode||!readSelf(mode,vt)||vt!=base+0x8673a0||
        !readSelf(vt+0x1e8,getter)||getter!=base+0x3b8190||
        !readSelf(mode+0x330,controller)||!controller)return false;
    std::array<float,64> f{};
    if(!readSelf(controller,f))return false;
    p.controller=controller;
    auto row=[&](int i){return std::array<float,3>{f[i],f[i+1],f[i+2]};};
    auto dot=[](auto a,auto b){return double(a[0])*b[0]+double(a[1])*b[1]+double(a[2])*b[2];};
    auto close=[](double a,double b){return std::isfinite(a)&&std::abs(a-b)<0.02;};
    auto x=row(50),y=row(54),z=row(58);
    if(!close(dot(x,x),1)||!close(dot(y,y),1)||!close(dot(z,z),1)||
        !close(dot(x,y),0)||!close(dot(y,z),0)||!close(dot(x,z),0))return false;
    auto focus=row(6),eye=std::array<float,3>{f[53],f[57],f[61]};
    for(float v:focus)if(!std::isfinite(v)||std::abs(v)>100000)return false;
    for(float v:eye)if(!std::isfinite(v)||std::abs(v)>100000)return false;
    if(!std::isfinite(f[5])||!std::isfinite(f[62])||f[62]<-0.001f||f[62]>1.001f)return false;
    std::memcpy(p.focus,focus.data(),12);std::memcpy(p.eye,eye.data(),12);
    p.rotation=f[5];p.zoom=f[62];p.zoomTarget=f[63];
    if(p.command==1){
        const std::array<unsigned char,18> zoomEntry{0x0f,0x57,0xd2,0x0f,0x2f,0xd1,0x77,0x0c,0xf3,0x0f,0x10,0x15,0xe8,0xf4,0x52,0x00,0xf3,0x0f};
        std::array<unsigned char,18> bytes{};
        if(!readSelf(base+0x2d0600,bytes)||bytes!=zoomEntry)return false;
        using Zoom=void(*)(void*,float,unsigned char);
        auto fn=reinterpret_cast<Zoom>(base+0x2d0600);
        fn(reinterpret_cast<void*>(controller),p.requestedZoom,0);
        if(!readSelf(controller+0xfc,p.zoomTarget)||!std::isfinite(p.zoomTarget)||std::abs(p.zoomTarget-p.requestedZoom)>0.001f)return false;
    }
    return true;
}
extern "C" __declspec(dllexport) LRESULT CALLBACK CameraProbeHook(int code,WPARAM w,LPARAM l){
    if(code>=0 && w==PM_REMOVE&&l){
        auto msg=reinterpret_cast<MSG*>(l);
        UINT id=RegisterWindowMessageW(eb::probeMessage);
        if(id&&msg->message==id&&msg->wParam){
            wchar_t name[96]{};
            eb::mappingName(name,GetCurrentProcessId(),static_cast<uint64_t>(msg->wParam));
            HANDLE map=OpenFileMappingW(FILE_MAP_READ|FILE_MAP_WRITE,FALSE,name);
            if(map){
                auto p=static_cast<eb::HookProbe*>(MapViewOfFile(map,FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof(eb::HookProbe)));
                if(p){
                    if(p->version==eb::probeVersion&&p->pid==GetCurrentProcessId()&&p->tid==GetCurrentThreadId()&&
                        InterlockedCompareExchange(&p->state,eb::running,eb::pending)==eb::pending){
                        p->observedPid=GetCurrentProcessId();p->observedTid=GetCurrentThreadId();
                        InterlockedExchange(&p->state,observe(*p)?eb::success:eb::rejected);
                    }
                    UnmapViewOfFile(p);
                }
                CloseHandle(map);
            }
            // The handshake is private to the hook; keep it out of the game dispatcher.
            msg->message=WM_NULL;msg->wParam=0;msg->lParam=0;
        }
    }
    return CallNextHookEx(nullptr,code,w,l);
}

