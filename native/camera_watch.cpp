// Read-only candidate camera transform validation for an offline FoC session.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

unsigned sampleCount=600, intervalMs=50;
double stability=0.05, pairTolerance=0.02f;
double option(const wchar_t* key,double fallback,double low,double high){
    wchar_t buf[32]{},*end=nullptr;
    DWORD n=GetEnvironmentVariableW(key,buf,32);
    if(!n||n>=32)return fallback;
    double v=std::wcstod(buf,&end);
    return end!=buf&&!*end&&v>=low&&v<=high?v:fallback;
}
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
using Chain=std::array<uintptr_t,4>;
constexpr Chain paths[]={
    {0xa6eb48,0x68,0x610,0x1bf0},{0xa6fe20,0x68,0x860,0x1bf0},
    {0xa61a08,0x8a0,0xe78,0xd04},{0xb31008,0xb88,0x1778,0xd04},
    {0xa70a40,0x1c80,0x78,0xe00},{0xa62718,0xd70,0xe78,0x1358},
    {0xb3ae48,0x104c,0x11a8,0xef0},{0xb3ae40,0x1058,0x11a8,0xef0}
};
uintptr_t resolve(HANDLE h,uintptr_t base,const Chain& chain){
    uintptr_t p=base;
    for(size_t i=0;i<chain.size();++i){
        if(!p||p>UINTPTR_MAX-chain[i])return 0;
        p+=chain[i];
        if(i<3 && !read(h,p,p))return 0;
    }
    return p;
}
struct Motion {
    Vec previous{};
    int samples=0;
    bool pan=false,zoom=false;
    void add(int stage,const Vec& v){
        if(stage!=samples)return;
        if(stage==1)pan=std::hypot(v[0]-previous[0],v[1]-previous[1])>0.05;
        if(stage==2)zoom=std::abs(v[2]-previous[2])>0.05;
        previous=v;
        ++samples;
    }
    bool eligible(int stage)const{
        return samples==stage+1 && (stage<1||pan) && (stage<2||zoom);
    }
};
constexpr uintptr_t pairGap=0x1e610;
static_assert(0x23e601edd40ull-0x23e601cf730ull==pairGap);
static_assert(0x1f98c1cdd40ull-0x1f98c1af730ull==pairGap);
enum class Sample { ok, readA, matrix, readB, basisChanged, range, mismatch, origin };
constexpr const char* labels[]={"ok","read-A","non-affine","read-B","basis-changed","range","pair-mismatch","near-origin"};
Sample inspectPair(HANDLE h,uintptr_t a,Vec& v,Vec& b){
    Mat m{};
    if(!read(h,a-48,m))return Sample::readA;
    if(!affine(m))return Sample::matrix;
    if(!read(h,a+pairGap,b))return Sample::readB;
    for(int i=0;i<12;i++)if(!approximately(m[i],i%5==0?1:0))return Sample::basisChanged;
    v=basis(m,3);
    for(int i=0;i<3;i++)
        if(!std::isfinite(v[i])||!std::isfinite(b[i])||std::abs(v[i])>100000)return Sample::range;
    for(int i=0;i<3;i++)if(std::abs(v[i]-b[i])>pairTolerance)return Sample::mismatch;
    return dot(v,v)>1?Sample::ok:Sample::origin;
}
bool pairSample(HANDLE h,uintptr_t a,Vec& v){
    Vec b{};
    return inspectPair(h,a,v,b)==Sample::ok;
}
std::vector<uintptr_t> findPairs(HANDLE h,uintptr_t start,uintptr_t limit){
    std::vector<uintptr_t> result;
    size_t probes=0;
    for(auto p=start;p<limit;){
        MEMORY_BASIC_INFORMATION info{};
        if(!VirtualQueryEx(h,reinterpret_cast<void*>(p),&info,sizeof(info)))break;
        auto end=reinterpret_cast<uintptr_t>(info.BaseAddress)+info.RegionSize;
        if(end<=p)break;
        if(end>limit)end=limit;
        if(info.State==MEM_COMMIT && info.Type==MEM_PRIVATE && !(info.Protect&PAGE_GUARD)
            && (info.Protect&255)==PAGE_READWRITE){
            for(auto a=p+0x730;a<end;a+=4096){
                if(++probes>524288 || result.size()>=128){
                    std::cout<<"Search capped; coverage incomplete.\n";return result;
                }
                Vec v{};
                if(pairSample(h,a,v))result.push_back(a);
            }
        }
        p=end;
    }
    std::cout<<"Pages checked: "<<probes<<"\n";
    return result;
}
bool translation(const Mat& m,Vec& v){
    if(!affine(m))return false;
    for(int i=0;i<12;i++)if(!approximately(m[i],i%5==0?1:0))return false;
    v=basis(m,3);
    for(float x:v)if(std::abs(x)>100000)return false;
    return dot(v,v)>1;
}
std::vector<uintptr_t> translations(HANDLE h,uintptr_t start,uintptr_t limit){
    std::vector<uintptr_t> hits;
    constexpr size_t block=1024*1024;
    std::vector<unsigned char> buf(block+48);
    size_t bytes=0,failed=0,aligned=0;
    for(auto p=start;p<limit;){
        MEMORY_BASIC_INFORMATION info{};
        if(!VirtualQueryEx(h,reinterpret_cast<void*>(p),&info,sizeof(info)))break;
        auto end=reinterpret_cast<uintptr_t>(info.BaseAddress)+info.RegionSize;
        if(end<=p)break;
        if(end>limit)end=limit;
        if(info.State==MEM_COMMIT && info.Type==MEM_PRIVATE && !(info.Protect&PAGE_GUARD)
            && (info.Protect&255)==PAGE_READWRITE){
            for(auto q=p;q<end;q+=block){
                size_t n=end-q<buf.size()?end-q:buf.size();
                SIZE_T got=0;
                if(!ReadProcessMemory(h,reinterpret_cast<void*>(q),buf.data(),n,&got)||got!=n){++failed;continue;}
                bytes+=n;
                for(size_t i=0;i+64<=n;i+=16){
                    float first;std::memcpy(&first,buf.data()+i,4);
                    if(!approximately(first,1))continue;
                    Mat m{};Vec v{};
                    std::memcpy(m.data(),buf.data()+i,64);
                    if(!translation(m,v))continue;
                    auto a=q+i+48;
                    hits.push_back(a);
                    if((a&4095)==0x730)++aligned;
                    if(hits.size()>=65536){std::cout<<"Candidate cap reached, incomplete coverage.\n";return hits;}
                }
                if(bytes>=2147483648ull){std::cout<<"Read cap reached, incomplete coverage.\n";return hits;}
            }
        }
        p=end;
    }
    std::cout<<"Translation candidates="<<hits.size()<<" old page offset="<<aligned<<" failed blocks="<<failed<<"\n";
    return hits;
}
bool reverseMove(Vec start,Vec right,Vec zoom,Vec left,bool report=false){
    double x=right[0]-start[0],y=right[1]-start[1];
    double u=left[0]-zoom[0],v=left[1]-zoom[1];
    double a=std::hypot(x,y),b=std::hypot(u,v);
    double cosine=a*b>0?(x*u+y*v)/(a*b):0;
    double dz=std::abs(zoom[2]-right[2]),drift=std::abs(left[2]-zoom[2]);
    const char* reason=a<=5?"short-right":dz<=5?"small-zoom":b<=5?"short-left":
        cosine>=-0.9?"direction":drift>=5?"height-drift":nullptr;
    if(report)std::cout<<"Reverse check: right="<<a<<" left="<<b<<" cosine="<<cosine
        <<" zoomDelta="<<dz<<" leftHeightDelta="<<drift<<" result="<<(reason?reason:"pass")<<"\n";
    return !reason;
}
Sample inspectSingle(HANDLE h,uintptr_t addr,Vec& v){
    Mat m{};
    if(!read(h,addr-48,m))return Sample::readA;
    return translation(m,v)?Sample::ok:Sample::matrix;
}
int streamCamera(HANDLE h,uintptr_t addr,unsigned count=sampleCount,void (*prepare)(unsigned)=nullptr,bool single=false){
    auto start=GetTickCount64();
    const bool continuous=option(L"EB_CONTINUOUS",0,0,1)==1 && !prepare;
    unsigned misses=0,total=0,longest=0;
    Sample previous=Sample::ok;
    for(unsigned i=0;continuous||i<count;i++){
        if(continuous){DWORD exit=0;if(!GetExitCodeProcess(h,&exit)||exit!=STILL_ACTIVE)return 3;}
        Vec v{},b{};
        if(prepare)prepare(i);
        auto status=single?inspectSingle(h,addr,v):inspectPair(h,addr,v,b);
        if(status==Sample::ok){
            if(misses)std::cout<<"Recovered at seq="<<i<<" after "<<misses<<" misses\n";
            misses=0;
        }else{
            ++total;
            if(++misses>longest)longest=misses;
            if(status!=previous||misses%20==0){
                std::cout<<"Lost seq="<<i<<" reason="<<labels[static_cast<unsigned>(status)]<<" streak="<<misses;
                if(status==Sample::mismatch)
                    std::cout<<" deltaXYZ="<<v[0]-b[0]<<","<<v[1]-b[1]<<","<<v[2]-b[2];
                std::cout<<"\n";
            }
        }
        previous=status;
        std::cout<<(single?"@candidate ":"@camera ")<<i<<" "<<GetTickCount64()-start<<" ";
        if(status==Sample::ok)std::cout<<std::setprecision(9)<<v[0]<<" "<<v[1]<<" "<<v[2];
        else std::cout<<"invalid";
        std::cout<<std::endl;
        if(!std::cout)return 4;
        if(continuous&&misses>=100){std::cerr<<"Camera tracking unavailable for 100 consecutive samples.\n";return 3;}
        Sleep(intervalMs);
    }
    std::cout<<"Tracking valid="<<count-total<<"/"<<count<<" longestGapSamples="<<longest<<" finalGapSamples="<<misses<<std::endl;
    return misses>=20||total==count?3:0;
}
bool direction(Vec a,Vec b,double& angle){
    double x=b[0]-a[0],y=b[1]-a[1];
    if(std::hypot(x,y)<20)return false;
    angle=std::atan2(y,x)*180.0/3.141592653589793;
    return true;
}
bool headingCheck(Vec start,Vec right,Vec rotated,Vec moved,Vec up){
    double first=0,second=0,forward=0;
    if(!direction(start,right,first)||!direction(rotated,moved,second)||!direction(moved,up,forward)){
        std::cout<<"Movement too short. Use at least 20 map units per move.\n";return false;
    }
    double turn=std::remainder(second-first,360.0);
    double axes=std::remainder(forward-second,360.0);
    std::cout<<"XY degrees: initialRight="<<first<<" rotatedRight="<<second
             <<" turn="<<turn<<" screenUp="<<forward<<" axisSeparation="<<axes<<"\n";
    return std::abs(turn)>=15 && std::abs(std::abs(axes)-90)<=10;
}
struct HeadingTrack {
    uintptr_t addr;
    bool paired;
    Vec start,right;
    Vec points[3]{},prior{};
    bool active=true,ready=false,havePrior=false;
    Sample reason=Sample::ok;
};
bool headingStep(HANDLE h,std::vector<HeadingTrack>& tracks,int step){
    for(auto& t:tracks){t.ready=false;t.havePrior=false;}
    for(int attempt=0;attempt<=10;++attempt){
        bool pending=false;
        for(auto& t:tracks){
            if(!t.active||t.ready)continue;
            Vec v{},b{};
            auto status=t.paired?inspectPair(h,t.addr,v,b):inspectSingle(h,t.addr,v);
            if(status!=Sample::ok){
                if(!attempt||status!=t.reason){
                    std::cout<<"A=0x"<<std::hex<<t.addr<<std::dec<<" rejected="<<labels[static_cast<unsigned>(status)];
                    if(status==Sample::mismatch){std::cout<<" A=";print(v);std::cout<<" B=";print(b);}
                    std::cout<<"\n";
                }
                t.havePrior=false;
            }else{
                if(t.havePrior&&std::hypot(v[0]-t.prior[0],v[1]-t.prior[1],v[2]-t.prior[2])<=stability){
                    t.points[step]=v;t.ready=true;
                    std::cout<<"A=0x"<<std::hex<<t.addr<<std::dec<<" stable xyz=";print(v);std::cout<<"\n";
                }
                t.prior=v;t.havePrior=true;
            }
            t.reason=status;
            if(!t.ready)pending=true;
        }
        if(!pending)break;
        if(attempt<10)Sleep(200);
    }
    bool any=false;
    for(auto& t:tracks){
        if(t.active&&!t.ready){
            t.active=false;
            std::cout<<"Dropped A=0x"<<std::hex<<t.addr<<std::dec<<" step="<<step+1
                     <<" last="<<(t.reason==Sample::ok?"no stable pair of readings":labels[static_cast<unsigned>(t.reason)])<<"\n";
        }
        any|=t.active;
    }
    return any;
}
int measureHeading(HANDLE h,std::vector<HeadingTrack>& tracks){
    if(tracks.empty()||tracks.size()>20){std::cerr<<"Need 1-20 heading candidates.\n";return 2;}
    std::cout<<"Heading diagnostics: "<<tracks.size()<<" independent candidates\n";
    const char* steps[]={"ROTATE horizontally about 45 degrees in place",
        "Move RIGHT only without zooming or rotating",
        "Move toward the TOP of the screen only without zooming or rotating"};
    for(int i=0;i<3;++i){
        std::cout<<steps[i]<<". Stop for two seconds, then press ENTER.\n"<<std::flush;
        std::string line;
        if(!std::getline(std::cin,line)){std::cerr<<"Heading input closed.\n";return 2;}
        if(!headingStep(h,tracks,i)){std::cerr<<"No stable heading candidates remain.\n";return 2;}
    }
    bool any=false;
    for(auto& t:tracks)if(t.active){
        std::cout<<"A=0x"<<std::hex<<t.addr<<std::dec<<" source="<<(t.paired?"paired":"single diagnostic")<<"\n";
        bool ok=headingCheck(t.start,t.right,t.points[0],t.points[1],t.points[2]);
        std::cout<<"Heading geometry "<<(ok?"consistent":"inconclusive")<<"\n";
        any|=ok;
    }
    return any?0:2;
}
int discover(HANDLE h,bool stream,bool heading){
    SYSTEM_INFO sys{};GetSystemInfo(&sys);
    auto start=reinterpret_cast<uintptr_t>(sys.lpMinimumApplicationAddress);
    auto limit=reinterpret_cast<uintptr_t>(sys.lpMaximumApplicationAddress);
    std::cout<<"Hold still while locating pairs.\n"<<std::flush;
    auto pairs=findPairs(h,start,limit);
    std::cout<<"Initial pairs: "<<pairs.size()<<"\n";
    auto hits=translations(h,start,limit);
    const char* prompts[]={"Hold still","Move RIGHT across the map without rotating or zooming","Zoom several notches without rotating"};
    std::vector<Motion> tracks(hits.size());
    std::vector<Vec> before(hits.size());
    std::vector<bool> ok(hits.size());
    auto sample=[&](size_t i,Vec& v){Mat m{};return read(h,hits[i]-48,m)&&translation(m,v);};
    uintptr_t selected=0;
    std::vector<Vec> initial(hits.size()),right(hits.size());
    size_t lone=0,finalCount=0;
    std::vector<HeadingTrack> headings;
    std::vector<bool> consistent(hits.size(),true);
    for(int s=0;s<3;++s){
        if(s){
            std::cout<<prompts[s]<<". Wait for motion to stop, then press ENTER.\n"<<std::flush;
            std::string line;if(!std::getline(std::cin,line))return 2;
        }
        for(size_t i=0;i<hits.size();++i)ok[i]=(!s||tracks[i].eligible(s-1))&&sample(i,before[i]);
        Sleep(100);
        size_t remaining=0,paired=0;
        for(size_t i=0;i<hits.size();i++){
            Vec v{},other{};
            if(!ok[i]||!sample(i,v))continue;
            auto& b=before[i];
            if(std::hypot(v[0]-b[0],v[1]-b[1],v[2]-b[2])>stability)continue;
            tracks[i].add(s,v);
            if(!tracks[i].eligible(s))continue;
            ++remaining;
            if(s==0)initial[i]=v;
            if(s==1)right[i]=v;
            if(s==2){lone=i;++finalCount;}
            bool match=pairSample(h,hits[i],other);
            if(!match)consistent[i]=false;
            if(heading&&s==2)headings.push_back({hits[i],bool(consistent[i]),initial[i],right[i]});
            if(!heading&&stream&&s==2&&consistent[i]){
                if(selected){std::cerr<<"Ambiguous camera pairs.\n";return 2;}
                selected=hits[i];
            }
            if(match)++paired;
            if((s==2&&remaining<=20)||(match&&paired<=4)){
                std::cout<<"A=0x"<<std::hex<<hits[i]<<std::dec<<" paired="<<match<<" xyz=";print(v);std::cout<<"\n";
            }
        }
        std::cout<<"Stage "<<s<<" surviving transforms: "<<remaining<<" matching gap: "<<paired<<"\n";
        if(!remaining)break;
    }
    if(heading)return measureHeading(h,headings);
    if(stream){
        if(!selected){
            if(finalCount!=1){std::cerr<<"No unique camera candidate.\n";return 2;}
            auto stable=[&](const char* prompt,Vec& point){
                std::cout<<prompt<<" Stop, wait two seconds and press ENTER.\n"<<std::flush;
                std::string line;
                if(!std::getline(std::cin,line))return false;
                for(int k=0;k<10;++k){
                    Vec first{};
                    auto status=inspectSingle(h,hits[lone],first);
                    Sleep(200);
                    if(status==Sample::ok)status=inspectSingle(h,hits[lone],point);
                    if(status!=Sample::ok){
                        std::cout<<"Sample rejected: "<<labels[static_cast<unsigned>(status)]<<"\n";
                        continue;
                    }
                    double drift=std::hypot(first[0]-point[0],first[1]-point[1],first[2]-point[2]);
                    std::cout<<"Settling drift="<<drift<<" xyz=";print(point);std::cout<<"\n";
                    if(drift<=stability)return true;
                }
                std::cerr<<"No stable reading in ten checks.\n";
                return false;
            };
            Vec origin=tracks[lone].previous;
            std::cout<<"Single candidate. Initial=";print(initial[lone]);std::cout<<" right=";print(right[lone]);std::cout<<"\n";
            bool passed=false;
            for(int attempt=0;attempt<3&&!passed;++attempt){
                if(attempt&&!stable("Retry: zoom OUT near the starting level, then zoom IN a few notches. Do not rotate.",origin))return 2;
                if(std::abs(origin[2]-right[lone][2])<=5){
                    std::cout<<"Zoom height change too small (need >5).\n";continue;
                }
                Vec left{};
                if(!stable("Move LEFT a short distance (about 50 map units), without rotating or zooming.",left))return 2;
                passed=reverseMove(initial[lone],right[lone],origin,left,true);
                if(!passed&&std::hypot(initial[lone][0]-right[lone][0],initial[lone][1]-right[lone][1])<=5)break;
            }
            if(!passed){std::cerr<<"Reverse check unsuccessful. Repeat discovery with a longer RIGHT move.\n";return 2;}

            std::cout<<"Recording single-transform diagnostic samples. Move, zoom and rotate freely.\n"<<std::flush;
            return streamCamera(h,hits[lone],sampleCount,nullptr,true);
        }

        std::cout<<"Recording paired camera samples. Move and zoom in FoC.\n";
        return streamCamera(h,selected);
    }
    return 0;
}
#include "selection.inc"
#include "controller.inc"
int test(){
    if(!poseTest()||!selectionTest())return 1;
    if(!headingCheck({0,0,0},{100,0,0},{0,0,0},{50,50,0},{0,100,0})||
       headingCheck({0,0,0},{100,0,0},{0,0,0},{50,50,0},{100,100,0})||
       headingCheck({0,0,0},{100,0,0},{0,0,0},{50,0,0},{50,50,0}))return 1;
    Vec a{100,100,906},r{200,100,906},z{200,180,384};
    if(!reverseMove(a,r,z,{120,180,384})||reverseMove(a,r,z,{300,180,384})||
       reverseMove(a,r,z,z)||reverseMove(a,r,z,{120,180,450}))return 1;
    if(reverseMove(a,r,z,{120,180,389})||!reverseMove(a,r,z,{120,180,388})||
       reverseMove(a,r,z,{200,100,384})||reverseMove(a,r,r,a))return 1;
    alignas(4096) static unsigned char arena[0x20000]{};
    const auto baseAddress=reinterpret_cast<uintptr_t>(arena);
    Mat transform{1,0,0,0,0,1,0,0,0,0,1,0,3041,1686,89,1};
    std::memcpy(arena+0x730-48,transform.data(),64);

    std::memcpy(arena+0x850-48,transform.data(),64);
    std::vector<HeadingTrack> diagnostic{{baseAddress+0x730,true,{},{}},{baseAddress+0x850,false,{},{}}};
    if(!headingStep(GetCurrentProcess(),diagnostic,0)||diagnostic[0].active||
       !diagnostic[1].active||diagnostic[1].points[0][0]!=3041)return 1;
    std::memset(arena+0x850-48,0,64);
    Vec probe{},other{};
    if(inspectSingle(GetCurrentProcess(),baseAddress+0x730,probe)!=Sample::ok)return 1;
    if(inspectPair(GetCurrentProcess(),baseAddress+0x730,probe,other)!=Sample::mismatch)return 1;
    if(pairSample(GetCurrentProcess(),baseAddress+0x730,probe))return 1;
    std::memcpy(arena+0x730+pairGap,transform.data()+12,12);
    if(!pairSample(GetCurrentProcess(),baseAddress+0x730,probe))return 1;
    auto mem=VirtualAlloc(nullptr,sizeof(arena),MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(!mem)return 1;
    std::memcpy(mem,arena,sizeof(arena));
    auto start=reinterpret_cast<uintptr_t>(mem);
    auto hits=findPairs(GetCurrentProcess(),start,start+sizeof(arena));
    std::memcpy(static_cast<unsigned char*>(mem)+0x850-48,transform.data(),64);
    auto fallback=translations(GetCurrentProcess(),start,start+sizeof(arena));
    if(fallback.size()!=2||fallback[1]!=start+0x850)return 1;
    VirtualFree(mem,0,MEM_RELEASE);
    if(hits.size()!=1||hits.front()!=start+0x730)return 1;
    std::cout<<"Paired position discovery fixture: OK\n";
    Motion replay[8]{};
    for(int s=0;s<4;++s){
        for(int i=0;i<2;++i)replay[i].add(s,{0,0,0});
        if(s>=1)for(auto& m:replay)if(m.eligible(s))return 1;
    }
    Motion moving;
    moving.add(0,{1305,2503,536});moving.add(1,{1442,2378,535});
    moving.add(2,{1340,2399,299});moving.add(3,{1149,2274,299});
    if(!moving.eligible(3))return 1;
    std::cout<<"Restart replay: 0/8 retained. Moving control: 1/1 retained.\n";
    uintptr_t data[8]{};
    auto base=reinterpret_cast<uintptr_t>(data);
    data[1]=base;data[2]=base;data[3]=base;
    Chain sample{8,16,24,32};
    if(resolve(GetCurrentProcess(),base,sample)!=base+32)return 1;
    data[2]=0;
    if(resolve(GetCurrentProcess(),base,sample)!=0)return 1;
    Mat m{1,0,0,0,0,0.8f,0.6f,0,0,-0.6f,0.8f,0,1000,2000,500,1};
    if(!affine(m))return 1;m[0]=5;if(affine(m))return 1;
    std::cout<<"camera affine matrix self-test: OK\n";return 0;
}
int main(int argc,char**argv){
    if(argc==2&&std::string(argv[1])=="--controller-fixture"){
        auto buf=static_cast<unsigned char*>(VirtualAlloc(nullptr,0xb16000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
        if(!buf)return 1;
        uintptr_t base=reinterpret_cast<uintptr_t>(buf);
        std::array<unsigned char,0x338> mode{};
        std::array<float,64> data{};
        data[50]=data[55]=data[60]=1;data[53]=10;data[57]=20;data[61]=30;
        data[5]=45;data[62]=data[63]=0.5f;data[4]=55;data[12]=460;data[17]=35;
        uintptr_t modeAddr=reinterpret_cast<uintptr_t>(mode.data()),cam=reinterpret_cast<uintptr_t>(data.data());
        uintptr_t vt=base+0x8673a0,getter=base+0x3b8190;
        std::memcpy(buf+0xb15418,&modeAddr,sizeof(modeAddr));std::memcpy(mode.data(),&vt,sizeof(vt));
        std::memcpy(buf+0x8673a0+0x1e8,&getter,sizeof(getter));std::memcpy(mode.data()+0x330,&cam,sizeof(cam));
        int result=controllerWatch(GetCurrentProcess(),base,true);
        VirtualFree(buf,0,MEM_RELEASE);return result;
    }
    if(argc==2&&std::string(argv[1])=="--pose-fixture"){
        TacticalPose p{{2120.16f,2509.35f,46.4729f},{2112.99f,2245.6f,423.283f},1.55807f,1,1,55,460,35};
        emitPose(0,0,&p);Sleep(50);emitPose(1,50,nullptr);Sleep(50);
        p={{1795.52f,2413.25f,75.0001f},{2031.37f,2294.96f,451.81f},-63.3636f,1,1,55,460,35};
        emitPose(2,100,&p);return 0;
    }
    if(argc==2&&(std::string(argv[1])=="--fixture"||std::string(argv[1])=="--gap-fixture")){
        static unsigned char data[0x20000]{};
        Mat m{1,0,0,0,0,1,0,0,0,0,1,0,10,20,30,1};
        std::memcpy(data,m.data(),64);
        std::memcpy(data+48+pairGap,m.data()+12,12);
        if(std::string(argv[1])=="--gap-fixture")
            return streamCamera(GetCurrentProcess(),reinterpret_cast<uintptr_t>(data+48),23,[](unsigned i){
                float x=i>=1&&i<=21?11.f:10.f;
                std::memcpy(data+48+pairGap,&x,sizeof(x));
            });
        return streamCamera(GetCurrentProcess(),reinterpret_cast<uintptr_t>(data+48),5);
    }
    if(argc==2&&std::string(argv[1])=="--self-test")return test();
    if(argc<3||argc>10){std::cerr<<"Usage: camera_watch PID ADDRESS [ADDRESS ...]\n";return 2;}
    char* end=nullptr;unsigned long pid=std::strtoul(argv[1],&end,10);if(!pid||!end||*end)return 2;
    const bool heading=argc==3&&std::string(argv[2])=="--heading";
    const bool stream=heading||(argc==3&&std::string(argv[2])=="--stream");
    const bool autoPair=stream||(argc==3&&std::string(argv[2])=="--discover");
    Handle process{OpenProcess((autoPair?PROCESS_QUERY_INFORMATION:PROCESS_QUERY_LIMITED_INFORMATION)|PROCESS_VM_READ,FALSE,pid)};
    if(!process.h){std::cerr<<"Read-only OpenProcess failed.\n";return 1;}
    wchar_t path[32768]{};DWORD n=static_cast<DWORD>(std::size(path));
    if(!QueryFullProcessImageNameW(process.h,0,path,&n))return 1;
    const wchar_t* name=std::wcsrchr(path,L'\\');if(!name||_wcsicmp(name+1,L"StarWarsG.exe")!=0)return 2;
    if(argc==4&&(std::string(argv[2])=="--controller"||std::string(argv[2])=="--controller-stream")){
        auto base=std::strtoull(argv[3],&end,10);
        if(!base||*end||base>UINTPTR_MAX-0xb15418)return 2;
        return controllerWatch(process.h,base,std::string(argv[2])=="--controller-stream");
    }
    if(argc==4&&std::string(argv[2])=="--selection"){
        auto base=std::strtoull(argv[3],&end,10);
        if(!base||*end||base>UINTPTR_MAX-0xb15418)return 2;
        return selectionWatch(process.h,base);
    }
    if(autoPair){
        sampleCount=static_cast<unsigned>(option(L"EB_FRAMES",600,20,12000));
        intervalMs=static_cast<unsigned>(option(L"EB_INTERVAL",50,20,250));
        stability=option(L"EB_STABILITY",0.05,0.001,1);
        pairTolerance=option(L"EB_PAIR",0.02f,0.001,1);
        return discover(process.h,stream,heading);
    }
    std::vector<uintptr_t> addresses;
    const bool relative=argc==4&&std::string(argv[2])=="--base";
    const bool rotation=std::string(argv[2])=="--rotation";
    if(rotation && argc!=6)return 2;
    for(int i=(relative||rotation)?3:2;i<argc;i++){end=nullptr;auto raw=std::strtoull(argv[i],&end,0);if(!raw||!end||*end||raw<48||raw%4!=0)return 2;addresses.push_back(static_cast<uintptr_t>(raw));}
    if(rotation){
        std::cout<<"Recording for 20 seconds. Switch to FoC, hold still, rotate once, then hold still for the final 5 seconds.\n"<<std::flush;
        const auto start=GetTickCount64();
        auto gap=[](const Vec&a,const Vec&b){return std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]);};
        Vec first{};float peak=0,tail=0,movement=0;
        unsigned samples=0,tailCount=0;
        while(GetTickCount64()-start<20000){
            Vec v[3]{};
            for(int j=0;j<3;j++){
                if(!read(process.h,addresses[j],v[j])){std::cerr<<"Unreadable sample\n";return 1;}
                for(float x:v[j])if(!std::isfinite(x)||std::abs(x)>1000000)return 1;
            }
            if(!samples)first=v[0];
            const auto elapsed=GetTickCount64()-start;
            float ab=gap(v[0],v[1]),ac=gap(v[0],v[2]);
            float spread=std::fmax(ab,ac);
            peak=std::fmax(peak,spread);
            movement=std::fmax(movement,gap(first,v[0]));
            if(elapsed>=15000){tail=std::fmax(tail,spread);++tailCount;}
            if(samples++%20==0)std::cout<<elapsed<<"ms A="<<std::fixed<<std::setprecision(3),print(v[0]),std::cout<<" AB="<<ab<<" AC="<<ac<<"\n";
            Sleep(intervalMs);
        }
        std::cout<<"samples="<<samples<<" movement="<<movement<<" peakGap="<<peak<<" final5sMaxGap="<<tail<<" finalSamples="<<tailCount<<"\n";
        return tailCount?0:1;
    }
    const char* prompts[]={
        "Baseline: hold camera stationary.",
        "Pan: move across the battlefield without zooming, then stop.",
        "Zoom: zoom in or out several notches without panning, then stop.",
        "Rotate: rotate the camera if available, or zoom back to the original level; stop."
    };
    SYSTEM_INFO sys{};GetSystemInfo(&sys);
    const auto ceiling=reinterpret_cast<uintptr_t>(sys.lpMaximumApplicationAddress);
    std::vector<Motion> tracks(relative?std::size(paths):addresses.size());
    int stage=0;
    for(const char* p:prompts){
        std::cout<<p<<" Press ENTER to sample.\n"<<std::flush;std::string line;if(!std::getline(std::cin,line))return 2;
        for(size_t i=0;i<(relative?std::size(paths):addresses.size());++i){
            auto address=relative?resolve(process.h,addresses.front(),paths[i]):addresses[i];
            if(relative)std::cout<<"path "<<i+1<<" ";
            if(address<48){std::cout<<"unresolved\n";continue;}
            if(address>ceiling-sizeof(Vec)+1 || address%4){std::cout<<"invalid address\n";continue;}
            Vec position{};Mat m{};
            std::cout<<"0x"<<std::hex<<address<<std::dec<<" ";
            if(!read(process.h,address,position)){std::cout<<"unreadable (stale address?)\n";continue;}
            bool valid=true;
            for(float x:position)if(!std::isfinite(x)||std::abs(x)>1000000)valid=false;
            if(!valid){std::cout<<"invalid vector\n";continue;}
            tracks[i].add(stage,position);
            std::cout<<std::fixed<<std::setprecision(5)<<"xyz=";print(position);
            if(read(process.h,address-48,m)&&affine(m)){
                std::cout<<" affine=yes basisX=";print(basis(m,0));std::cout<<" basisY=";print(basis(m,1));std::cout<<" basisZ=";print(basis(m,2));
            }else std::cout<<" affine=no";
            std::cout<<"\n";
        }
        size_t remaining=0;
        for(const auto& t:tracks)if(t.eligible(stage))++remaining;
        std::cout<<"Motion candidates remaining: "<<remaining<<"/"<<tracks.size()<<"\n";
        if(!remaining){std::cout<<"No candidate passed this run. Stopping early.\n";break;}
        ++stage;
    }
    return 0;
}
