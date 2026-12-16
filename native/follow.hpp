#pragma once
inline bool facingAngle(const Vec& v,float& angle){
    for(float n:v)if(!std::isfinite(n))return false;
    const float planar=v[0]*v[0]+v[1]*v[1];
    if(planar<0.04f||std::abs(planar+v[2]*v[2]-1.f)>0.05f)return false;
    angle=std::atan2(v[1],v[0])*57.29577951f;
    return true;
}
inline float turnToward(float current,float desired,float alpha){
    return std::remainder(current+alpha*std::remainder(desired-current,360.f),360.f);
}
struct FollowCamera {
    float automatic=0,heading=0,topDown=0;
    bool hasHeading=false,hasAnchor=false,hasTravel=false;
    Vec anchor{};
    float travel=0;
    ULONGLONG lastTravel=0;
    float distance=30,height=12,bearing=90,smoothing=80;
    Vec focus{};
    ULONGLONG tick{};
    bool valid()const{
        return (topDown==0||topDown==1)&&(automatic==0||automatic==1)&&distance>=5&&distance<=250&&height>=1&&height<=150&&
            bearing>=-180&&bearing<=180&&smoothing>=0&&smoothing<=500;
    }
    bool sample(Vec target,ULONGLONG now,float* pose,RenderMatrix& matrix,const Vec& direction=Vec{}){
        if(!valid())return false;
        for(float n:target)if(!std::isfinite(n)||std::abs(n)>100000)return false;
        float alpha=tick&&smoothing>0?1.f-std::exp(-float(now-tick)/smoothing):1.f;
        for(int i=0;i<3;++i)focus[i]+=alpha*(target[i]-focus[i]);
        float angle{};
        if(!automatic){
            hasHeading=hasAnchor=hasTravel=false;
        }else{
            if(!hasAnchor){anchor=target;hasAnchor=true;}
            const float dx=target[0]-anchor[0],dy=target[1]-anchor[1];
            // Accumulate short steps between frames and ignore idle jitter.
            if(dx*dx+dy*dy>=0.75f*0.75f){
                travel=std::atan2(dy,dx)*57.29577951f;
                anchor=target;hasTravel=true;lastTravel=now;
            }
            // A constant unit vector passes validation even when the unit turns.
            // Once movement is observed, keep its bearing through stops.
            if(hasTravel||facingAngle(direction,angle)){
                const float desired=hasTravel?travel:angle;
                heading=hasHeading?turnToward(heading,desired,alpha):
                    (hasTravel?turnToward(bearing,desired,alpha):desired);
                hasHeading=true;
            }
        }
        const float look=topDown?90.f:(hasHeading?heading:bearing);
        tick=now;
        constexpr float rad=0.01745329252f;
        pose[0]=focus[0]-distance*std::cos(look*rad);
        pose[1]=focus[1]-distance*std::sin(look*rad);
        pose[2]=focus[2]+height;
        pose[3]=look;
        pose[4]=std::atan2(5.f-height,distance)/rad;
        if(topDown){
            // Keep +Y at screen top even when the formation reverses.
            pose[0]=target[0];pose[1]=target[1];pose[2]=target[2]+350.f;
            pose[4]=-90.f;
        }
        pose[5]=0;
        matrix=makeRenderMatrix(pose[0],pose[1],pose[2],look,pose[4],0);
        return renderMatrixValid(matrix)&&std::abs(renderDeterminant(matrix)-1)<0.01;
    }
};
// Orbit around the controlled member, independent of unit yaw and travel.
struct SoldierCamera {
    float bearing=90, pitch=-15.524111f; // Original 36 back, 15 high, aim at +5.
    void look(float dx,float dy){
        bearing=std::remainder(bearing-dx*.12f,360.f);
        pitch=(std::max)(-70.f,(std::min)(4.f,pitch-dy*.12f));
    }
    bool sample(Vec position,float* pose,RenderMatrix& matrix)const{
        for(float v:position)if(!std::isfinite(v)||std::abs(v)>100000)return false;
        constexpr float rad=0.01745329252f;
        const float radius=std::hypot(36.f,10.f);
        const float back=radius*std::cos(pitch*rad);
        pose[0]=position[0]-back*std::cos(bearing*rad);
        pose[1]=position[1]-back*std::sin(bearing*rad);
        pose[2]=position[2]+5-radius*std::sin(pitch*rad);
        pose[3]=bearing;pose[4]=pitch;pose[5]=0;
        matrix=makeRenderMatrix(pose[0],pose[1],pose[2],bearing,pitch,0);
        return renderMatrixValid(matrix)&&std::abs(renderDeterminant(matrix)-1)<.01f;
    }
};
inline bool soldierCameraTest(){
    SoldierCamera attached;
    float pose[6]{};RenderMatrix m{};
    if(!attached.sample({100,200,10},pose,m)||std::abs(pose[0]-100)>.001f||
       std::abs(pose[1]-164)>.001f||std::abs(pose[2]-25)>.001f)return false;
    attached.look(750,0);
    if(!attached.sample({130,250,20},pose,m)||std::abs(pose[0]-94)>.001f||
       std::abs(pose[1]-250)>.001f||pose[3]!=0)return false;
    attached.look(0,-2000);
    if(!attached.sample({10,20,5},pose,m)||pose[3]!=0||pose[4]!=4||pose[2]<5)return false;
    attached.look(-2250,2000);
    return attached.sample({0,0,0},pose,m)&&pose[3]==-90&&pose[4]==-70;
}
inline bool followTest(){
    if(!soldierCameraTest())return false;
    FollowCamera f;float p[6]{};RenderMatrix m{};
    if(!f.sample({100,200,10},100,p,m)||std::abs(p[0]-100)>.001||p[1]!=170||p[2]!=22||p[4]>=0)return false;
    if(!f.sample({110,200,10},180,p,m)||std::abs(p[0]-106.3212f)>.001)return false;
    f.smoothing=0;f.bearing=0;
    if(!f.sample({110,200,10},200,p,m)||p[0]!=80||p[1]!=200)return false;
    f.automatic=1;
    if(!f.sample({110,200,10},220,p,m,{0,1,0})||p[3]!=90||p[1]!=170)return false;
    if(!f.sample({110,200,10},240,p,m,{0,0,0})||p[3]!=90)return false;
    if(!f.sample({110,200,10},260,p,m,{2,0,0})||p[3]!=90)return false;
    if(!f.sample({110,200,10},280,p,m,{0,-1,0})||p[3]!=-90)return false;
    if(std::abs(std::abs(turnToward(179,-179,.5f))-180)>.01f)return false;
    f.automatic=0;
    if(!f.sample({110,200,10},300,p,m)||p[3]!=0)return false;
    f.automatic=1;
    const Vec stale{1,0,0};
    if(!f.sample({110,200,10},320,p,m,stale)||p[3]!=0)return false;
    if(!f.sample({110,200.4f,10},340,p,m,stale)||p[3]!=0)return false;
    if(!f.sample({110,201,10},360,p,m,stale)||p[3]!=90||p[1]!=171)return false;
    if(!f.sample({110,197,10},380,p,m,stale)||p[3]!=-90||p[1]!=227)return false;
    if(!f.sample({110,197,20},900,p,m,stale)||p[3]!=-90)return false;
    f.automatic=0;
    if(!f.sample({110,197,20},920,p,m)||p[3]!=0||f.hasTravel)return false;
    f.topDown=1;f.smoothing=80;f.automatic=1;
    if(!f.sample({120,215,25},940,p,m)||p[0]!=120||p[1]!=215||p[2]!=375||
       p[3]!=90||p[4]!=-90||std::abs(m[10]-1.f)>.0001f)return false;
    f.topDown=0;f.smoothing=0;f.automatic=0;
    if(!f.sample({120,215,25},960,p,m)||p[0]!=90||p[2]!=37||p[4]==-90)return false;
    f.distance=0;
    return !f.sample({},201,p,m);
}
