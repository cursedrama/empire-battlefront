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
#include "soldier_mouse.hpp"
#include "movement.hpp"
#include "soldier_keys.hpp"
// One local output per call. FoC recomputes the unshifted destination on release.
struct SixUnitTrial {
    ULONGLONG baseline{},start{};
    DWORD thread{};
    unsigned writes{},released{};
    float shift{};
    Vec origin{},neutral{},center{},sibling{},slot{};
    bool stopped{};
    float step(ULONGLONG now,DWORD tid,bool ready,const Vec& member,const Vec& desired,
               const Vec& team,const Vec& other,const Vec& base,bool manual=false){
        if(stopped)return 0;
        if(!ready){
            if(start)stopped=true;
            baseline=0;return 0;
        }
        if(!baseline){
            baseline=now;thread=tid;origin=member;neutral=desired;center=team;sibling=other;slot=base;
            return 0;
        }
        if(thread!=tid||team!=center||slot!=base||std::hypot(desired[0]-neutral[0],desired[1]-neutral[1])>1.f){
            stopped=true;return 0;
        }
        if(!start){
            if(now-baseline<1000)return 0;
            if(std::hypot(member[0]-origin[0],member[1]-origin[1])>.1f||
               std::hypot(other[0]-sibling[0],other[1]-sibling[1])>.1f||
               std::hypot(member[0]-desired[0],member[1]-desired[1])>3.9f){stopped=true;return 0;}
            start=now;
            shift=desired[0]>=team[0]?6.f:-6.f;
        }
        if(manual)return 0;
        if(now-start>=2000||writes>=80){++released;return 0;}
        return shift;
    }
};
static int padKeys(){
    int mask=0;
    for(int k=0;k<4;++k)if(GetAsyncKeyState(VK_NUMPAD0+("8456"[k]-'0'))&0x8000)mask|=1<<k;
    return mask;
}
struct PadTrial {
    bool armed=false;
    ULONGLONG until=0;
    Vec offset(ULONGLONG now,bool ready,int keys,const RenderMatrix& camera){
        if(!ready||(until&&now>=until)||!renderMatrixValid(camera)){armed=false;return {};}
        if(!keys){armed=true;return {};}
        if(!armed)return {};
        int f=int(bool(keys&1))-int(bool(keys&4)),r=int(bool(keys&8))-int(bool(keys&2));
        float n=std::hypot(camera[0],camera[4])*std::hypot(float(f),float(r));
        if(n<.95f)return {};
        return {6.f*(r*camera[0]-f*camera[4])/n,6.f*(r*camera[4]+f*camera[0])/n,0};
    }
};
// Recompute from actual progress, so repeated calls while blocked cannot build up distance.
static Vec walkingOffset(Vec position,Vec neutral,Vec intent,float limit=36.f){
    if(intent[0]==0&&intent[1]==0)return {};
    Vec d{position[0]-neutral[0]+2*intent[0],position[1]-neutral[1]+2*intent[1],0};
    const float radius=std::hypot(d[0],d[1]);
    if(radius>limit){d[0]*=limit/radius;d[1]*=limit/radius;}
    return d;
}
struct HoldPosition {
    bool moving=false,holding=false;
    Vec anchor{};
    Vec update(bool enabled,bool recall,Vec pos,Vec neutral,Vec intent,float limit){
        if(!enabled||recall){moving=holding=false;return {};}
        if(intent[0]||intent[1]){
            moving=true;holding=false;
            return walkingOffset(pos,neutral,intent,limit);
        }
        // Capture actual world XY once. Never chase the release-frame lead point.
        if(moving){anchor=pos;moving=false;holding=true;}
        if(!holding)return {};
        Vec d{anchor[0]-neutral[0],anchor[1]-neutral[1],0};
        const float radius=std::hypot(d[0],d[1]);
        if(radius>limit){d[0]*=limit/radius;d[1]*=limit/radius;}
        return d;
    }
};
// FoC may stop producing movement callbacks while its window is inactive.
// Only clear local input state. Never restore an old position on refocus.
static void releaseSoldierInput(SixUnitTrial& pulse,PadTrial& pad,HoldPosition& hold){
    pulse.start=pulse.baseline=0;
    pad.armed=false;
    hold={};
}
struct CycleRequest {
    ULONGLONG requested{},settled{};
    bool ready(ULONGLONG now,bool neutral){
        if(!neutral){settled=0;return false;}
        if(!settled)settled=now;
        return now-settled>=300;
    }
};
static bool trialTest(){
    CycleRequest cycle{10};
    if(!soldierKeyTest()||cycle.ready(20,true)||cycle.ready(310,false)||
       cycle.ready(400,true)||!cycle.ready(700,true))return false;
    Vec slotCenter{100,200,10},forward{0,6,0};
    HoldPosition hold;
    Vec release{100,226,11},later{100,227,12};
    if(hold.update(true,false,release,slotCenter,{},72)!=Vec{}||
       hold.update(true,false,release,slotCenter,forward,72)!=Vec{0,38,0}||
       hold.update(true,false,release,slotCenter,{},72)!=Vec{0,26,0}||
       hold.update(true,false,later,slotCenter,{},72)!=Vec{0,26,0}||
       hold.update(true,true,later,slotCenter,forward,72)!=Vec{}||
       hold.update(true,false,later,slotCenter,{},72)!=Vec{})return false;
    hold.update(true,false,later,slotCenter,forward,72);
    hold.update(true,false,later,slotCenter,{},72);
    if(!hold.holding||hold.update(false,false,later,slotCenter,{},72)!=Vec{}||hold.holding)return false;
    if(walkingOffset({100,215,10},slotCenter,forward)!=Vec{0,27,0}||
       walkingOffset({100,230,10},slotCenter,forward)!=Vec{0,36,0}||
       walkingOffset({100,230,10},slotCenter,{})!=Vec{}||
       walkingOffset({100,230,10},slotCenter,{0,-6,0})!=Vec{0,18,0})return false;
    PadTrial pad;
    auto camera=makeRenderMatrix(0,0,1,90,-45,0);
    if(pad.offset(0,true,1,camera)!=Vec{}||pad.offset(1,true,0,camera)!=Vec{})return false;
    SixUnitTrial paused{};
    paused.start=2000;paused.baseline=1000;paused.writes=12;
    PadTrial active{true,UINT64_MAX};
    HoldPosition anchor{false,true,release};
    releaseSoldierInput(paused,active,anchor);
    if(paused.start||paused.baseline||paused.writes!=12||anchor.holding||anchor.moving||
       active.armed||active.until!=UINT64_MAX||active.offset(45000,true,1,camera)!=Vec{}||
       active.offset(45001,true,0,camera)!=Vec{}||active.offset(45002,true,1,camera)[1]!=6)return false;
    PadTrial walk;
    SoldierCamera orbit;
    float pose[6]{};RenderMatrix turned{};
    walk.offset(10,true,0,camera);
    if(walk.offset(20,true,1,camera)[1]!=6)return false;
    orbit.look(750,300);
    if(!orbit.sample({},pose,turned)||walk.offset(30,true,1,turned)[0]!=6||
       walk.offset(40,true,8,turned)[1]!=-6)return false;
    auto diag=walk.offset(50,true,9,turned);
    if(diag[0]<=0||diag[1]>=0||std::abs(std::hypot(diag[0],diag[1])-6)>.001f)return false;
    auto diagonal=pad.offset(2,true,9,camera);
    auto edge=walkingOffset({150,250,10},slotCenter,diagonal,72);
    auto turn=walkingOffset({100,250,10},slotCenter,pad.offset(3,true,8,camera),72);
    if(std::abs(std::hypot(edge[0],edge[1])-72)>.001f||std::abs(edge[0]-edge[1])>.001f||
       turn!=Vec{12,50,0}||walkingOffset({150,250,10},slotCenter,{},72)!=Vec{})return false;
    if(std::abs(std::hypot(diagonal[0],diagonal[1])-6)>.001f||
       pad.offset(3,true,1,camera)[1]!=6||pad.offset(4,true,2,camera)[0]!=-6||
       pad.offset(5,true,4,camera)[1]!=-6||pad.offset(6,true,8,camera)[0]!=6||
       pad.offset(7,true,5,camera)!=Vec{}||pad.offset(8,false,8,camera)!=Vec{}||
       pad.offset(9,true,8,camera)!=Vec{}||pad.offset(10,true,0,camera)!=Vec{}||
       pad.offset(11,true,1,makeRenderMatrix(0,0,1,0,-45,0))[0]!=6)return false;
    Vec p{10,5,2},team{},other{2,3,4},slot{0,12,0};
    for(int reason=0;reason<5;++reason){
        SixUnitTrial t;
        if(t.step(1,7,true,p,p,team,other,slot)||t.step(1001,7,true,p,p,team,other,slot)!=6)return false;
        Vec moved{15,5,2};
        if(t.step(1200,7,true,moved,p,team,other,slot)!=6)return false;
        if(t.step(reason==0?3001:1300,reason==1?8:7,reason!=2,moved,p,
                  reason==3?p:team,other,reason==4?p:slot))return false;
        if(t.step(3100,7,true,moved,p,team,other,slot))return false;
    }
    return true;
}
struct Slot {
    DWORD tid;
    HANDLE thread;
    DWORD64 dr0,dr7,dr1;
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
    uintptr_t secondSite_=0;
    unsigned secondHits_=0;
    ULONGLONG lastFollowCopy_=0;
    bool fixture_;
    bool formationProbe_=false;
    struct Pair {
        SelectedObject team,member[2];
        uintptr_t data[2]{},manager{};
    } pair_;
    bool paired_=false;
    bool trial_=false;
    bool panelSoldier_=false;
    SoldierCamera attached_{};
    SoldierMouse mouse_{};
    SoldierKey exitKey_,nextKey_;
    CycleRequest cycle_{};
    std::vector<uintptr_t> memberOrder_;
    std::string soldierStatus_;
    ULONGLONG sessionStart_{},nextTrace_{};
    int lastKeys_=-1;
    bool lastRecall_=false;
    SixUnitTrial pulse_{};
    bool keypad_=false;
    bool walking_=false;
    bool holdMode_=false;
    HoldPosition hold_{};
    float walkLimit_=36;
    std::map<uintptr_t,SelectedObject> controls_;
    float controlPeak_=0;
    PadTrial pad_{};
    unsigned samples_[2]{};
    ULONGLONG nextSample_[2]{};
    bool selectedPair(Pair& out,const wchar_t* choice=nullptr,uintptr_t next=0){
        SelectionRoot root{};
        std::vector<SelectedObject> objects;
        if(!readSelection(process_,base_,root,objects))return false;
        out.manager=root.manager;
        for(const auto& o:objects)if(o.typeName=="STORMTROOPER_TEAM"&&o.owner==root.player){
            if(out.team.address)return false;
            out.team=o;
        }
        if(!out.team.address)return false;
        if(walking_){
            uintptr_t roster{};
            int count{};
            if(!selectionRead(process_,out.team.address,0x110,roster)||
               !selectionRead(process_,roster,0x18,count)||count<2||count>256)return false;
            int seen=0;
            for(const auto& o:objects){
                if(o.typeName!="SQUAD_STORMTROOPER"||o.owner!=root.player)continue;
                uintptr_t parent{};
                if(!selectionRead(process_,o.address,0x2b0,parent)||parent!=out.team.address)return false;
                if(!paired_){
                    memberOrder_.push_back(o.address);
                    if(!containsMember(process_,parent,o.address)||!controls_.emplace(o.address,o).second)return false;
                }else{
                    auto it=controls_.find(o.address);
                    if(it==controls_.end()||it->second.id!=o.id)return false;
                    if(o.address!=pair_.member[0].address){
                        const auto& p=it->second.position;
                        const float drift=std::hypot(o.position[0]-p[0],o.position[1]-p[1]);
                        if(!std::isfinite(drift))return false;
                        if(drift>controlPeak_)controlPeak_=drift;
                        if(drift>.5f)pulse_.stopped=true;
                    }
                }
                ++seen;
            }
            if(seen!=count||controls_.size()!=size_t(count))return false;
        }
        const auto first=next?next:pair_.member[0].address;
        const auto second=next?pair_.member[0].address:pair_.member[1].address;
        if(choice&&!prioritizeSoldier(root,objects,choice))return false;
        int i=0;
        for(const auto& o:objects){
            if(o.typeName!="SQUAD_STORMTROOPER"||o.owner!=root.player)continue;
            if(paired_&&o.address!=first&&o.address!=second)continue;
            uintptr_t parent{},manager{},data{},vt{};
            if(!selectionRead(process_,o.address,0x2b0,parent)||parent!=out.team.address||
               !selectionRead(process_,o.address,0x2b8,manager)||manager!=root.manager||
               !containsMember(process_,parent,o.address)||
               !selectionRead(process_,o.address,0xa8,data)||!selectionRead(process_,data,0,vt)||
               vt!=base_+0x8998b0)return false;
            const int index=paired_?int(o.address==second):i;
            out.member[index]=o;out.data[index]=data;
            if(++i==2)break;
        }
        return i==2&&out.data[0]&&out.data[1]&&out.data[0]!=out.data[1]&&out.member[0].id!=out.member[1].id;
    }
    static constexpr uintptr_t desiredExit=0x62c3a7;
    static constexpr uintptr_t inlineRead=0x62d931;
    static constexpr uintptr_t stateCall=0x62cb09;
    static constexpr uintptr_t recoveryCompare=0x62bd41;
    struct SquadMember {
        SelectedObject object;
        unsigned hits{},recovery{};
        float peak{};
    };
    std::map<uintptr_t,SquadMember> squad_;
    bool squadSnapshot(bool bind,uintptr_t data=0,DWORD tid=0,const CONTEXT* ctx=nullptr){
        SelectionRoot root{};
        std::vector<SelectedObject> objects;
        if(!readSelection(process_,base_,root,objects))return false;
        const SelectedObject* team=nullptr;
        for(const auto& o:objects)if(o.typeName=="STORMTROOPER_TEAM"&&o.owner==root.player){
            if(team)return false;
            team=&o;
        }
        if(!team)return false;
        if(bind){pair_.team=*team;pair_.manager=root.manager;}
        if(team->address!=pair_.team.address||team->id!=pair_.team.id||
           root.manager!=pair_.manager||team->owner!=pair_.team.owner)return false;
        for(const auto& o:objects){
            if(o.typeName!="SQUAD_STORMTROOPER"||o.owner!=root.player)continue;
            if(!bind&&o.address!=squad_.at(data).object.address)continue;
            uintptr_t p{},manager{},loc{},vt{};
            if(!selectionRead(process_,o.address,0x2b0,p)||p!=team->address||
               !selectionRead(process_,o.address,0x2b8,manager)||manager!=root.manager||
               !containsMember(process_,p,o.address)||!selectionRead(process_,o.address,0xa8,loc)||
               !selectionRead(process_,loc,0,vt)||vt!=base_+0x8998b0)return false;
            if(bind){
                if(!squad_.emplace(loc,SquadMember{o}).second)return false;
                continue;
            }
            auto& m=squad_.at(data);
            uintptr_t parent{};
            unsigned state{},teamState{};
            float speed{};
            if(loc!=data||o.id!=m.object.id||!selectionRead(process_,data,0x48,state)||
               !selectionRead(process_,data,0xec,speed)||!std::isfinite(speed)||
               !selectionRead(process_,p,0xa8,parent)||!selectionRead(process_,parent,0x48,teamState))return false;
            const bool compare=target_-base_==recoveryCompare;
            const unsigned next=compare?state:unsigned(ctx->Rdx);
            float distance{},threshold{};
            if(compare){
                Vec a{},b{};
                if(ctx->Rbp<ctx->Rsp+0x39||ctx->Rbp-ctx->Rsp>4096||
                   !selectionRead(process_,ctx->Rbp-0x39,0,a)||!selectionRead(process_,ctx->Rbp-0x29,0,b)||
                   !read(process_,base_+0xa4431c,threshold))return false;
                distance=std::hypot(a[0]-b[0],a[1]-b[1]);
                if(!std::isfinite(distance)||!std::isfinite(threshold))return false;
                if(distance>m.peak)m.peak=distance;
            }
            const bool recovering=state==41||state==42||next==41||next==42;
            if(recovering)++m.recovery;
            if(!m.hits++||state!=next||recovering||(compare&&distance>=threshold)){
                std::cout<<"tick="<<GetTickCount64()<<" thread="<<tid<<" id="<<o.id
                         <<" teamState="<<teamState<<" state="<<state<<" speed="<<speed;
                if(compare)std::cout<<" distance="<<distance<<" threshold="<<threshold;
                else std::cout<<" next="<<next;
                std::cout<<" teamXYZ=";print(team->position);std::cout<<" xyz=";print(o.position);std::cout<<"\n";
            }
            return true;
        }
        return bind&&squad_.size()>=2;
    }
    ULONGLONG nextPosition_=0;
    bool refreshPair(Pair& fresh){
        auto same=[](const SelectedObject& a,const SelectedObject& b){
            return a.address==b.address&&a.id==b.id&&a.owner==b.owner;
        };
        return selectedPair(fresh)&&fresh.manager==pair_.manager&&same(fresh.team,pair_.team)&&
            same(fresh.member[0],pair_.member[0])&&same(fresh.member[1],pair_.member[1])&&
            fresh.data[0]==pair_.data[0]&&fresh.data[1]==pair_.data[1];
    }
    bool cycleMember(){
        const auto old=pair_.member[0].address;
        size_t i=0;
        while(i<memberOrder_.size()&&memberOrder_[i]!=old)++i;
        if(i==memberOrder_.size()||memberOrder_.size()<2)return false;
        const auto next=memberOrder_[(i+1)%memberOrder_.size()];
        Pair candidate{};
        if(!selectedPair(candidate,nullptr,next)||pulse_.stopped||
           candidate.manager!=pair_.manager||candidate.team.address!=pair_.team.address||
           candidate.team.id!=pair_.team.id||candidate.team.owner!=pair_.team.owner||
           candidate.member[1].address!=old||candidate.member[1].id!=pair_.member[0].id||
           candidate.data[1]!=pair_.data[0]||candidate.member[0].address!=next)return false;
        // The outgoing member becomes a stationary control at its settled position.
        controls_.at(old).position=candidate.member[1].position;
        pair_=candidate;
        releaseSoldierInput(pulse_,pad_,hold_);
        cycle_={};
        soldierStatus_.clear();
        std::cout<<"Soldier switched "<<pair_.member[0].id<<"\n"<<std::flush;
        return true;
    }
    void samplePositions(){
        const auto now=GetTickCount64();
        if(now<nextPosition_)return;
        nextPosition_=now+500;
        Pair fresh{};
        std::cout<<"positionTick="<<now;
        if(refreshPair(fresh)){
            std::cout<<" team="<<fresh.team.id;print(fresh.team.position);
            for(const auto& o:fresh.member){std::cout<<" member="<<o.id;print(o.position);}
        }else std::cout<<" unavailable";
        std::cout<<"\n";
    }
    std::map<std::pair<int,uintptr_t>,ULONGLONG> nextResult_;
    void pairHit(uintptr_t data,DWORD tid,uintptr_t site,const CONTEXT& c){
        const int i=data==pair_.data[0]?0:1;
        const auto now=GetTickCount64();
        if(data!=pair_.data[i]||now<nextSample_[i])return;
        uintptr_t caller{};
        Vec result{};
        if(site==desiredExit){
            // Before restoring RSI/RDI, R11 points to saved RDI followed by the return address.
            uintptr_t ret{};
            if(!selectionRead(process_,c.R11,8,ret)||ret<base_){++errors_;interrupted=1;return;}
            caller=ret-base_;
            uintptr_t expected{};
            switch(caller){
                case 0x62bcbe:case 0x62d211:expected=c.Rbp-0x29;break;
                case 0x62c535:expected=c.R11+0x30;break;
                case 0x62ce56:expected=c.Rbp-9;break;
                default:++errors_;interrupted=1;return;
            }
            if(!trial_&&now<nextResult_[{i,caller}])return;
            if(c.Rsi!=expected||c.Rsi<c.R11+16||c.Rsi-c.R11>4096||
               !selectionRead(process_,c.Rsi,0,result)||
               !std::isfinite(result[0])||!std::isfinite(result[1])||!std::isfinite(result[2])){
                std::cerr<<"Unexpected desired position buffer\n";++errors_;interrupted=1;return;
            }
            nextResult_[{i,caller}]=now+250;
        }
        Pair fresh{};
        if(!refreshPair(fresh)){
            std::cerr<<"Pair validation lost. Ending capture.\n";++errors_;interrupted=1;return;
        }
        if(trial_&&i==0){
            uintptr_t parent{};
            unsigned state{},teamState{};
            float speed{};
            Vec slot{};
            DWORD foreground{};
            GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
            if(!selectionRead(process_,fresh.team.address,0xa8,parent)||
               !selectionRead(process_,parent,0x48,teamState)||!selectionRead(process_,parent,0xec,speed)||
               !selectionRead(process_,data,0x48,state)||!selectionRead(process_,data,0x114,slot)){
                ++errors_;interrupted=1;return;
            }
            const bool cameraReady=!secondSite_||(lastFollowCopy_&&now-lastFollowCopy_<500&&
                !previewAbort_&&!previewRestored_&&!errors_&&!skipped_&&now<previewUntil_);
            if(panelSoldier_&&foreground!=pid_){
                releaseSoldierInput(pulse_,pad_,hold_);
                cycle_={};
            }
            const bool ready=cameraReady&&!interrupted&&!interactiveStopping_&&foreground==pid_&&speed==0&&teamState==22&&
                (state==0||(pulse_.start&&(state==41||state==42)));
            const auto& pos=fresh.member[0].position;
            float dx=pulse_.step(now,tid,ready,pos,result,fresh.team.position,fresh.member[1].position,slot,keypad_);
            float dy=0;
            if(keypad_){
                if(!pad_.until&&pulse_.start)pad_.until=panelSoldier_?UINT64_MAX:secondSite_?previewUntil_-(walkLimit_==72?9000:5000):now+9500;
                uintptr_t mode{},controller{};
                RenderMatrix camera{};
                const bool enabled=ready&&pulse_.start&&!pulse_.stopped&&now<pad_.until&&
                    (GetKeyState(VK_NUMLOCK)&1)&&selectionRead(process_,base_,0xb15418,mode)&&
                    selectionRead(process_,mode,0x330,controller)&&selectionRead(process_,controller,0xc8,camera);
                const int keys=padKeys();
                if(cycle_.requested){
                    if(now-cycle_.requested>10000||pulse_.stopped){
                        std::cerr<<"Soldier switch cancelled. Restoring camera.\n";
                        stopInteractive();return;
                    }
                    if(cycle_.ready(now,ready&&pulse_.start&&!keys&&state==0&&
                        std::hypot(pos[0]-result[0],pos[1]-result[1])<=3.9f)){
                        if(!cycleMember()){std::cerr<<"Switch validation lost.\n";stopInteractive();}
                        return;
                    }
                }
                const auto delta=pad_.offset(now,enabled&&!cycle_.requested,keys,secondSite_?previewMatrix_:camera);
                dx=delta[0]*(secondSite_?2.f:1.f);dy=delta[1]*(secondSite_?2.f:1.f);
                if(walking_){
                    auto offset=walkingOffset(pos,result,delta,walkLimit_);
                    if(holdMode_){
                        const bool recall=enabled&&(GetAsyncKeyState(VK_NUMPAD0)&0x8000);
                        if(recall)pad_.armed=false;
                        offset=hold_.update(enabled&&pad_.armed,recall,pos,result,delta,walkLimit_);
                        if(!panelSoldier_)std::cout<<"hold="<<hold_.holding<<" recall="<<recall<<" ";
                        else {
                            std::string status=pulse_.stopped?"Squad changed. Restoring camera":
                                cycle_.requested?"Returning before switch. Release movement keys":
                                foreground!=pid_?"Switch to FoC":!(GetKeyState(VK_NUMLOCK)&1)?"Enable Num Lock":
                                !ready||!pulse_.start?"Waiting for stationary squad":recall?"Returning to formation":
                                !pad_.armed?"Release movement keys":hold_.holding?"Holding position":
                                hold_.moving?"Walking":state==0?"Ready":"Returning to formation";
                            if(!sessionStart_)sessionStart_=now;
                            if(now>=nextTrace_||status!=soldierStatus_||keys!=lastKeys_||recall!=lastRecall_){
                                nextTrace_=now+500;
                                lastKeys_=keys;lastRecall_=recall;
                                std::cout<<"Sample ms="<<now-sessionStart_<<" id="<<fresh.member[0].id
                                    <<" keys="<<keys<<" recall="<<recall<<" armed="<<pad_.armed
                                    <<" focus="<<(foreground==pid_)<<" hold="<<hold_.holding
                                    <<" state="<<state<<" xy="<<pos[0]<<","<<pos[1]
                                    <<" error="<<std::hypot(pos[0]-result[0],pos[1]-result[1])
                                    <<" bearing="<<interactivePose_[3]<<" pitch="<<interactivePose_[4]
                                    <<" peakDrift="<<controlPeak_<<"\n"<<std::flush;
                            }
                            if(status!=soldierStatus_){
                                soldierStatus_=status;
                                std::cout<<"Soldier status "<<status<<"\n"<<std::flush;
                            }
                            if(pulse_.stopped)stopInteractive();
                        }
                    }
                    dx=offset[0];dy=offset[1];
                }
                if(!panelSoldier_)std::cout<<"keys="<<keys<<" armed="<<pad_.armed<<" dy="<<dy<<" ";
                if(dx||dy)pulse_.released=0;
                else if(pulse_.writes)++pulse_.released;
            }
            if(dx||dy){
                MEMORY_BASIC_INFORMATION region{};
                auto ptr=reinterpret_cast<void*>(c.Rsi);
                std::array<float,2> xy{result[0]+dx,result[1]+dy},check{};
                const SIZE_T bytes=keypad_?sizeof(xy):sizeof(float);
                SIZE_T n{};
                if(c.R11!=c.Rsp+0xb0||c.Rsi%4||!VirtualQueryEx(process_,ptr,&region,sizeof(region))||
                   region.State!=MEM_COMMIT||region.Protect!=PAGE_READWRITE||
                   !WriteProcessMemory(process_,ptr,xy.data(),bytes,&n)||n!=bytes||
                   !read(process_,c.Rsi,check)||check!=xy){
                    std::cerr<<"Trial output verification failed\n";++errors_;interrupted=1;return;
                }
                ++pulse_.writes;
            }
            if(!panelSoldier_)std::cout<<"state="<<state<<" shift="<<dx<<" stopped="<<pulse_.stopped<<" ";
        }
        if(panelSoldier_)return;
        if(site==recoveryCompare){
            // The caller holds current and desired XY in adjacent stack vectors.
            Vec current{},desired{};
            unsigned state{};
            float threshold{},yaw{};
            if(c.Rbp<c.Rsp+0x39||c.Rbp-c.Rsp>4096||
               !selectionRead(process_,c.Rbp-0x39,0,current)||
               !selectionRead(process_,c.Rbp-0x29,0,desired)||
               !selectionRead(process_,data,0x48,state)||
               !selectionRead(process_,fresh.member[i].address,0x8c,yaw)||
               !read(process_,base_+0xa4431c,threshold)){
                ++errors_;interrupted=1;return;
            }
            const float dx=desired[0]-current[0],dy=desired[1]-current[1];
            const float distance=std::sqrt(dx*dx+dy*dy);
            if(!std::isfinite(distance)||!std::isfinite(threshold)||!std::isfinite(yaw)){
                ++errors_;interrupted=1;return;
            }
            std::cout<<"state="<<state<<" distance="<<distance<<" threshold="<<threshold
                     <<" yaw="<<yaw<<" delta=["<<dx<<","<<dy<<"] ";
        }
        if(site==stateCall){
            uintptr_t parent{};
            unsigned state{},teamState{};
            float speed{},teamSpeed{},yaw{};
            Vec slot{},jiggle{};
            if(!selectionRead(process_,fresh.team.address,0xa8,parent)||
               !selectionRead(process_,parent,0x48,teamState)||!selectionRead(process_,parent,0xec,teamSpeed)||
               !selectionRead(process_,data,0x48,state)||!selectionRead(process_,data,0xec,speed)||
               !selectionRead(process_,data,0x114,slot)||!selectionRead(process_,data,0x12c,jiggle)||
               !selectionRead(process_,fresh.member[i].address,0x8c,yaw)){
                ++errors_;interrupted=1;return;
            }
            std::cout<<"teamState="<<teamState<<" state="<<state<<" next="<<unsigned(c.Rdx)
                     <<" speed="<<speed<<" teamSpeed="<<teamSpeed<<" yaw="<<yaw<<" base=";
            print(slot);std::cout<<" jiggle=";print(jiggle);std::cout<<" ";
        }
        nextSample_[i]=now+((site==0x62c268||site==inlineRead)?250:0);
        ++samples_[i];
        std::cout<<"tick="<<now<<" thread="<<tid<<" hit="<<fresh.member[i].id<<" team="<<fresh.team.id;
        print(fresh.team.position);
        for(const auto& o:fresh.member){std::cout<<" member="<<o.id;print(o.position);}
        if(site==desiredExit){
            std::cout<<" return=0x"<<std::hex<<caller<<std::dec<<" desired=";print(result);
        }
        std::cout<<"\n";
    }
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
        if(panelSoldier_&&!fixture_){
            DWORD focus{};
            GetWindowThreadProcessId(GetForegroundWindow(),&focus);
            const bool exit=exitKey_.press(focus==pid_,(GetAsyncKeyState(VK_F8)&0x8000)!=0);
            const bool next=nextKey_.press(focus==pid_,(GetAsyncKeyState(VK_F9)&0x8000)!=0);
            if(!mouse_.poll(focus==pid_,attached_)){
                std::cerr<<"Mouse input unavailable. Restoring camera.\n";
                stopInteractive();return;
            }
            if(focus!=pid_){
                cycle_={};
                if(hold_.holding||hold_.moving)
                    std::cout<<"Focus lost during input poll. Releasing movement.\n"<<std::flush;
                releaseSoldierInput(pulse_,pad_,hold_);
            }else if(exit){stopInteractive();return;}
            else if(next&&pulse_.start&&!pulse_.stopped&&!cycle_.requested)cycle_.requested=now;
        }
        if(following_){
            if(now-orbit_.tick>=16&&!followSample(now)){
                std::cout<<"Follow target lost. Restoring RTS camera.\n"<<std::flush;
                stopInteractive();return;
            }
        }else if(!panelSoldier_)moveInteractive(now);
        if(!available)return;
        char bytes[1024];DWORD got=0;
        if(!ReadFile(inputPipe_,bytes,available<sizeof(bytes)?available:sizeof(bytes),&got,nullptr)||!got){stopInteractive();return;}
        inputBuffer_.append(bytes,got);
        size_t end;
        while((end=inputBuffer_.find('\n'))!=std::string::npos){
            auto line=inputBuffer_.substr(0,end);inputBuffer_.erase(0,end+1);
            if(line=="STOP"){stopInteractive();return;}
            if(panelSoldier_)continue;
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
            if(secondSite_&&!fixture_){
                Pair current{};
                bool valid=refreshPair(current);
                if(valid&&panelSoldier_){
                    valid=attached_.sample(current.member[0].position,interactivePose_,previewMatrix_);
                }else if(valid){
                    valid=orbit_.sample(current.member[0].position,GetTickCount64(),interactivePose_,previewMatrix_);
                }
                if(!valid){
                    std::cerr<<"Follow validation lost. Releasing camera.\n";
                    previewAbort_=true;interrupted=1;
                }
            }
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
                if(secondSite_)lastFollowCopy_=GetTickCount64();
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
        Slot s{tid,h,c.Dr0,c.Dr7,c.Dr1};
        if(secondSite_){c.Dr1=secondSite_;c.Dr7=(c.Dr7&~0xF00000ull)|4;}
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
        if(ok){c.Dr0=s.dr0;c.Dr7=s.dr7;c.Dr6&=~1ull;
            if(secondSite_){c.Dr1=s.dr1;c.Dr6&=~2ull;}
            ok=SetThreadContext(s.thread,&c)!=FALSE;}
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
        if(!GetThreadContext(it->second.thread,&c))return DBG_EXCEPTION_NOT_HANDLED;
        const bool secondary=secondSite_&&c.Rip==secondSite_&&(c.Dr6&2);
        if(!secondary&&!(c.Dr6&1))return DBG_EXCEPTION_NOT_HANDLED;
        if(renderMode_&&finishRender(c,e.dwThreadId,it->second.thread))return DBG_CONTINUE;
        if(callPending_&&e.dwThreadId==callThread_&&c.Rip==zoomCall_+5){
            if(finishZoom(c,e.dwThreadId,it->second.thread))return DBG_CONTINUE;
            std::cerr<<"Call return context could not be restored.\n";++errors_;
            // Do not detach at the artificial return site.
            return DBG_EXCEPTION_NOT_HANDLED;
        }
        if(!secondary&&c.Rip!=target_)return DBG_EXCEPTION_NOT_HANDLED;
        if(secondary){++secondHits_;c.Dr6&=~2ull;}
        uintptr_t ret=0;
        if(secondary&&(fixture_||interrupted||previewAbort_||interactiveStopping_)){
            // The disposable child interleaves test updates with renderer calls.
        }else if(formationProbe_&&(!secondSite_||secondary)){
            const auto site=c.Rip-base_;
            uintptr_t data=(site==0x5ac7eb||site==0x5ace8c)?c.Rax:c.Rcx;
            if(site==inlineRead||site==recoveryCompare)data=c.Rsi;
            if(site==desiredExit){
                data=0;
                uintptr_t owner{};
                if((c.Rax&255)==1&&selectionRead(process_,c.Rdi,0x28,owner))
                    for(int i=0;i<2;++i)if(owner==pair_.member[i].address)data=pair_.data[i];
            }
            auto& count=counts_[{e.dwThreadId,site}];++count.total;
            uintptr_t vt{};
            if(data&&read(process_,data,vt)&&vt==base_+0x8998b0){
                ++count.active;
                if(paired_)pairHit(data,e.dwThreadId,site,c);
                if(squad_.count(data)&&!squadSnapshot(false,data,e.dwThreadId,&c)){
                    std::cerr<<"Squad validation lost\n";++errors_;interrupted=1;
                }
            }
        }else if(read(process_,c.Rsp,ret)){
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
    void configureFormationProbe(){formationProbe_=true;}
    bool startSoldierSession(){
        if(!fixture_&&!mouse_.open()){
            std::cerr<<"Cannot initialize mouse look.\n";return false;
        }
        panelSoldier_=true;
        float pose[6]{};
        return configureInteractive(previewMatrix_,pose);
    }
    void configureTrial(bool keypad,bool walking,bool extended,bool hold){
        holdMode_=hold;
        trial_=true;keypad_=keypad;walking_=walking;
        if(extended)walkLimit_=72;
    }
    void dualSites(uintptr_t secondary){
        secondSite_=secondary;
        if(!fixture_){
            orbit_.distance=36;orbit_.height=15;orbit_.bearing=90;orbit_.smoothing=60;
            configurePreview({},walkLimit_==72?40000:36000);
        }
    }
    bool bindSquad(){
        if(!squadSnapshot(true)){std::cerr<<"Select one friendly Stormtrooper squad.\n";return false;}
        std::cout<<"team="<<pair_.team.id<<" members="<<squad_.size()<<"\n";
        return true;
    }
    bool bindPair(const wchar_t* expected=nullptr){
        const bool explicitChoice=expected&&std::wcsncmp(expected,L"pick=",5)==0;
        if(explicitChoice)expected+=5;
        if(!selectedPair(pair_,explicitChoice?expected:nullptr)){std::cerr<<"Select one friendly squad with two valid members.\n";return false;}
        if(expected&&std::to_wstring(pair_.member[0].id)!=expected){
            std::cerr<<"Selected soldier changed before entry.\n";return false;
        }
        paired_=true;
        std::cout<<"team="<<pair_.team.id<<" target="<<pair_.member[0].id<<" sibling="<<pair_.member[1].id<<"\n";
        return true;
    }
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
        if(trial_)std::cout<<(holdMode_?"Numpad 8456 moves. Release to hold. Numpad 0 recalls. Ctrl+C stops.\n":keypad_?"Numpad 8456 trial. Release to return. Ctrl+C stops.\n":"Six-unit temporary destination trial. Ctrl+C stops.\n")<<std::flush;
        auto start=GetTickCount64();bool ended=false,clean=true,restored=false,pendingWarning=false;unsigned events=0;
        std::vector<DWORD> disarmed;
        ULONGLONG releaseDeadline=0;
        auto stopRequested=[&](){
            if(!secondSite_||fixture_||!previewWrites_)return interrupted!=0;
            if(!interrupted&&!previewAbort_)return false;
            if(!releaseDeadline)releaseDeadline=GetTickCount64()+2000;
            return previewRestored_||GetTickCount64()>=releaseDeadline;
        };
        while(!ended){
            pollInteractive();
            if(paired_&&(target_-base_==inlineRead||target_-base_==desiredExit))samplePositions();
            DEBUG_EVENT e{};
            if(!WaitForDebugEvent(&e,100)){
                if(GetLastError()!=ERROR_SEM_TIMEOUT){++errors_;break;}
                if(callPending_&&!pendingWarning&&GetTickCount64()-start>=milliseconds+2000){
                    std::cerr<<"Still waiting for native call return; do not close this console.\n"<<std::flush;
                    pendingWarning=true;
                }
                bool pendingOverride=false;for(const auto& item:renderPending_)pendingOverride|=item.second.overridden;
                const bool previewExpired=renderPreview_&&!interactive_&&previewUntil_&&GetTickCount64()>=previewUntil_+2000;
                if(!callPending_&&!pendingOverride&&(interactive_?interactiveDeadline(start):(stopRequested()||previewExpired||GetTickCount64()-start>=milliseconds||(!secondSite_&&events>=50000)||callComplete_)))break;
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
            const bool stop=ended||(!callPending_&&(interactive_?interactiveDeadline(start):(stopRequested()||GetTickCount64()-start>=milliseconds||(!secondSite_&&events>=50000)||callComplete_||(renderMode_&&!renderPreview_&&renderMatches_>=30)||previewRestored_||previewExpired)));
            bool pendingOverride=false;
            for(const auto& item:renderPending_)pendingOverride|=item.second.overridden;
            if(stop&&!ended&&!pendingOverride){
                // All threads are stopped by the debugger while this event is pending.
                std::vector<DWORD> ids;for(auto& kv:slots_)ids.push_back(kv.first);
                disarmed=ids;
                for(auto tid:ids)if(!restore(tid,true)){clean=false;std::cerr<<"Slot restore failed for "<<tid<<"\n";}
                restored=slots_.empty();
            }
            if(!ContinueDebugEvent(e.dwProcessId,e.dwThreadId,disposition)){++errors_;break;}
            if(stop&&!pendingOverride)break;
        }
        if(!ended){
            // Suspend each observed thread only while restoring its debug slot.
            // Keep the debugger attached until all slots have been restored.
            if(!restored){
                std::vector<DWORD> ids;for(auto& kv:slots_)ids.push_back(kv.first);
                disarmed=ids;
                for(DWORD tid:ids)if(!restore(tid,false)){clean=false;std::cerr<<"Slot restore failed for "<<tid<<"\n";}
            }
            // Another thread may already have queued a hit when we cleared DR0.
            // Drain only our exact execution site on previously armed threads.
            if(clean&&!renderMode_&&!zoomCall_){
                const auto until=GetTickCount64()+250;
                DEBUG_EVENT pending{};
                while(GetTickCount64()<until&&WaitForDebugEvent(&pending,25)){
                    DWORD status=DBG_CONTINUE;
                    if(pending.dwDebugEventCode==EXCEPTION_DEBUG_EVENT){
                        status=DBG_EXCEPTION_NOT_HANDLED;
                        const auto& ex=pending.u.Exception;
                        if(ex.dwFirstChance&&ex.ExceptionRecord.ExceptionCode==EXCEPTION_SINGLE_STEP&&
                           reinterpret_cast<uintptr_t>(ex.ExceptionRecord.ExceptionAddress)==target_){
                            for(auto& tid:disarmed)if(tid==pending.dwThreadId){tid=0;status=DBG_CONTINUE;break;}
                        }
                    }else if(pending.dwDebugEventCode==LOAD_DLL_DEBUG_EVENT&&pending.u.LoadDll.hFile)
                        CloseHandle(pending.u.LoadDll.hFile);
                    else if(pending.dwDebugEventCode==EXIT_PROCESS_DEBUG_EVENT)ended=true;
                    if(!ContinueDebugEvent(pending.dwProcessId,pending.dwThreadId,status)){++errors_;break;}
                    if(ended)break;
                }
            }
            if(clean&&!ended&&!DebugActiveProcessStop(pid_)){clean=false;std::cerr<<"Detach failed: "<<GetLastError()<<"\n";}
        }else{
            for(auto& kv:slots_)CloseHandle(kv.second.thread);slots_.clear();
        }

        unsigned total=0,active=0;
        for(auto& kv:counts_){
            auto [tid,caller]=kv.first;auto n=kv.second;
            total+=n.total;active+=n.active;
            std::cout<<"thread="<<tid<<(formationProbe_?" siteRva=0x":" returnRva=0x")<<std::hex<<caller<<std::dec<<" calls="<<n.total<<(formationProbe_?" locomotorMatches=":" activeController=")<<n.active<<"\n";
        }
        std::cout<<"calls="<<total<<(formationProbe_?" locomotorMatches=":" activeController=")<<active<<" skippedThreads="<<skipped_<<" errors="<<errors_<<" cleanup="<<(clean?"ok":"FAILED")<<"\n";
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
        if(secondSite_){
            if(walking_)std::cout<<"Other members="<<controls_.size()-1<<" peakXYDrift="<<controlPeak_<<" stopped="<<pulse_.stopped<<"\n";
            std::cout<<"Secondary hits="<<secondHits_<<" trialWrites="<<pulse_.writes<<" neutralAfter="<<pulse_.released<<"\n";
            if((!panelSoldier_&&!secondHits_)||skipped_||(!panelSoldier_&&!fixture_&&(!pulse_.writes||!pulse_.released)))++errors_;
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
        if(trial_){
            std::cout<<"trialWrites="<<pulse_.writes<<" neutralAfter="<<pulse_.released<<" stopped="<<pulse_.stopped<<"\n";
            if(!pulse_.writes||!pulse_.released)return 3;
        }
        if(paired_){
            std::cout<<"targetSamples="<<samples_[0]<<" siblingSamples="<<samples_[1]<<"\n";
            if(!samples_[0]||!samples_[1])return 3;
        }
        bool complete=true;
        for(const auto& item:squad_){
            const auto& m=item.second;
            std::cout<<"member="<<m.object.id<<" samples="<<m.hits<<" recoverySamples="<<m.recovery;
            if(target_-base_==recoveryCompare)std::cout<<" peak="<<m.peak;
            std::cout<<"\n";
            if(!m.hits)complete=false;
        }
        if(formationProbe_)return clean&&active&&complete&&!errors_&&!skipped_?0:3;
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
    if(argc==2&&std::wstring(argv[1])==L"--trial-self-test")return trialTest()?0:1;
    SetConsoleCtrlHandler(cancel,TRUE);
    if(argc==2&&(std::wstring(argv[1])==L"--render-fixture-child"||std::wstring(argv[1])==L"--preview-fixture-child")){
        const bool previewFixture=std::wstring(argv[1])==L"--preview-fixture-child";
        unsigned custom=0;
        RenderMatrix source{1,0,0,10,0,1,0,20,0,0,1,30},inner{};
        FixtureRender c{};c.inner=&inner;
        auto start=GetTickCount64();
        while(GetTickCount64()-start<3500){source[3]+=1;fixtureUpdate(&c);fixtureSetTransform(&c,&source);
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
    const bool soldierFixture=argc==2&&std::wstring(argv[1])==L"--soldier-self-test";
    bool interactiveFixture=soldierFixture||followFixture||(argc==2&&std::wstring(argv[1])==L"--interactive-self-test");
    if(argc==2&&std::wstring(argv[1])==L"--follow-self-test"){
        if(!trialTest()||!formationTest()||!membershipTest()||!movementTest()||!followTest()||!selectionTest())return 1;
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
    const bool panelSoldier=argc==5&&std::wstring(argv[3])==L"--soldier-control";
    const bool hold=panelSoldier||(argc==4&&std::wstring(argv[3])==L"--trial-hold");
    const bool extended=hold||(argc==4&&std::wstring(argv[3])==L"--trial-walk72");
    const bool walking=extended||(argc==4&&std::wstring(argv[3])==L"--trial-walk");
    const bool followPad=walking||(argc==4&&std::wstring(argv[3])==L"--trial-follow-pad");
    bool renderProbe=followPad||preview||renderFixture||(argc==4&&std::wstring(argv[3])==L"--render-probe");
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
    struct FormationSite { const wchar_t* option; uintptr_t rva; std::array<unsigned char,14> bytes; };
    const FormationSite sites[]={
        {L"--formation-recovery",0x62bd41,{0x41,0x0f,0x2f,0xc8,0x0f,0x86,0xfc,0,0,0,0x83,0x7e,0x48,0x2a}},
        {L"--formation-state",0x62cb09,{0xe8,0x42,0xc7,0xf2,0xff,0x48,0x63,0x43,0x48,0x83,0xf8,0x2a,0x0f,0x87}},
        {L"--formation-inline",0x62d931,{0xf3,0x0f,0x10,0xbe,0x14,1,0,0,0x45,0x0f,0x57,0xe6,0xf3,0x44}},
        {L"--formation-result",0x62c3a7,{0x49,0x8b,0x5b,0x18,0x49,0x8b,0x73,0x20,0x45,0x0f,0x28,0x5b,0xa0,0x45}},
        {L"--formation-layout1",0x5ac7eb,{0xf3,0x0f,0x11,0xa8,0x14,1,0,0,0xf3,0x0f,0x11,0x80,0x18,1}},
        {L"--formation-layout0",0x5ace8c,{0xf3,0x44,0x0f,0x11,0xa8,0x14,1,0,0,0x44,0x89,0xa0,0x1c,1}},
        {L"--formation-adjust",0x5acfaf,{0xf3,0x0f,0x11,0xa9,0x14,1,0,0,0x45,0x84,0xff,0x0f,0x84,0x87}},
        {L"--formation-read",0x62c268,{0xf3,0x44,0x0f,0x10,0x91,0x14,1,0,0,0xf3,0x44,0x0f,0x58,0x91}}
    };
    const FormationSite* site=nullptr;
    bool paired=false,squad=false;
    const bool keypad=followPad||(argc==4&&std::wstring(argv[3])==L"--trial-numpad");
    const bool trial=keypad||(argc==4&&std::wstring(argv[3])==L"--trial-six");
    if(argc==4||panelSoldier)for(const auto& s:sites){
        if(trial&&s.rva==0x62c3a7){site=&s;paired=true;}
        if(s.rva!=0x62bd41&&s.rva!=0x62cb09&&s.rva!=0x62c3a7&&s.rva!=0x62d931&&std::wstring(argv[3])==s.option)site=&s;
        if(std::wstring(argv[3])==std::wstring(s.option)+L"-pair"){site=&s;paired=true;}
        if((s.rva==0x62bd41||s.rva==0x62cb09)&&std::wstring(argv[3])==std::wstring(s.option)+L"-squad"){
            site=&s;squad=true;
        }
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
        if(!site&&!follow&&argc!=3&&!(argc==4&&(probe||renderProbe))&&!(argc==5&&editZoom)&&!(argc==11&&preview)&&!(argc==10&&interactive)){std::cerr<<"Usage: camera_observe PID MODULE_BASE_DECIMAL\n";return 2;}
        wchar_t* end=nullptr;auto raw=wcstoul(argv[1],&end,10);if(!raw||*end)return 2;pid=raw;
        base=wcstoull(argv[2],&end,10);if(!base||*end||base>UINTPTR_MAX-0xb15418)return 2;
        target=base+(site?site->rva:renderProbe?0x261bd0:0x2d0df0);
    }
    Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_VM_READ|((preview||trial)?PROCESS_VM_WRITE|PROCESS_VM_OPERATION|PROCESS_QUERY_INFORMATION:0),FALSE,pid));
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
        if(!read(process.h,target,actual)||actual!=(site?site->bytes:renderProbe?renderEntry:expected)){std::cerr<<"Probe instruction identity mismatch.\n";return 2;}
        if(renderProbe){
            if(followPad){
                target=base+0x261bd0;
                if(!read(process.h,target,actual)||actual!=renderEntry)return 2;
            }
            const std::array<unsigned char,5> renderCall{0xe8,0x62,0x17,0xf9,0xff};
            std::array<unsigned char,5> actualCall{};
            if(!read(process.h,base+0x2d0469,actualCall)||actualCall!=renderCall){std::cerr<<"Render call identity mismatch.\n";return 2;}
        }
    }
    if(keypad&&!panelSoldier){
        std::cout<<"Focus FoC and tap numpad 8 to start within 60 seconds. No debugger attached yet.\n"<<std::flush;
        bool neutral=false,pressed=false,triggered=false;
        const auto deadline=GetTickCount64()+60000;
        while(!interrupted&&GetTickCount64()<deadline){
            DWORD focus{};
            GetWindowThreadProcessId(GetForegroundWindow(),&focus);
            int keys=padKeys();
            if(focus!=pid){neutral=false;pressed=false;}
            else if(!keys){
                if(pressed){triggered=true;break;}
                neutral=true;
            }else if(neutral&&keys==1)pressed=true;
            Sleep(15);
        }
        if(!triggered){std::cerr<<"No start tap detected.\n";return 3;}
    }
    Observer observer(pid,process.h,base,target,fixture);
    if(site)observer.configureFormationProbe();
    if(trial)observer.configureTrial(keypad,walking,extended,hold);
    if(paired&&!observer.bindPair(panelSoldier?argv[4]:nullptr))return 2;
    if(squad&&!observer.bindSquad())return 2;
    if(site&&site->rva==0x62cb09){
        std::array<float,5> tuning{};
        if(!read(process.h,base+0xa4430c,tuning))return 2;
        std::cout<<"Tuning 0xA4430C";
        for(float value:tuning)std::cout<<" "<<value;
        std::cout<<"\n";
    }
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
    if(followPad)observer.dualSites(base+site->rva);
    if(previewFixture&&(!interactiveFixture||soldierFixture))observer.dualSites(base+reinterpret_cast<uintptr_t>(&fixtureUpdate)-reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)));
    if(panelSoldier||soldierFixture){
        if(!observer.startSoldierSession())return 2;
    }
    int result=observer.run(extended?45000:followPad?41000:fixture?1500:preview?20000+static_cast<unsigned>(params[6]*1000):entryZoom?20000:squad||(paired&&site->rva!=0x62c268)?15000:5000);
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
