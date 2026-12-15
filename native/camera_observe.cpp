// Scoped x64 hardware execution-breakpoint observer for the pinned offline FoC build.
// Observes calls, does not write game code or game camera data.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <cstdint>
#include <array>
#include <cstring>
#include <sstream>
#include <locale>
#include <cstdlib>
#include <cwchar>
#include <iostream>
#include <map>
#include <string>
#include <utility>
#include <thread>
#include <vector>
#include "camera_hook_host.hpp"
#include "render_observe.hpp"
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
using Vec=std::array<float,3>;
void print(const Vec& v){std::cout<<"["<<v[0]<<","<<v[1]<<","<<v[2]<<"]";}
#include "selection.inc"
#include "follow.hpp"
#include "movement.hpp"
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
    bool renderMode_=false,renderPreview_=false,previewRestored_=false,previewAbort_=false;
    bool interactive_=false,interactiveStopping_=false;
    ULONGLONG interactiveStopAt_=0,lastInputPoll_=0;
    unsigned revision_=1,appliedRevision_=0;
    float interactivePose_[6]{};
    ULONGLONG lastKeyTick_=0,lastPoseReport_=0;
    bool keyMoving_=false;
    bool following_=false; ULONGLONG followFixtureStart_=0;
    FollowCamera orbit_{};
    SoldierTrack soldier_{}; std::string facingSource_;
    bool previewInput_=false,previewPad_=false;
    ULONGLONG nextIntent_=0;
    int inputMask_=-1;
    void samplePreviewKeys(){
        DWORD foreground=0;
        GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
        int mask=0;
        std::string keys;
        if(!fixture_&&foreground==pid_){
            mask=16;
            for(int i=0;i<4;++i){
                const char key=(previewPad_?"8456":"WASD")[i];
                const int vk=previewPad_?VK_NUMPAD0+(key-'0'):key;
                if(GetAsyncKeyState(vk)&0x8000){mask|=1<<i;keys+=key;}
            }
        }
        if(mask!=inputMask_){
            inputMask_=mask;nextIntent_=0;
            std::cout<<"Preview keys "<<(!mask?"unfocused":keys.empty()?"idle":keys.c_str())<<"\n"<<std::flush;
        }
    }
    void reportIntent(const SelectedObject& target,const SelectionRoot& root,
                      const std::vector<SelectedObject>& objects,ULONGLONG now){
        if(!previewInput_||now<nextIntent_)return;
        nextIntent_=now+100;
        const bool active=(inputMask_&16)!=0;
        const int forward=int(bool(inputMask_&1))-int(bool(inputMask_&4));
        const int right=int(bool(inputMask_&8))-int(bool(inputMask_&2));
        auto intent=proposeMove(target.position,interactivePose_[3],forward,right);
        // Test the parent hypothesis only against the already validated selection.
        uintptr_t parent{},manager{};
        std::string team="unknown";
        if(!fixture_&&selectionRead(process_,target.address,0x2b8,manager)&&manager==root.manager&&
           selectionRead(process_,target.address,0x2b0,parent)){
            for(const auto& obj:objects)
                if(obj.address==parent&&obj.typeName=="STORMTROOPER_TEAM"&&obj.owner==root.player)
                    team=std::to_string(obj.id);
        }
        if(!fixture_){
            for(const auto& obj:objects){
                if(obj.typeName!="STORMTROOPER_TEAM"||obj.owner!=root.player||
                   !containsMember(process_,obj.address,target.address))continue;
                const auto roster=std::to_string(obj.id);
                if(team==roster){
                    auto reason=formationReading(process_,base_,target,obj,intent.destination);
                    if(reason)std::cout<<"Formation unavailable "<<reason<<"\n";
                }
                team=team==roster?roster+"(both)":team=="unknown"?roster+"(roster)":"conflict";
                break;
            }
        }
        std::cout<<"Intent "<<target.id<<" "<<team<<" "<<active<<" "<<forward<<" "<<right
                 <<" "<<intent.destination[0]<<" "<<intent.destination[1]<<" "<<intent.destination[2]<<"\n"<<std::flush;
    }
    bool followSample(ULONGLONG now){
        if(previewInput_)samplePreviewKeys();
        SelectionRoot root{};
        std::vector<SelectedObject> objects;
        if(fixture_){
            if(!followFixtureStart_)followFixtureStart_=now;
            const auto elapsed=now-followFixtureStart_;
            if(elapsed<1400)objects.push_back({1,40165,0,{1000,2000+float(elapsed>500?elapsed-500:0)*0.02f,300},"SQUAD_STORMTROOPER"});
        }else if(!readSelection(process_,base_,root,objects)){
            return orbit_.tick&&now-orbit_.tick<200;
        }
        auto target=soldier_.update(root,objects);
        if(!target){
            if(previewInput_)std::cout<<"Preview selection "<<(objects.empty()?"empty":"tracked member absent")<<"\n"<<std::flush;
            return false;
        }
        Vec direction{};
        std::string source="fixed";
        if(orbit_.automatic){
            // Candidate retail fields following Position. Validate before use.
            float angle{};
            if(fixture_){direction={1,0,0};source="fixture";}
            else if(selectionRead(process_,target->address,0x90,direction)&&facingAngle(direction,angle))source="display";
            else if(selectionRead(process_,target->address,0x84,direction)&&facingAngle(direction,angle))source="gameplay";
            else {direction={};source=orbit_.hasHeading?"holding":"unavailable";}
            uint32_t id{};
            if(!fixture_&&(!selectionRead(process_,target->address,0x50,id)||id!=target->id))return false;
        }
        if(!orbit_.sample(target->position,now,interactivePose_,previewMatrix_,direction))return false;
        if(orbit_.hasTravel)source=now-orbit_.lastTravel<250?"movement":"last movement";
        reportIntent(*target,root,objects,now);
        if(orbit_.topDown)source="top-down";
        if(source!=facingSource_){
            facingSource_=source;std::cout<<"Facing source "<<source<<"\n"<<std::flush;
        }
        ++revision_;
        return true;
    }
    void moveInteractive(ULONGLONG now){
        if(fixture_||!previewUntil_)return;
        DWORD foregroundPid=0;GetWindowThreadProcessId(GetForegroundWindow(),&foregroundPid);
        const float dt=lastKeyTick_?float((now-lastKeyTick_)<100?now-lastKeyTick_:100)/1000.f:0.f;
        lastKeyTick_=now;
        if(foregroundPid!=pid_){keyMoving_=false;return;}
        auto key=[](int v){return (GetAsyncKeyState(v)&0x8000)!=0?1.f:0.f;};
        const float forward=key(VK_NUMPAD8)-key(VK_NUMPAD2),right=key(VK_NUMPAD6)-key(VK_NUMPAD4),up=key(VK_NUMPAD9)-key(VK_NUMPAD3);
        const float yaw=key(VK_NUMPAD7)-key(VK_NUMPAD1),pitch=key(VK_MULTIPLY)-key(VK_DIVIDE),roll=key(VK_DECIMAL)-key(VK_NUMPAD0);
        bool moving=forward||right||up||yaw||pitch||roll;
        if(!moving){keyMoving_=false;return;}
        keyMoving_=true;
        auto v=interactivePose_;
        const float speed=300.f*dt,turn=75.f*dt;
        for(int axis=0;axis<3;++axis)v[axis]+=speed*(right*previewMatrix_[axis*4]-forward*previewMatrix_[axis*4+2]+(axis==2?up:0));
        for(int axis=0;axis<3;++axis)v[axis]=(std::max)(-100000.f,(std::min)(100000.f,v[axis]));
        v[3]=std::remainder(v[3]+yaw*turn,360.f);v[4]=(std::max)(-89.f,(std::min)(89.f,v[4]+pitch*turn));v[5]=std::remainder(v[5]+roll*turn,360.f);
        previewMatrix_=makeRenderMatrix(v[0],v[1],v[2],v[3],v[4],v[5]);++revision_;
    }
    std::string inputBuffer_;
    HANDLE inputPipe_=nullptr;
    uintptr_t previewController_=0;
    void stopInteractive(){
        if(!interactiveStopping_){interactiveStopping_=true;interactiveStopAt_=GetTickCount64();std::cout<<"Free camera stopping.\n"<<std::flush;}
    }
    void pollInteractive(){
        if(!interactive_)return;
        auto now=GetTickCount64();
        if(interrupted||previewAbort_)stopInteractive();
        if(interactiveStopping_||now-lastInputPoll_<10)return;
        lastInputPoll_=now;
        if(previewController_&&!fixture_){
            uintptr_t mode=0,vt=0,controller=0;
            if(!read(process_,base_+0xb15418,mode)||!mode||!read(process_,mode,vt)||vt!=base_+0x8673a0||
               !read(process_,mode+0x330,controller)||controller!=previewController_){
                std::cerr<<"Land controller changed; ending free camera.\n";stopInteractive();return;
            }
        }
        DWORD available=0;
        if(!PeekNamedPipe(inputPipe_,nullptr,0,nullptr,&available,nullptr)){stopInteractive();return;}
        if(following_){
            if(now-orbit_.tick>=16&&!followSample(now)){
                std::cout<<"Follow target lost. Restoring RTS camera.\n"<<std::flush;
                stopInteractive();return;
            }
        }else moveInteractive(now);
        if(!available)return;
        char bytes[1024];DWORD got=0;
        if(!ReadFile(inputPipe_,bytes,available<sizeof(bytes)?available:sizeof(bytes),&got,nullptr)||!got){stopInteractive();return;}
        inputBuffer_.append(bytes,got);
        size_t end;
        while((end=inputBuffer_.find('\n'))!=std::string::npos){
            auto line=inputBuffer_.substr(0,end);inputBuffer_.erase(0,end+1);
            if(line=="STOP"){stopInteractive();return;}
            if(line.size()>256)continue;
            std::istringstream in(line);in.imbue(std::locale::classic());
            std::string op,extra;float v[6]{};
            if(following_){
                if(line=="INPUT 1"||line=="INPUT 2"||line=="INPUT 0"){
                    previewPad_=line=="INPUT 2";previewInput_=line!="INPUT 0";nextIntent_=0;inputMask_=-1;
                    if(previewInput_)std::cout<<"Input layout "<<(previewPad_?"numpad":"wasd")<<"\n";
                    std::cout<<"Input preview "<<previewInput_<<"\n"<<std::flush;
                    continue;
                }
                FollowCamera next=orbit_;
                if((in>>op>>next.distance>>next.height>>next.bearing>>next.smoothing)&&
                    op=="FOLLOW"){
                    in>>std::ws;
                    if(!in.eof()&&!(in>>next.automatic))continue;
                    in>>std::ws;
                    if(!in.eof()&&!(in>>next.topDown))continue;
                    if(!(in>>extra)&&next.valid())orbit_=next;
                }
                continue;
            }
            if(!(in>>op>>v[0]>>v[1]>>v[2]>>v[3]>>v[4]>>v[5])||op!="POSE"||(in>>extra))continue;
            bool finite=true;for(float a:v)finite&=std::isfinite(a);
            if(!finite||std::abs(v[3])>360||std::abs(v[4])>89||std::abs(v[5])>180)continue;
            auto m=makeRenderMatrix(v[0],v[1],v[2],v[3],v[4],v[5]);
            if(!renderMatrixValid(m)||std::abs(renderDeterminant(m)-1)>0.01)continue;
            previewMatrix_=m;std::memcpy(interactivePose_,v,sizeof(v));keyMoving_=false;++revision_;
        }
        if(inputBuffer_.size()>256){std::cerr<<"Free camera input exceeded line limit.\n";stopInteractive();}
    }
    unsigned previewWrites_=0,previewCopies_=0,previewDuration_=0;
    ULONGLONG previewUntil_=0,previewProgress_=0;
    DWORD previewThread_=0;
    uintptr_t previewCamera_=0,previewInner_=0;
    RenderMatrix previewMatrix_{};
    bool writeArgument(uintptr_t address,const RenderMatrix& matrix){
        MEMORY_BASIC_INFORMATION mbi{};
        if(!address||!VirtualQueryEx(process_,reinterpret_cast<const void*>(address),&mbi,sizeof(mbi))||
           mbi.State!=MEM_COMMIT||mbi.Protect!=PAGE_READWRITE)return false;
        auto start=reinterpret_cast<uintptr_t>(mbi.BaseAddress);
        if(address<start||address-start>mbi.RegionSize||mbi.RegionSize-(address-start)<sizeof(matrix))return false;
        SIZE_T n=0;
        return WriteProcessMemory(process_,reinterpret_cast<void*>(address),matrix.data(),sizeof(matrix),&n)&&n==sizeof(matrix);
    }
    unsigned renderMatches_=0,renderMismatches_=0,renderRejected_=0;
    std::map<DWORD,RenderObservation> renderPending_;
    bool beginRender(CONTEXT& c,DWORD tid,HANDLE thread,uintptr_t ret){
        if(!fixture_&&ret!=base_+0x2d046e)return false;
        RenderObservation sample{};
        sample.camera=c.Rcx;sample.ret=ret;sample.stack=c.Rsp;sample.argument=c.Rdx;
        if(!sample.camera||!read(process_,sample.camera+0x40,sample.inner)||!sample.inner||
           !read(process_,c.Rdx,sample.matrix)||!renderMatrixValid(sample.matrix)){++renderRejected_;return false;}
        if(!fixture_){
            uintptr_t mode=0,vt=0,controller=0;RenderMatrix source{};
            if(!read(process_,base_+0xb15418,mode)||!mode||!read(process_,mode,vt)||vt!=base_+0x8673a0||
               !read(process_,mode+0x330,controller)||!controller||
               !read(process_,controller+0xc8,source)||!renderMatrixEqual(sample.matrix,source)){
                ++renderRejected_;return false;
            }
            if(interactive_&&previewController_&&controller!=previewController_){stopInteractive();return false;}
            if(interactive_)previewController_=controller;
        }
        // The observed callsite uses a temporary matrix at caller RSP+0x20.
        // At callee entry the pushed return address makes it RSP+0x28.
        if(renderPreview_&&!previewAbort_&&!interrupted&&!interactiveStopping_&&renderMatches_>=5){
            if(!fixture_&&sample.argument!=sample.stack+0x28){
                ++renderRejected_;previewAbort_=true;std::cerr<<"Preview refused: argument is not the verified stack temporary.\n";
            }else if(!previewUntil_){
                previewThread_=tid;previewCamera_=sample.camera;previewInner_=sample.inner;
                previewUntil_=interactive_?UINT64_MAX:GetTickCount64()+previewDuration_;
                if(interactive_)std::cout<<"Free camera active thread="<<tid<<"\n"<<std::flush;
                else std::cout<<"Render preview started on thread="<<tid<<" durationMs="<<previewDuration_<<"\n"<<std::flush;
            }
            if(previewUntil_&&GetTickCount64()<previewUntil_&&!previewAbort_){
                if(tid!=previewThread_||sample.camera!=previewCamera_||sample.inner!=previewInner_){
                    previewAbort_=true;std::cerr<<"Render identity changed; preview stopped.\n";
                }else{
                    sample.original=sample.matrix;
                    if(!writeArgument(sample.argument,previewMatrix_)){
                        previewAbort_=true;++errors_;
                        if(!writeArgument(sample.argument,sample.original))std::cerr<<"Failed to restore argument after write failure.\n";
                    }else{sample.matrix=previewMatrix_;sample.overridden=true;sample.revision=revision_;std::memcpy(sample.pose.data(),interactivePose_,sizeof(interactivePose_));++previewWrites_;}
                }
            }
        }
        c.Dr0=ret;c.Dr6&=~1ull;c.EFlags|=0x10000;
        if(!SetThreadContext(thread,&c)){
            if(sample.overridden&&!writeArgument(sample.argument,sample.original))std::cerr<<"Argument restoration failed.\n";
            c.Dr0=target_;++errors_;previewAbort_=true;return false;
        }
        renderPending_[tid]=sample;return true;
    }
    bool finishRender(CONTEXT& c,DWORD tid,HANDLE thread){
        auto it=renderPending_.find(tid);
        if(it==renderPending_.end()||c.Rip!=it->second.ret)return false;
        const auto sample=it->second;
        RenderMatrix wrapper{},inner{};
        uintptr_t innerPtr=0;
        bool ok=c.Rsp==sample.stack+8&&read(process_,sample.camera+0x10,wrapper)&&
            read(process_,sample.camera+0x40,innerPtr)&&innerPtr==sample.inner&&
            read(process_,innerPtr,inner)&&renderMatrixEqual(sample.matrix,wrapper)&&renderMatrixEqual(sample.matrix,inner);
        if(sample.overridden){
            if(!writeArgument(sample.argument,sample.original)){++errors_;previewAbort_=true;std::cerr<<"Stack argument restoration failed.\n";}
            if(ok){
                ++previewCopies_;
                if(interactive_&&sample.revision!=appliedRevision_){
                    appliedRevision_=sample.revision;auto now=GetTickCount64();
                    if((!following_&&!keyMoving_)||now-lastPoseReport_>=100){
                        lastPoseReport_=now;std::cout<<"Free camera pose applied revision="<<appliedRevision_<<" eye=["<<sample.matrix[3]<<","<<sample.matrix[7]<<","<<sample.matrix[11]<<"] pose=";
                        for(int i=0;i<6;++i)std::cout<<(i?" ":"")<<sample.pose[i];
                        std::cout<<"\n"<<std::flush;
                    }
                }
            }else previewAbort_=true;
            if(previewCopies_==1)std::cout<<"Custom render transform copied successfully.\n"<<std::flush;
            auto now=GetTickCount64();
            if(!previewProgress_||now-previewProgress_>=1000){
                previewProgress_=now;if(interactive_)std::cout<<"Free camera progress copies="<<previewCopies_<<" revision="<<appliedRevision_<<"\n"<<std::flush;
                else std::cout<<"Preview progress copies="<<previewCopies_<<" remainingMs="<<(now<previewUntil_?previewUntil_-now:0)<<"\n"<<std::flush;
            }
        }else if(previewUntil_&&(GetTickCount64()>=previewUntil_||previewAbort_||interrupted||interactiveStopping_)&&ok){
            previewRestored_=true;std::cout<<"Original render transform resumed.\n"<<std::flush;
        }
        if(ok)++renderMatches_;else ++renderMismatches_;
        if((ok&&renderMatches_<=5)||!ok){
            const auto& m=sample.matrix;
            std::cout<<"render thread="<<tid<<" wrapper=0x"<<std::hex<<sample.camera<<" inner=0x"<<sample.inner<<std::dec
                     <<" eye=["<<m[3]<<","<<m[7]<<","<<m[11]<<"] determinant="<<renderDeterminant(m)
                     <<" copied="<<ok<<" matrix=[";
            for(size_t i=0;i<m.size();++i)std::cout<<(i?",":"")<<m[i];
            std::cout<<"]\n";
        }
        renderPending_.erase(it);
        c.Dr0=target_;c.Dr6&=~1ull;c.EFlags|=0x10000;
        if(!SetThreadContext(thread,&c)){++errors_;restore(tid,true);}
        return true;
    }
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
        if(renderMode_&&finishRender(c,e.dwThreadId,it->second.thread))return DBG_CONTINUE;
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
            if(renderMode_){
                if(beginRender(c,e.dwThreadId,it->second.thread,ret)){++count.active;return DBG_CONTINUE;}
            }else if(activeController(c.Rcx)){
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
    void configureRender(){renderMode_=true;}
    bool configureInteractive(const RenderMatrix& m,const float* pose){
        inputPipe_=GetStdHandle(STD_INPUT_HANDLE);
        if(!inputPipe_||inputPipe_==INVALID_HANDLE_VALUE||GetFileType(inputPipe_)!=FILE_TYPE_PIPE)return false;
        configurePreview(m,0);std::memcpy(interactivePose_,pose,sizeof(interactivePose_));interactive_=true;return true;
    }
    bool configureFollow(FollowCamera settings){
        orbit_=settings;following_=true;
        if(!followSample(GetTickCount64())){
            std::cerr<<"Select a locally owned Stormtrooper squad in a land battle first.\n";return false;
        }
        std::cout<<"Following soldier "<<soldier_.id<<"\n"<<std::flush;
        return true;
    }
    bool interactiveDeadline(ULONGLONG start){
        auto now=GetTickCount64();
        if(!interactive_)return false;
        if(!previewUntil_&&now-start>=20000)stopInteractive();
        return interactiveStopping_&&(previewRestored_||!previewWrites_||now-interactiveStopAt_>=2000);
    }
    void configurePreview(const RenderMatrix& m,unsigned duration){renderMode_=renderPreview_=true;previewMatrix_=m;previewDuration_=duration;}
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
        std::cout<<(renderPreview_?"Render preview armed. Ctrl+C ends preview. Custom transform is passed to the native setter.\n":zoomCall_?"Engine zoom interception armed. Ctrl+C cancels before dispatch.\n":"Observation started. No camera writes. Ctrl+C ends sampling.\n")<<std::flush;
        auto start=GetTickCount64();bool ended=false,clean=true,restored=false,pendingWarning=false;unsigned events=0;
        while(!ended){
            pollInteractive();
            DEBUG_EVENT e{};
            if(!WaitForDebugEvent(&e,100)){
                if(GetLastError()!=ERROR_SEM_TIMEOUT){++errors_;break;}
                if(callPending_&&!pendingWarning&&GetTickCount64()-start>=milliseconds+2000){
                    std::cerr<<"Still waiting for native call return; do not close this console.\n"<<std::flush;
                    pendingWarning=true;
                }
                bool pendingOverride=false;for(const auto& item:renderPending_)pendingOverride|=item.second.overridden;
                const bool previewExpired=renderPreview_&&!interactive_&&previewUntil_&&GetTickCount64()>=previewUntil_+2000;
                if(!callPending_&&(!pendingOverride||renderPreview_)&&(interactive_?interactiveDeadline(start):(interrupted||previewExpired||GetTickCount64()-start>=milliseconds||events>=50000||callComplete_)))break;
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
                    renderPending_.erase(e.dwThreadId);
                    auto it=slots_.find(e.dwThreadId);
                    if(it!=slots_.end()){CloseHandle(it->second.thread);slots_.erase(it);}break;
                }
                case LOAD_DLL_DEBUG_EVENT:if(e.u.LoadDll.hFile)CloseHandle(e.u.LoadDll.hFile);break;
                case EXCEPTION_DEBUG_EVENT:disposition=onException(e);break;
                case EXIT_PROCESS_DEBUG_EVENT:ended=true;break;
            }
            const bool previewExpired=renderPreview_&&!interactive_&&previewUntil_&&GetTickCount64()>=previewUntil_+2000;
            const bool stop=ended||(!callPending_&&(interactive_?interactiveDeadline(start):(interrupted||GetTickCount64()-start>=milliseconds||events>=50000||callComplete_||(renderMode_&&!renderPreview_&&renderMatches_>=30)||previewRestored_||previewExpired)));
            bool pendingOverride=false;
            for(const auto& item:renderPending_)pendingOverride|=item.second.overridden;
            if(stop&&!ended&&(!pendingOverride||renderPreview_)){
                // All threads are stopped by the debugger while this event is pending.
                std::vector<DWORD> ids;for(auto& kv:slots_)ids.push_back(kv.first);
                for(auto tid:ids)if(!restore(tid,true)){clean=false;std::cerr<<"Slot restore failed for "<<tid<<"\n";}
                restored=slots_.empty();
            }
            if(!ContinueDebugEvent(e.dwProcessId,e.dwThreadId,disposition)){++errors_;break;}
            if(stop&&(!pendingOverride||renderPreview_))break;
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
        if(renderMode_){
            if(renderPreview_&&!previewRestored_&&previewWrites_>0)
                std::cerr<<"Original pose return was not observed. Breakpoints detached; normal controller resumes on the next render update.\n";
            std::cout<<"Render copies verified="<<renderMatches_<<" mismatches="<<renderMismatches_<<" rejected="<<renderRejected_<<"\n";
            if(renderPreview_){
                std::cout<<"Preview writes="<<previewWrites_<<" copies="<<previewCopies_<<" restored="<<previewRestored_<<"\n";
                return clean&&previewCopies_>0&&previewWrites_==previewCopies_&&previewRestored_&&!previewAbort_&&!errors_?0:3;
            }
            return clean&&renderMatches_>0&&!renderMismatches_&&!errors_?0:3;
        }
        return clean&&active>0&&(!zoomCall_||(callComplete_&&callVerified_&&!multipleThreads_))?0:3;
    }
};

// Fixture uses the same observer against a disposable child created by this executable.
volatile LONG sink=0;
struct FixtureRender{uintptr_t pad[2]{};RenderMatrix matrix{};RenderMatrix* inner;};
static_assert(offsetof(FixtureRender,matrix)==0x10&&offsetof(FixtureRender,inner)==0x40);
__declspec(noinline) void fixtureSetTransform(FixtureRender* c,const RenderMatrix* m){
    c->matrix=*m;*c->inner=*m;InterlockedIncrement(&sink);
}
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
    if(argc==2&&(std::wstring(argv[1])==L"--render-fixture-child"||std::wstring(argv[1])==L"--preview-fixture-child")){
        const bool previewFixture=std::wstring(argv[1])==L"--preview-fixture-child";
        unsigned custom=0;
        RenderMatrix source{1,0,0,10,0,1,0,20,0,0,1,30},inner{};
        FixtureRender c{};c.inner=&inner;
        auto start=GetTickCount64();
        while(GetTickCount64()-start<3500){source[3]+=1;fixtureSetTransform(&c,&source);
            if(c.matrix[3]==1000)++custom;Sleep(10);}
        if(previewFixture&&!custom)return 2;
        return renderMatrixEqual(source,c.matrix)&&renderMatrixEqual(source,inner)&&sink>100?0:1;
    }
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
    bool followFixture=argc==2&&std::wstring(argv[1])==L"--follow-render-test";
    bool interactiveFixture=followFixture||(argc==2&&std::wstring(argv[1])==L"--interactive-self-test");
    if(argc==2&&std::wstring(argv[1])==L"--follow-self-test"){
        if(!formationTest()||!membershipTest()||!movementTest()||!followTest()||!selectionTest())return 1;
        std::cout<<"Follow camera geometry and smoothing OK\n";return 0;
    }
    bool follow=(argc==8||argc==9||argc==10)&&std::wstring(argv[3])==L"--follow";
    FollowCamera settings{};
    if(follow){
        float* fields[]={&settings.distance,&settings.height,&settings.bearing,&settings.smoothing,&settings.automatic,&settings.topDown};
        for(int i=0;i<argc-4;++i){
            wchar_t* end=nullptr;*fields[i]=wcstof(argv[4+i],&end);
            if(end==argv[4+i]||*end)return 2;
        }
        if(!settings.valid())return 2;
    }
    bool interactive=follow||interactiveFixture||(argc==10&&std::wstring(argv[3])==L"--render-interactive");
    bool previewFixture=interactiveFixture||(argc==2&&std::wstring(argv[1])==L"--preview-self-test");
    bool preview=interactive||previewFixture||(argc==11&&std::wstring(argv[3])==L"--render-preview");
    bool renderFixture=previewFixture||(argc==2&&std::wstring(argv[1])==L"--render-self-test");
    bool renderProbe=preview||renderFixture||(argc==4&&std::wstring(argv[3])==L"--render-probe");
    float params[7]{1000,2000,300,90,-20,10,0.5f};
    if(preview&&!previewFixture&&!follow)for(int i=0;i<(interactive?6:7);++i){
        wchar_t* end=nullptr;params[i]=wcstof(argv[4+i],&end);
        if(end==argv[4+i]||*end||!std::isfinite(params[i])){std::cerr<<"Invalid preview value.\n";return 2;}
    }
    RenderMatrix desired=makeRenderMatrix(params[0],params[1],params[2],params[3],params[4],params[5]);
    if(preview&&(!renderMatrixValid(desired)||std::abs(renderDeterminant(desired)-1)>0.01||
       std::abs(params[3])>360||std::abs(params[4])>89||std::abs(params[5])>180||
       (!interactive&&(params[6]<(previewFixture?0.5f:1.f)||params[6]>15)))){
        std::cerr<<"Preview values outside bounds (duration 1-15 seconds, pitch -89..89).\n";return 2;
    }
    bool callFixture=argc==2&&std::wstring(argv[1])==L"--entry-self-test";
    bool entryZoom=callFixture||(argc==5&&std::wstring(argv[3])==L"--entry-zoom");
    bool zoomFixture=argc==2&&std::wstring(argv[1])==L"--zoom-self-test";
    bool hookFixture=callFixture||zoomFixture||(argc==2&&std::wstring(argv[1])==L"--hook-self-test");
    bool fixture=renderFixture||hookFixture||(argc==2&&std::wstring(argv[1])==L"--self-test");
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
        std::wstring cmd=L"\""+std::wstring(path)+(previewFixture?L"\" --preview-fixture-child":renderFixture?L"\" --render-fixture-child":callFixture?L"\" --entry-fixture-child":hookFixture?L"\" --hook-fixture-child":L"\" --fixture-child");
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
        target=base+((renderFixture?reinterpret_cast<uintptr_t>(&fixtureSetTransform):reinterpret_cast<uintptr_t>(&fixtureUpdate))-reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)));
    }else{
        if(!follow&&argc!=3&&!(argc==4&&(probe||renderProbe))&&!(argc==5&&editZoom)&&!(argc==11&&preview)&&!(argc==10&&interactive)){std::cerr<<"Usage: camera_observe PID MODULE_BASE_DECIMAL\n";return 2;}
        wchar_t* end=nullptr;auto raw=wcstoul(argv[1],&end,10);if(!raw||*end)return 2;pid=raw;
        base=wcstoull(argv[2],&end,10);if(!base||*end||base>UINTPTR_MAX-0xb15418)return 2;
        target=base+(renderProbe?0x261bd0:0x2d0df0);
    }
    Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_VM_READ|(preview?PROCESS_VM_WRITE|PROCESS_VM_OPERATION|PROCESS_QUERY_INFORMATION:0),FALSE,pid));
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
        const std::array<unsigned char,14> renderEntry{0x8b,0x02,0x89,0x41,0x10,0x8b,0x42,0x04,0x89,0x41,0x14,0x8b,0x42,0x08};
        if(!read(process.h,target,actual)||actual!=(renderProbe?renderEntry:expected)){std::cerr<<"Camera function identity mismatch.\n";return 2;}
        if(renderProbe){
            const std::array<unsigned char,5> renderCall{0xe8,0x62,0x17,0xf9,0xff};
            std::array<unsigned char,5> actualCall{};
            if(!read(process.h,base+0x2d0469,actualCall)||actualCall!=renderCall){std::cerr<<"Render call identity mismatch.\n";return 2;}
        }
    }
    Observer observer(pid,process.h,base,target,fixture);
    if(interactive){if(!observer.configureInteractive(desired,params)){std::cerr<<"Interactive mode requires a control pipe.\n";return 2;}if((follow||followFixture)&&!observer.configureFollow(settings))return 2;}
    else if(preview)observer.configurePreview(desired,static_cast<unsigned>(params[6]*1000));
    else if(renderProbe)observer.configureRender();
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
    int result=observer.run(fixture?1500:preview?20000+static_cast<unsigned>(params[6]*1000):entryZoom?20000:5000);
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
