// Read-only candidate camera transform validation for an offline FoC session.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

using Mat = std::array<float,16>;
using Vec = std::array<float,3>;
struct Handle{HANDLE h;~Handle(){if(h)CloseHandle(h);}};
double dot(const Vec&a,const Vec&b){return double(a[0])*b[0]+double(a[1])*b[1]+double(a[2])*b[2];}
Vec basis(const Mat&m,int i){return {m[4*i],m[4*i+1],m[4*i+2]};}
bool approximately(double a,double b){return std::isfinite(a)&&std::abs(a-b)<0.02;}
bool affine(const Mat&m){
    for(float x:m)if(!std::isfinite(x))return false;
    if(!approximately(m[3],0)||!approximately(m[7],0)||!approximately(m[11],0)||!approximately(m[15],1))return false;
    auto a=basis(m,0),b=basis(m,1),c=basis(m,2);
    return approximately(dot(a,a),1)&&approximately(dot(b,b),1)&&approximately(dot(c,c),1)&&approximately(dot(a,b),0)&&approximately(dot(a,c),0)&&approximately(dot(b,c),0);
}
template<class T> bool read(HANDLE process,uintptr_t p,T& value){
    SIZE_T n=0;return ReadProcessMemory(process,reinterpret_cast<LPCVOID>(p),&value,sizeof(value),&n)&&n==sizeof(value);
}
void print(const Vec&v){std::cout<<"["<<v[0]<<","<<v[1]<<","<<v[2]<<"]";}
int test(){
    Mat m{1,0,0,0,0,0.8f,0.6f,0,0,-0.6f,0.8f,0,1000,2000,500,1};
    if(!affine(m))return 1;m[0]=5;if(affine(m))return 1;
    std::cout<<"camera affine matrix self-test: OK\n";return 0;
}
int main(int argc,char**argv){
    if(argc==2&&std::string(argv[1])=="--self-test")return test();
    if(argc<3||argc>10){std::cerr<<"Usage: camera_watch PID ADDRESS [ADDRESS ...]\n";return 2;}
    char* end=nullptr;unsigned long pid=std::strtoul(argv[1],&end,10);if(!pid||!end||*end)return 2;
    Handle process{OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_VM_READ,FALSE,pid)};
    if(!process.h){std::cerr<<"Read-only OpenProcess failed.\n";return 1;}
    wchar_t path[32768]{};DWORD n=static_cast<DWORD>(std::size(path));
    if(!QueryFullProcessImageNameW(process.h,0,path,&n))return 1;
    const wchar_t* name=std::wcsrchr(path,L'\\');if(!name||_wcsicmp(name+1,L"StarWarsG.exe")!=0)return 2;
    std::vector<uintptr_t> addresses;
    for(int i=2;i<argc;i++){end=nullptr;auto raw=std::strtoull(argv[i],&end,0);if(!raw||!end||*end||raw<48||raw%4!=0)return 2;addresses.push_back(static_cast<uintptr_t>(raw));}
    const char* prompts[]={
        "Baseline: hold camera stationary.",
        "Pan: move across the battlefield without zooming, then stop.",
        "Zoom: zoom in or out several notches without panning, then stop.",
        "Rotate: rotate the camera if available, or zoom back to the original level; stop."
    };
    for(const char* p:prompts){
        std::cout<<p<<" Press ENTER to sample.\n"<<std::flush;std::string line;if(!std::getline(std::cin,line))return 2;
        for(auto address:addresses){
            Vec position{};Mat m{};
            std::cout<<"0x"<<std::hex<<address<<std::dec<<" ";
            if(!read(process.h,address,position)){std::cout<<"unreadable (stale address?)\n";continue;}
            std::cout<<std::fixed<<std::setprecision(5)<<"xyz=";print(position);
            if(read(process.h,address-48,m)&&affine(m)){
                std::cout<<" affine=yes basisX=";print(basis(m,0));std::cout<<" basisY=";print(basis(m,1));std::cout<<" basisZ=";print(basis(m,2));
            }else std::cout<<" affine=no";
            std::cout<<"\n";
        }
    }
    return 0;
}

