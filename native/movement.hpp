#pragma once
// Horizontal, camera-relative proposal. FoC still owns pathfinding and orders.
struct MovementIntent {
    int forward{},right{};
    Vec destination{};
};
inline MovementIntent proposeMove(Vec position,float bearing,int forward,int right){
    MovementIntent m{forward,right,position};
    const float magnitude=std::hypot(float(forward),float(right));
    if(magnitude==0)return m;
    const float radians=bearing*0.01745329252f;
    const float c=std::cos(radians),s=std::sin(radians);
    m.destination[0]+=12.f*(forward*c+right*s)/magnitude;
    m.destination[1]+=12.f*(forward*s-right*c)/magnitude;
    return m;
}
inline bool movementTest(){
    Vec p{100,200,17};
    auto w=proposeMove(p,90,1,0),d=proposeMove(p,90,0,1);
    auto diagonal=proposeMove(p,0,-1,-1);
    return w.destination==Vec{100,212,17}&&d.destination==Vec{112,200,17}&&
        proposeMove(p,170,0,0).destination==p&&diagonal.destination[0]<100&&
        diagonal.destination[1]>200&&diagonal.destination[2]==17&&
        std::abs(std::hypot(diagonal.destination[0]-100,diagonal.destination[1]-200)-12)<.001f;
}

// Retail team accessors 0x4052d0 and 0x405300 use TeamData +0x10/+0x18.
inline bool containsMember(HANDLE process,uintptr_t team,uintptr_t member){
    uintptr_t data{},array{},check{};
    int count{},endCount{};
    if(!selectionRead(process,team,0x110,data)||!selectionRead(process,data,0x10,array)||
       !selectionRead(process,data,0x18,count)||count<1||count>256)return false;
    for(int i=0;i<count;++i){
        const auto offset=sizeof(uintptr_t)*static_cast<uintptr_t>(i);
        uintptr_t item{};
        if(!selectionRead(process,array,offset,item))return false;
        if(item==member)return selectionRead(process,team,0x110,check)&&check==data&&
            selectionRead(process,data,0x10,check)&&check==array&&
            selectionRead(process,data,0x18,endCount)&&endCount==count&&
            selectionRead(process,array,offset,check)&&check==member;
    }
    return false;
}
inline bool membershipTest(){
    uintptr_t entries[]={0x20000,0x30000};
    uintptr_t data[]={0,0,reinterpret_cast<uintptr_t>(entries),2};
    uintptr_t object[35]{};object[34]=reinterpret_cast<uintptr_t>(data);
    const auto team=reinterpret_cast<uintptr_t>(object);
    auto h=GetCurrentProcess();
    if(!containsMember(h,team,entries[1])||containsMember(h,team,0x40000))return false;
    data[3]=257;
    return !containsMember(h,team,entries[0]);
}

// Local +X runs along team yaw and local +Y points to the team's left.
// Retail 0x62c080 projects world displacement onto those two axes.
struct FormationFrame {
    float c,s;
    explicit FormationFrame(float yaw):c(std::cos(yaw*0.01745329252f)),s(std::sin(yaw*0.01745329252f)){}
    Vec local(Vec p,Vec origin)const{
        float x=p[0]-origin[0],y=p[1]-origin[1];
        return {x*c+y*s,y*c-x*s,0};
    }
    Vec world(Vec p,Vec origin)const{
        return {origin[0]+c*p[0]-s*p[1],origin[1]+s*p[0]+c*p[1],origin[2]};
    }
};
inline bool formationTest(){
    Vec origin{100,200,10},point{112,195,10};
    for(float yaw:{0.f,90.f,-90.f,179.f,-35.f}){
        FormationFrame frame(yaw);
        auto slot=frame.local(point,origin);
        auto result=frame.world(slot,origin);
        if(std::hypot(result[0]-point[0],result[1]-point[1])>.001f)return false;
        if(yaw==90&&(std::abs(slot[0]+5)>.001f||std::abs(slot[1]+12)>.001f))return false;
    }
    return true;
}
inline const char* formationReading(HANDLE h,uintptr_t base,const SelectedObject& member,
                                   const SelectedObject& team,const Vec& destination){
    uintptr_t data{},vt{},check{};uint32_t id{};
    Vec offset{},jiggle{};float yaw{},memberYaw{};
    if(!selectionRead(h,member.address,0xa8,data)||!selectionRead(h,data,0,vt)||
       vt!=base+0x8998b0)return "locomotor";
    if(!selectionRead(h,data,0x114,offset)||!selectionRead(h,data,0x12c,jiggle)||
       !selectionRead(h,team.address,0x8c,yaw)||!selectionRead(h,member.address,0x8c,memberYaw)||
       !selectionRead(h,member.address,0xa8,check)||check!=data||
       !selectionRead(h,member.address,0x2b0,check)||check!=team.address||
       !selectionRead(h,member.address,0x50,id)||id!=member.id||
       !selectionRead(h,team.address,0x50,id)||id!=team.id)return "changed";
    for(float x:{yaw,memberYaw,offset[0],offset[1],jiggle[0],jiggle[1]})
        if(!std::isfinite(x)||std::abs(x)>10000)return "range";
    FormationFrame frame(yaw);
    auto slot=frame.local(member.position,team.position);
    auto proposed=frame.local(destination,team.position);
    std::cout<<"Formation "<<member.id<<" "<<team.id<<" "<<yaw<<" "<<memberYaw
             <<" "<<slot[0]<<" "<<slot[1]<<" "<<offset[0]<<" "<<offset[1]
             <<" "<<jiggle[0]<<" "<<jiggle[1]<<" "<<proposed[0]<<" "<<proposed[1]<<"\n";
    return nullptr;
}
