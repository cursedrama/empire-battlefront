#include "camera_dispatch.hpp"
#include <iostream>
#include <limits>
#include <thread>
struct Mock {std::array<float,3> focus{};float rotation=0,zoom=0;unsigned calls=0;};
int main(){
    Mock m;
    eb::CameraFunctions api{&m,
        [](void* c,const float* p){auto& m=*static_cast<Mock*>(c);m.focus={p[0],p[1],p[2]};++m.calls;},
        [](void* c,float r){auto& m=*static_cast<Mock*>(c);m.rotation+=r;++m.calls;},
        [](void* c,float z,bool){auto& m=*static_cast<Mock*>(c);m.zoom=z;++m.calls;}};
    eb::CameraDispatch dispatch(std::this_thread::get_id());
    eb::CameraCommand c{1,{2120,2509,46},20,0.5f};
    if(dispatch.submit(c))return 1;
    dispatch.enable(true);
    if(!dispatch.submit(c)||dispatch.submit(c))return 2;
    bool wrong=false;std::thread t([&]{wrong=dispatch.tick(true,api);});t.join();
    if(wrong||m.calls)return 3;
    if(!dispatch.tick(true,api)||dispatch.tick(true,api)||m.calls!=3||m.focus!=c.focus||m.rotation!=20||m.zoom!=0.5f)return 4;
    c.seq=2;c.zoom=std::numeric_limits<float>::quiet_NaN();
    if(dispatch.submit(c))return 5;
    c.zoom=1;if(!dispatch.submit(c))return 6;
    dispatch.enable(false);dispatch.enable(true);
    if(dispatch.tick(true,api)||dispatch.submit(c))return 7;
    c.seq=3;if(!dispatch.submit(c)||dispatch.tick(false,api)||dispatch.tick(true,api))return 8;
    std::cout<<"Camera dispatch: mock function calls, thread guard, replay rejection and disarm passed.\n";
}
