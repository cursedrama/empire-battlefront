// FoC x64, build pinned by watch-foc-camera.ps1. No calls into the game.
#include "soldier_keys.hpp"
#include "movement.hpp"
#pragma comment(lib,"user32.lib")
// Only one controller stream per FoC process can offer F8 entry.
// A named event lives only while its owner holds the handle.
bool claimSoldierKey(Handle& owner,DWORD pid){
    if(owner.h)return true;
    const auto name=std::wstring(L"Local\\EmpireBattlefront.F8.")+std::to_wstring(pid);
    HANDLE event=CreateEventW(nullptr,TRUE,FALSE,name.c_str());
    if(!event)return false;
    if(GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(event);return false;}
    owner.h=event;
    return true;
}
bool keyOwnerTest(){
    Handle second{};
    {
        Handle first{};
        if(!claimSoldierKey(first,GetCurrentProcessId())||claimSoldierKey(second,GetCurrentProcessId()))return false;
    }
    return claimSoldierKey(second,GetCurrentProcessId());
}
struct TacticalPose {
    Vec focus{},eye{};
    float rotation{},zoom{},target{},pitchRaw{},distanceRaw{},fovRaw{};
};
bool decodePose(const std::array<float,64>& f,TacticalPose& out){
    auto row=[&](int i){return Vec{f[i],f[i+1],f[i+2]};};
    auto x=row(50),y=row(54),z=row(58);
    if(!approximately(dot(x,x),1)||!approximately(dot(y,y),1)||!approximately(dot(z,z),1)||
       !approximately(dot(x,y),0)||!approximately(dot(y,z),0)||!approximately(dot(x,z),0))return false;
    out={row(6),{f[53],f[57],f[61]},f[5],f[62],f[63],f[4],f[12],f[17]};
    for(auto p:{out.eye,out.focus})for(float v:p)if(!std::isfinite(v)||std::abs(v)>100000)return false;
    return std::isfinite(out.rotation)&&std::isfinite(out.zoom)&&out.target>=0&&out.target<=1&&
        std::isfinite(out.pitchRaw)&&std::isfinite(out.distanceRaw)&&std::isfinite(out.fovRaw);
}
void emitPose(unsigned i,ULONGLONG elapsed,const TacticalPose* p){
    std::cout<<"@pose "<<i<<" "<<elapsed;
    if(!p)std::cout<<" invalid";
    else{
        std::cout<<std::setprecision(9);
        for(float v:p->eye)std::cout<<" "<<v;
        for(float v:p->focus)std::cout<<" "<<v;
        std::cout<<" "<<p->rotation<<" "<<p->zoom<<" "<<p->target<<" "<<p->pitchRaw<<" "<<p->distanceRaw<<" "<<p->fovRaw;
    }
    std::cout<<std::endl;
}
std::string selectionPreview(HANDLE h,uintptr_t base){
    SelectionRoot root{};
    std::vector<SelectedObject> objects;
    if(!readSelection(h,base,root,objects))return "unavailable";
    if(objects.empty())return "empty";
    std::string ids;
    for(const auto& o:objects)if(eligibleSoldier(root,o)){
        if(!ids.empty())ids+=',';
        ids+=std::to_string(o.id);
    }
    return ids.empty()?"unsupported":ids;
}
int controllerWatch(HANDLE h,uintptr_t base,bool stream=false){
    uintptr_t mode=0,vt=0,getter=0,cam=0;
    if(!read(h,base+0xb15418,mode)||!mode||!read(h,mode,vt)||vt!=base+0x8673a0||
       !read(h,vt+0x1e8,getter)||getter!=base+0x3b8190){
        std::cerr<<"Land mode identity check failed. Expected an active offline land battle.\n";return 2;
    }
    if(!read(h,mode+0x330,cam)||!cam){std::cerr<<"Controller unavailable.\n";return 2;}
    const bool continuous=stream&&option(L"EB_CONTINUOUS",0,0,1)==1;
    const bool fusion=stream&&option(L"EB_FUSION",0,0,1)==1;
    SoldierTrack tracked{};
    const unsigned count=stream?static_cast<unsigned>(option(L"EB_FRAMES",600,20,12000)):400;
    const unsigned interval=stream?static_cast<unsigned>(option(L"EB_INTERVAL",50,20,250)):50;
    const auto start=GetTickCount64();
    std::cout<<"Land controller found. No calibration.\n"<<std::flush;
    std::string lastSelection;
    ULONGLONG nextSelection=0;
    const bool reportSelection=stream&&option(L"EB_SELECTION",0,0,1)==1;
    const bool hotkeys=reportSelection&&option(L"EB_SOLDIER_KEYS",0,0,1)==1;
    const DWORD pid=GetProcessId(h);
    SoldierKey toggle;
    Handle keyOwner{};
    ULONGLONG nextClaim=0;
    unsigned accepted=0;
    for(unsigned i=0;continuous||i<count;++i){
        std::array<float,64> data{};
        uintptr_t current=0,controller=0;
        TacticalPose p{};
        if(!read(h,base+0xb15418,current)||current!=mode||!read(h,mode,vt)||vt!=base+0x8673a0||
           !read(h,mode+0x330,controller)||controller!=cam){
            std::cerr<<"Mode or controller changed. Stopping.\n";return 3;
        }
        if(fusion){
            SelectionRoot root{};
            std::vector<SelectedObject> objects;
            std::cout<<"@member "<<i<<" ";
            if(!readSelection(h,base,root,objects))std::cout<<"unavailable";
            else if(auto target=tracked.update(root,objects)){
                std::cout<<target->id<<std::setprecision(9);
                for(float v:target->position)std::cout<<" "<<v;
                for(const auto& team:objects){
                    if(team.owner!=root.player || team.typeName!="STORMTROOPER_TEAM" ||
                       !containsMember(h,team.address,target->address))continue;
                    FormationSample sample{};
                    if(sampleFormation(h,base,*target,team,sample))continue;
                    const auto slot=FormationFrame(sample.yaw).world(sample.offset,team.position);
                    std::cout<<" "<<team.id<<" "<<slot[0]<<" "<<slot[1];
                    break;
                }
            }else std::cout<<(objects.empty()?"empty":"no-match");
            std::cout<<"\n";
        }
        if(read(h,cam,data)&&decodePose(data,p)){
            ++accepted;
            if(stream)emitPose(i,GetTickCount64()-start,&p);
            else if(accepted==1||i%10==0){
                std::cout<<"sample="<<i<<" eyeCandidate=";print(p.eye);
                std::cout<<" focus=";print(p.focus);
                std::cout<<" rotationRaw="<<p.rotation<<" zoomRaw="<<p.zoom<<" zoomTarget="<<p.target<<" pitchRaw="<<p.pitchRaw<<" distanceRaw="<<p.distanceRaw<<" fovRaw="<<p.fovRaw<<std::endl;
            }
        }else if(stream)emitPose(i,GetTickCount64()-start,nullptr);
        else if(i%20==0)std::cerr<<"Controller sample rejected at "<<i<<"\n";
        bool enter=false;
        if(hotkeys&&!keyOwner.h&&GetTickCount64()>=nextClaim){
            nextClaim=GetTickCount64()+1000;
            if(claimSoldierKey(keyOwner,pid))std::cout<<"F8 entry active"<<std::endl;
            else if(!i)std::cout<<"F8 entry unavailable. Check other open panels."<<std::endl;
        }
        if(keyOwner.h){
            DWORD foreground{};
            GetWindowThreadProcessId(GetForegroundWindow(),&foreground);
            enter=toggle.press(pid&&foreground==pid,(GetAsyncKeyState(VK_F8)&0x8000)!=0);
        }
        if(reportSelection&&(enter||GetTickCount64()>=nextSelection)){
            auto state=selectionPreview(h,base);
            if(state!=lastSelection)std::cout<<"@selection "<<state<<std::endl;
            lastSelection=state;
            if(enter)std::cout<<"@soldier-toggle"<<std::endl;
            nextSelection=GetTickCount64()+150;
        }
        if(!std::cout)return 4;
        Sleep(interval);
    }
    std::cout<<"Controller valid="<<accepted<<"/"<<count<<"\n";
    return accepted?0:3;
}
bool poseTest(){
    if(!soldierKeyTest()||!keyOwnerTest())return false;
    std::array<float,64> f{};
    TacticalPose p{};
    if(decodePose(f,p))return false;
    f[50]=f[55]=f[60]=1;f[53]=1914;f[57]=2405;f[61]=384;f[5]=58.75f;f[63]=0.5f;f[4]=55;f[12]=460;f[17]=35;
    if(!decodePose(f,p)||p.eye!=Vec{1914,2405,384}||p.rotation!=58.75f||p.pitchRaw!=55||p.distanceRaw!=460||p.fovRaw!=35)return false;
    f[63]=2;return !decodePose(f,p);
}
