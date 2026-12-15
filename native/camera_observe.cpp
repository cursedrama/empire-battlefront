// Scoped x64 hardware execution-breakpoint observer for the pinned offline FoC build.
// Observes calls, does not write game code or game camera data.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <cstdint>
#include <array>
#include <cstring>
#include <cstdlib>
#include <cwchar>
#include <iostream>
#include <map>
#include <string>
#include <utility>
#include <thread>
#include <vector>
#include "camera_hook_host.hpp"
#pragma comment(lib,"user32.lib")

struct Handle {
    HANDLE h=nullptr;
    ~Handle(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
    Handle(HANDLE value):h(value){}
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
};
template<class T> bool read(HANDLE h,uintptr_t a,T& v){
    SIZE_T n=0;return ReadProcessMemory(h,reinterpret_cast<const void*>(a),&v,sizeof(v),&n)&&n==sizeof(v);
}
struct Slot {
    DWORD tid;
    HANDLE thread;
    DWORD64 dr0,dr7;
};
struct Count {unsigned total=0,active=0;};
volatile LONG interrupted=0;
BOOL WINAPI cancel(DWORD type){
    if(type==CTRL_C_EVENT||type==CTRL_BREAK_EVENT){InterlockedExchange(&interrupted,1);return TRUE;}
    return FALSE;
}

class Observer {
    DWORD pid_;
    HANDLE process_;
    uintptr_t base_,target_;
    bool fixture_;
    std::map<DWORD,Slot> slots_;
    std::map<std::pair<DWORD,uintptr_t>,Count> counts_;
    unsigned skipped_=0,errors_=0;
    uintptr_t zoomCall_=0,expectedReturn_=0,zoomController_=0;
    float zoomRequest_=0;
    DWORD callThread_=0;
    CONTEXT saved_{};
    bool callPending_=false,callComplete_=false,callVerified_=false;
    unsigned activeHits_=0;
    DWORD candidateThread_=0;
    bool multipleThreads_=false;
    bool beginZoom(CONTEXT& c,DWORD tid,HANDLE thread,uintptr_t ret){
        if(!zoomCall_||callPending_||callComplete_||interrupted||multipleThreads_||
           activeHits_<50||candidateThread_!=tid||(!fixture_&&ret!=expectedReturn_))return false;
        if((c.Rsp&15)!=8||c.Rsp<4096){
            if(activeHits_==50)std::cerr<<"Stack alignment rejected: "<<(c.Rsp&15)<<"\n";
            return false;
        }
        MEMORY_BASIC_INFORMATION mbi{};
        uintptr_t scratch=c.Rsp-0x100;
        if(!VirtualQueryEx(process_,reinterpret_cast<void*>(scratch),&mbi,sizeof(mbi))||
           mbi.State!=MEM_COMMIT||(mbi.Protect&PAGE_GUARD)){
            if(activeHits_==50)std::cerr<<"Stack scratch rejected: state="<<mbi.State<<" protect="<<mbi.Protect<<"\n";
            return false;
        }
        // Reuse an existing direct CALL instruction. Its hardware CALL/RET pair
        // preserves the original return address and shadow-stack balance.
        saved_=c;zoomController_=c.Rcx;callThread_=tid;
        c.Rip=zoomCall_;c.Rsp-=0x28;
        c.Dr0=zoomCall_+5;c.Dr6&=~1ull;c.EFlags|=0x10000;
        c.Xmm1.Low=0;c.Xmm1.High=0;
        std::memcpy(&c.Xmm1.Low,&zoomRequest_,sizeof(float));
        c.R8=0;
        if(!SetThreadContext(thread,&c)){c=saved_;++errors_;return false;}
        callPending_=true;
        std::cout<<"Engine zoom call dispatched on thread="<<tid<<"\n"<<std::flush;
        return true;
    }
    bool finishZoom(CONTEXT& c,DWORD tid,HANDLE thread){
        if(!callPending_||tid!=callThread_||c.Rip!=zoomCall_+5||c.Rsp!=saved_.Rsp-0x28)return false;
        float actual=0;
        bool verified=read(process_,zoomController_+(fixture_?0:0xfc),actual)&&
            std::isfinite(actual)&&std::abs(actual-zoomRequest_)<0.001f;
        CONTEXT original=saved_;
        original.Dr6&=~1ull;original.EFlags|=0x10000;
        if(!SetThreadContext(thread,&original)){++errors_;return false;}
        callPending_=false;callComplete_=true;callVerified_=verified;
        std::cout<<"Engine zoom returned. Requested="<<zoomRequest_<<" target="<<actual
                 <<" verified="<<verified<<" originalUpdate=resumed\n"<<std::flush;
        return true;
    }
    bool install(DWORD tid){
        if(slots_.count(tid))return true;
        HANDLE h=OpenThread(THREAD_GET_CONTEXT|THREAD_SET_CONTEXT|THREAD_SUSPEND_RESUME|THREAD_QUERY_INFORMATION,FALSE,tid);
        if(!h){++skipped_;return false;}
        CONTEXT c{};c.ContextFlags=CONTEXT_DEBUG_REGISTERS;
        // Never replace an existing breakpoint or GD bit.
        if(!GetThreadContext(h,&c)||(c.Dr7&0x20ff)){
            CloseHandle(h);++skipped_;return false;
        }
        Slot s{tid,h,c.Dr0,c.Dr7};
        c.Dr0=target_;c.Dr7=(c.Dr7&~0xF0000ull)|1;
        if(!SetThreadContext(h,&c)){CloseHandle(h);++skipped_;return false;}
        slots_.emplace(tid,s);return true;
    }
    bool restore(DWORD tid,bool paused){
        auto it=slots_.find(tid);if(it==slots_.end())return true;
        auto s=it->second;
        if(!paused&&SuspendThread(s.thread)==DWORD(-1)){
            DWORD exit=STILL_ACTIVE;
            if(!GetExitCodeThread(s.thread,&exit)||exit==STILL_ACTIVE)return false;
            CloseHandle(s.thread);slots_.erase(it);return true;
        }
        CONTEXT c{};c.ContextFlags=CONTEXT_DEBUG_REGISTERS;
        bool ok=GetThreadContext(s.thread,&c)!=FALSE;
        if(ok){c.Dr0=s.dr0;c.Dr7=s.dr7;c.Dr6&=~1ull;ok=SetThreadContext(s.thread,&c)!=FALSE;}
        if(!paused)ResumeThread(s.thread);
        if(ok){CloseHandle(s.thread);slots_.erase(it);}
        return ok;
    }
    bool activeController(uintptr_t rcx){
        if(fixture_)return true;
        uintptr_t mode=0,vt=0,cam=0;
        return read(process_,base_+0xb15418,mode)&&mode&&read(process_,mode,vt)&&
            vt==base_+0x8673a0&&read(process_,mode+0x330,cam)&&cam&&cam==rcx;
    }
    DWORD onException(const DEBUG_EVENT& e){
        auto& ex=e.u.Exception;
        auto code=ex.ExceptionRecord.ExceptionCode;
        if(code==EXCEPTION_BREAKPOINT&&initialBreak_){initialBreak_=false;return DBG_CONTINUE;}
        if(code!=EXCEPTION_SINGLE_STEP)return DBG_EXCEPTION_NOT_HANDLED;
        auto it=slots_.find(e.dwThreadId);if(it==slots_.end())return DBG_EXCEPTION_NOT_HANDLED;
        CONTEXT c{};c.ContextFlags=zoomCall_?CONTEXT_ALL:CONTEXT_CONTROL|CONTEXT_INTEGER|CONTEXT_DEBUG_REGISTERS;
        if(!GetThreadContext(it->second.thread,&c)||!(c.Dr6&1))return DBG_EXCEPTION_NOT_HANDLED;
        if(callPending_&&e.dwThreadId==callThread_&&c.Rip==zoomCall_+5){
            if(finishZoom(c,e.dwThreadId,it->second.thread))return DBG_CONTINUE;
            std::cerr<<"Call return context could not be restored.\n";++errors_;
            // Do not detach at the artificial return site.
            return DBG_EXCEPTION_NOT_HANDLED;
        }
        if(c.Rip!=target_)return DBG_EXCEPTION_NOT_HANDLED;
        uintptr_t ret=0;
        if(read(process_,c.Rsp,ret)){
            auto caller=ret>=base_&&ret-base_<0x10000000?ret-base_:ret;
            auto& count=counts_[{e.dwThreadId,caller}];++count.total;
            if(activeController(c.Rcx)){
                ++count.active;++activeHits_;
                if(!candidateThread_)candidateThread_=e.dwThreadId;
                else if(candidateThread_!=e.dwThreadId)multipleThreads_=true;
                if(beginZoom(c,e.dwThreadId,it->second.thread,ret))return DBG_CONTINUE;
            }
        }else ++errors_;
        // Resume flag suppresses this instruction's execution breakpoint for one instruction.
        c.Dr6&=~1ull;c.EFlags|=0x10000;
        if(!SetThreadContext(it->second.thread,&c)){
            ++errors_;
            // Attempt to remove the breakpoint while the debug event still holds all threads.
            restore(e.dwThreadId,true);
        }
        return DBG_CONTINUE;
    }
    bool initialBreak_=true;
public:
    Observer(DWORD pid,HANDLE p,uintptr_t base,uintptr_t target,bool fixture):
        pid_(pid),process_(p),base_(base),target_(target),fixture_(fixture){}
    void configureZoom(uintptr_t call,uintptr_t ret,float zoom){zoomCall_=call;expectedReturn_=ret;zoomRequest_=zoom;}
    DWORD activeThread() const {
        DWORD answer=0;
        for(const auto& kv:counts_)if(kv.second.active){
            if(answer&&answer!=kv.first.first)return 0;
            answer=kv.first.first;
        }
        return answer;
    }
    int run(unsigned milliseconds){
        if(!DebugActiveProcess(pid_)){
            std::cerr<<"Debug attach failed: "<<GetLastError()<<"\n";return 2;
        }

        if(!DebugSetProcessKillOnExit(FALSE)){
            DebugActiveProcessStop(pid_);
            std::cerr<<"Could not disable debugger kill-on-exit; detached.\n";return 2;
        }
        std::cout<<(zoomCall_?"Engine zoom interception armed. Ctrl+C cancels before dispatch.\n":"Observation started. No camera writes. Ctrl+C ends sampling.\n")<<std::flush;
        auto start=GetTickCount64();bool ended=false,clean=true,restored=false,pendingWarning=false;unsigned events=0;
        while(!ended){
            DEBUG_EVENT e{};
            if(!WaitForDebugEvent(&e,100)){
                if(GetLastError()!=ERROR_SEM_TIMEOUT){++errors_;break;}
                if(callPending_&&!pendingWarning&&GetTickCount64()-start>=milliseconds+2000){
                    std::cerr<<"Still waiting for native call return; do not close this console.\n"<<std::flush;
                    pendingWarning=true;
                }
                if(!callPending_&&(interrupted||GetTickCount64()-start>=milliseconds||events>=50000||callComplete_))break;
                continue;
            }
            ++events;DWORD disposition=DBG_CONTINUE;
            switch(e.dwDebugEventCode){
                case CREATE_PROCESS_DEBUG_EVENT:
                    install(e.dwThreadId);
                    if(e.u.CreateProcessInfo.hFile)CloseHandle(e.u.CreateProcessInfo.hFile);
                    // The system owns debug-event process and thread handles.
                    break;
                case CREATE_THREAD_DEBUG_EVENT:install(e.dwThreadId);break;
                case EXIT_THREAD_DEBUG_EVENT:{
                    auto it=slots_.find(e.dwThreadId);
                    if(it!=slots_.end()){CloseHandle(it->second.thread);slots_.erase(it);}break;
                }
                case LOAD_DLL_DEBUG_EVENT:if(e.u.LoadDll.hFile)CloseHandle(e.u.LoadDll.hFile);break;
                case EXCEPTION_DEBUG_EVENT:disposition=onException(e);break;
                case EXIT_PROCESS_DEBUG_EVENT:ended=true;break;
            }
            const bool stop=ended||(!callPending_&&(interrupted||GetTickCount64()-start>=milliseconds||events>=50000||callComplete_));
            if(stop&&!ended){
                // All threads are stopped by the debugger while this event is pending.
                std::vector<DWORD> ids;for(auto& kv:slots_)ids.push_back(kv.first);
                for(auto tid:ids)if(!restore(tid,true)){clean=false;std::cerr<<"Slot restore failed for "<<tid<<"\n";}
                restored=slots_.empty();
            }
            if(!ContinueDebugEvent(e.dwProcessId,e.dwThreadId,disposition)){++errors_;break;}
            if(stop)break;
        }
        if(!ended){
            // Suspend each observed thread only while restoring its debug slot.
            // Keep the debugger attached until all slots have been restored.
            if(!restored){
                std::vector<DWORD> ids;for(auto& kv:slots_)ids.push_back(kv.first);
                for(DWORD tid:ids)if(!restore(tid,false)){clean=false;std::cerr<<"Slot restore failed for "<<tid<<"\n";}
            }
            if(clean&&!DebugActiveProcessStop(pid_)){clean=false;std::cerr<<"Detach failed: "<<GetLastError()<<"\n";}
        }else{
            for(auto& kv:slots_)CloseHandle(kv.second.thread);slots_.clear();
        }

        unsigned total=0,active=0;
        for(auto& kv:counts_){
            auto [tid,caller]=kv.first;auto n=kv.second;
            total+=n.total;active+=n.active;
            std::cout<<"thread="<<tid<<" returnRva=0x"<<std::hex<<caller<<std::dec<<" calls="<<n.total<<" activeController="<<n.active<<"\n";
        }
        std::cout<<"calls="<<total<<" activeController="<<active<<" skippedThreads="<<skipped_<<" errors="<<errors_<<" cleanup="<<(clean?"ok":"FAILED")<<"\n";
        if(!clean){
            // Do not exit a debugger leaving execution breakpoints installed.
            // Retry while keeping the target alive. No game memory is touched.
            std::cerr<<"Retrying cleanup. Keep this console open.\n"<<std::flush;
            while(!slots_.empty()){
                std::vector<DWORD> ids;for(auto& kv:slots_)ids.push_back(kv.first);
                for(auto tid:ids)restore(tid,false);
                if(!slots_.empty())Sleep(100);
            }
            while(!DebugActiveProcessStop(pid_)){
                DWORD exit=STILL_ACTIVE;
                if(GetExitCodeProcess(process_,&exit)&&exit!=STILL_ACTIVE)break;
                Sleep(100);
            }

            std::cerr<<"Cleanup completed.\n";
        }
        if(zoomCall_&&!callComplete_){
            if(interrupted)std::cerr<<"Zoom cancelled before dispatch.\n";
            else if(!active)std::cerr<<"No active camera updates observed. Return to the running land battle; FoC may stop rendering in the background.\n";
            else if(multipleThreads_)std::cerr<<"Multiple active camera threads observed; zoom was not dispatched.\n";
            else if(activeHits_<50)std::cerr<<"Too few active camera updates ("<<activeHits_<<"/50). Return to the game.\n";
            else std::cerr<<"Camera calls did not satisfy the verified caller or stack checks; zoom was not dispatched.\n";
        }
        return clean&&active>0&&(!zoomCall_||(callComplete_&&callVerified_&&!multipleThreads_))?0:3;
    }
};

// Fixture uses the same observer against a disposable child created by this executable.
volatile LONG sink=0;
__declspec(noinline) void fixtureUpdate(void* p){InterlockedExchangeAdd(&sink,p?1:2);}
__declspec(noinline) void fixtureZoom(void* p,float zoom,unsigned char immediate){*static_cast<float*>(p)=zoom;InterlockedExchangeAdd(&sink,immediate?1:2);}
__declspec(noinline) void fixtureZoomCaller(void* p,float zoom){fixtureZoom(p,zoom,0);InterlockedIncrement(&sink);}
uintptr_t fixtureCallRva(){
    auto start=reinterpret_cast<uintptr_t>(&fixtureZoomCaller);
    auto target=reinterpret_cast<uintptr_t>(&fixtureZoom);
    auto b=reinterpret_cast<const unsigned char*>(start);
    for(unsigned i=0;i<64;++i)if(b[i]==0xe8){
        int32_t delta=0;std::memcpy(&delta,b+i+1,4);
        if(start+i+5+delta==target)return start+i-reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    }
    return 0;
}
int wmain(int argc,wchar_t** argv){
    SetConsoleCtrlHandler(cancel,TRUE);
    if(argc==2&&(std::wstring(argv[1])==L"--fixture-child"||std::wstring(argv[1])==L"--hook-fixture-child"||std::wstring(argv[1])==L"--entry-fixture-child")){
        const bool entryFixture=std::wstring(argv[1])==L"--entry-fixture-child";
        const bool hookFixture=entryFixture||std::wstring(argv[1])==L"--hook-fixture-child";
        auto start=GetTickCount64();
        std::thread second;
        if(!hookFixture)second=std::thread([&]{Sleep(300);while(GetTickCount64()-start<3500){fixtureUpdate(reinterpret_cast<void*>(2));Sleep(15);}});
        float fixtureValue=0;
        fixtureZoomCaller(&fixtureValue,0);
        MSG msg{};if(!entryFixture)PeekMessageW(&msg,nullptr,0,0,PM_NOREMOVE);
        while(GetTickCount64()-start<(hookFixture?6000:3500)){
            while(!entryFixture&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
            fixtureUpdate(&fixtureValue);Sleep(10);
        }
        if(second.joinable())second.join();
        if(entryFixture&&(std::abs(fixtureValue-0.65f)>0.001f||sink<100))return 4;
        return 0;
    }
    bool callFixture=argc==2&&std::wstring(argv[1])==L"--entry-self-test";
    bool entryZoom=callFixture||(argc==5&&std::wstring(argv[3])==L"--entry-zoom");
    bool zoomFixture=argc==2&&std::wstring(argv[1])==L"--zoom-self-test";
    bool hookFixture=callFixture||zoomFixture||(argc==2&&std::wstring(argv[1])==L"--hook-self-test");
    bool fixture=hookFixture||(argc==2&&std::wstring(argv[1])==L"--self-test");
    bool editZoom=entryZoom||zoomFixture||(argc==5&&std::wstring(argv[3])==L"--hook-zoom");
    float zoom=0.65f;
    if(editZoom&&!zoomFixture&&!callFixture){
        wchar_t* end=nullptr;zoom=wcstof(argv[4],&end);
        if(end==argv[4]||*end||!std::isfinite(zoom)||zoom<0||zoom>1){std::cerr<<"Zoom must be between 0 and 1.\n";return 2;}
    }
    bool probe=!entryZoom&&(hookFixture||editZoom||(argc==4&&std::wstring(argv[3])==L"--hook-probe"));
    DWORD pid=0;uintptr_t base=0,target=0;PROCESS_INFORMATION pi{};
    if(fixture){
        wchar_t path[MAX_PATH]{};GetModuleFileNameW(nullptr,path,MAX_PATH);
        std::wstring cmd=L"\""+std::wstring(path)+(callFixture?L"\" --entry-fixture-child":hookFixture?L"\" --hook-fixture-child":L"\" --fixture-child");
        STARTUPINFOW si{};si.cb=sizeof(si);
        if(!CreateProcessW(path,cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)){std::cerr<<"Fixture launch failed "<<GetLastError()<<"\n";return 1;}
        pid=pi.dwProcessId;
        MODULEENTRY32W m{};m.dwSize=sizeof(m);
        bool found=false;
        for(int attempt=0;attempt<20&&!found;++attempt){
            Handle snap(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,pid));
            found=snap.h!=INVALID_HANDLE_VALUE&&Module32FirstW(snap.h,&m);
            if(!found)Sleep(50);
        }
        if(!found){std::cerr<<"Fixture module snapshot failed "<<GetLastError()<<"\n";
            CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return 1;}
        base=reinterpret_cast<uintptr_t>(m.modBaseAddr);
        target=base+(reinterpret_cast<uintptr_t>(&fixtureUpdate)-reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)));
    }else{
        if(argc!=3&&!(argc==4&&probe)&&!(argc==5&&editZoom)){std::cerr<<"Usage: camera_observe PID MODULE_BASE_DECIMAL\n";return 2;}
        wchar_t* end=nullptr;auto raw=wcstoul(argv[1],&end,10);if(!raw||*end)return 2;pid=raw;
        base=wcstoull(argv[2],&end,10);if(!base||*end||base>UINTPTR_MAX-0xb15418)return 2;
        target=base+0x2d0df0;
    }
    Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_VM_READ,FALSE,pid));
    if(!process.h){std::cerr<<"Fixture/target process open failed "<<GetLastError()<<"\n";return 1;}
    if(!fixture){
        wchar_t path[32768]{};DWORD n=32768;
        if(!QueryFullProcessImageNameW(process.h,0,path,&n))return 2;
        auto name=wcsrchr(path,L'\\');if(!name||_wcsicmp(name+1,L"StarWarsG.exe"))return 2;
        uintptr_t mode=0,vt=0;
        if(!read(process.h,base+0xb15418,mode)||!mode||!read(process.h,mode,vt)||vt!=base+0x8673a0){
            std::cerr<<"Expected active land mode.\n";return 2;
        }
        const std::array<unsigned char,14> expected{0x48,0x8b,0xc4,0x53,0x57,0x41,0x56,0x48,0x81,0xec,0xc0,0,0,0};
        std::array<unsigned char,14> actual{};
        if(!read(process.h,target,actual)||actual!=expected){std::cerr<<"Camera function identity mismatch.\n";return 2;}
    }
    Observer observer(pid,process.h,base,target,fixture);
    if(entryZoom){
        uintptr_t call=0;
        if(fixture){
            auto rva=fixtureCallRva();if(!rva){std::cerr<<"Fixture direct CALL missing.\n";return 2;}
            call=base+rva;
        }else{
            const std::array<unsigned char,5> expectedCall{0xe8,0xa0,0x34,0xe8,0xff};
            const std::array<unsigned char,18> expectedZoom{0x0f,0x57,0xd2,0x0f,0x2f,0xd1,0x77,0x0c,0xf3,0x0f,0x10,0x15,0xe8,0xf4,0x52,0x00,0xf3,0x0f};
            std::array<unsigned char,5> actualCall{};
            std::array<unsigned char,18> actualZoom{};
            if(!read(process.h,base+0x44d15b,actualCall)||actualCall!=expectedCall||
               !read(process.h,base+0x2d0600,actualZoom)||actualZoom!=expectedZoom){
                std::cerr<<"Native zoom call identity mismatch.\n";return 2;
            }
            call=base+0x44d15b;
        }
        observer.configureZoom(call,fixture?0:base+0x2d043d,zoom);
    }
    int result=observer.run(fixture?1500:entryZoom?20000:5000);
    if(!result&&probe){
        DWORD tid=observer.activeThread();
        if(!tid){std::cerr<<"No unique active controller thread. No callback installed.\n";result=3;}
        else result=hookProbe(pid,tid,fixture,editZoom,zoom);
    }
    if(fixture){
        // Let the disposable fixture finish or exit on its own.
        CloseHandle(pi.hThread);
        WaitForSingleObject(pi.hProcess,11000);
        DWORD code=1;GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hProcess);
        if(code){std::cerr<<"Fixture child exit="<<code<<"\n";return 1;}
    }
    return result;
}









