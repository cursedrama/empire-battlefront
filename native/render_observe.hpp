// Focused observer for CameraClass::Set_Transform, retail RVA 0x261BD0.
// Mat3DClass stores three rows of four floats. Preview changes a verified call argument only.
#pragma once
#include <array>
#include <cmath>
using RenderMatrix = std::array<float,12>;
inline bool renderMatrixValid(const RenderMatrix& m){
    for(float f:m)if(!std::isfinite(f)||std::abs(f)>100000.f)return false;
    auto dot=[&](int a,int b){return double(m[a])*m[b]+double(m[a+1])*m[b+1]+double(m[a+2])*m[b+2];};
    for(int i=0;i<12;i+=4)for(int j=0;j<12;j+=4)
        if(std::abs(dot(i,j)-(i==j?1.:0.))>0.02)return false;
    return true;
}
inline bool renderMatrixEqual(const RenderMatrix& a,const RenderMatrix& b){
    for(size_t i=0;i<a.size();++i)if(!std::isfinite(a[i])||!std::isfinite(b[i])||std::abs(a[i]-b[i])>0.001f)return false;
    return true;
}
inline double renderDeterminant(const RenderMatrix& m){
    return double(m[0])*(m[5]*m[10]-m[6]*m[9])-double(m[1])*(m[4]*m[10]-m[6]*m[8])+double(m[2])*(m[4]*m[9]-m[5]*m[8]);
}
struct RenderObservation {
    uintptr_t camera=0,inner=0,ret=0,stack=0,argument=0;
    RenderMatrix matrix{},original{};
    bool overridden=false;
    unsigned revision=0;
    std::array<float,6> pose{};
};

inline RenderMatrix makeRenderMatrix(float x,float y,float z,float bearing,float pitch,float roll){
    constexpr double rad=3.14159265358979323846/180.;
    const double b=bearing*rad,p=pitch*rad,r=roll*rad;
    const double cb=std::cos(b),sb=std::sin(b),cp=std::cos(p),sp=std::sin(p),cr=std::cos(r),sr=std::sin(r);
    // Camera local axes: +X right, +Y up, -Z forward.
    const double right[3]={sb,-cb,0};
    const double up[3]={-cb*sp,-sb*sp,cp};
    const double back[3]={-cb*cp,-sb*cp,-sp};
    RenderMatrix m{};
    const float xyz[3]={x,y,z};
    for(int i=0;i<3;++i){
        m[4*i]=static_cast<float>(right[i]*cr+up[i]*sr);
        m[4*i+1]=static_cast<float>(up[i]*cr-right[i]*sr);
        m[4*i+2]=static_cast<float>(back[i]);m[4*i+3]=xyz[i];
    }
    return m;
}


