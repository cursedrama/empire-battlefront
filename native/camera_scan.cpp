// Offline diagnostic: compare finite three-float candidates during controlled camera motion.
// Original code; no injection, memory writes, raw memory dumps, or game asset extraction.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
using Vec = std::array<float,3>;
constexpr SIZE_T Budget = 512ull * 1024 * 1024;
constexpr SIZE_T Chunk = 1024 * 1024;
constexpr size_t CandidateLimit = 200000;
struct Candidate { size_t offset; Vec a, b, c, d; unsigned firstMask; double rank; };
struct Region { uintptr_t base; size_t size; std::vector<unsigned char> baseline, stable; std::vector<Candidate> candidates; };
struct Handle { HANDLE h; ~Handle(){ if(h) CloseHandle(h); } };
bool plausible(const Vec& v) {
    return std::all_of(v.begin(),v.end(),[](float x){return std::isfinite(x) && std::abs(x)<1000000 && (x==0 || std::abs(x)>=0.0001f);});
}
Vec vecAt(const std::vector<unsigned char>& bytes, size_t offset) {
    Vec result; std::memcpy(result.data(), bytes.data()+offset, sizeof(result)); return result;
}
unsigned changed(const Vec& a,const Vec& b) {
    unsigned mask=0; for(unsigned i=0;i<3;i++) if(std::abs(a[i]-b[i])>0.05f) mask|=1u<<i; return mask;
}
bool stable(const Vec& a,const Vec& b) {
    for(unsigned i=0;i<3;i++) if(!std::isfinite(a[i]) || !std::isfinite(b[i]) || std::abs(a[i]-b[i])>0.005f) return false; return true;
}
double norm(const Vec& v) {
    return std::sqrt(static_cast<double>(v[0])*v[0]+static_cast<double>(v[1])*v[1]+static_cast<double>(v[2])*v[2]);
}
Vec delta(const Vec& a,const Vec& b) { return {b[0]-a[0],b[1]-a[1],b[2]-a[2]}; }
double cosine(const Vec& a,const Vec& b) {
    double denom=norm(a)*norm(b); if(denom<0.000001)return 0;
    return (static_cast<double>(a[0])*b[0]+static_cast<double>(a[1])*b[1]+static_cast<double>(a[2])*b[2])/denom;
}
double rankMotion(const Candidate& c) {
    Vec first=delta(c.a,c.b), second=delta(c.b,c.c), reverse=delta(c.c,c.d);
    double firstLen=norm(first),secondLen=norm(second),reverseLen=norm(reverse);
    if(firstLen<0.05||secondLen<0.05||reverseLen<0.05)return -1;
    double reversal=cosine(second,reverse);
    if(reversal> -0.7)return -1;
    double orthogonality=1.0-std::abs(cosine(first,second));
    double magnitude=std::min({norm(c.a),norm(c.b),norm(c.c),norm(c.d)});
    double weakest=std::min({firstLen,secondLen,reverseLen});
    double ratio=std::min(secondLen,reverseLen)/std::max(secondLen,reverseLen);
    // Browser reference observations place two horizontal coordinates in the hundreds/thousands.
    // This is a soft preference, not a native coordinate-system or scale assumption.
    const auto inWorldRange=[](const Vec& v){
        unsigned axes=0; for(float x:v) if(std::abs(x)>=100 && std::abs(x)<=5000) axes++;
        return axes>=2 && norm(v)<10000;
    };
    const double referenceBonus=inWorldRange(c.a)&&inWorldRange(c.b)&&inWorldRange(c.c)&&inWorldRange(c.d)?15:0;
    // Cap magnitude bonuses to avoid overranking unrelated enormous numeric values.
    return 10*(-reversal)+6*orthogonality+4*ratio+4*std::log10(1+std::min(magnitude,5000.0))+4*std::log10(1+std::min(weakest,500.0))+referenceBonus;
}
bool readable(HANDLE process, uintptr_t base, size_t size, std::vector<unsigned char>& b) {
    b.resize(size); SIZE_T n=0;
    return ReadProcessMemory(process,reinterpret_cast<LPCVOID>(base),b.data(),size,&n) && n==size;
}
void prompt(const char* message) { std::cout<<message<<"\nPress ENTER here when ready (or close this console to cancel).\n"<<std::flush; std::string s; if(!std::getline(std::cin,s)) std::exit(2); }
bool qualified(const MEMORY_BASIC_INFORMATION& mbi) {
    DWORD p=mbi.Protect & 0xff;
    return mbi.State==MEM_COMMIT && (mbi.Type==MEM_PRIVATE || mbi.Type==MEM_IMAGE) &&
        !(mbi.Protect & PAGE_GUARD) && (p==PAGE_READWRITE || p==PAGE_WRITECOPY || p==PAGE_EXECUTE_READWRITE || p==PAGE_EXECUTE_WRITECOPY);
}
int selfTest() {
    Vec a{10,20,80}, still{10,20,80}, pan{15,20,80}, pan2{15,28,80};
    if(!plausible(a)||!stable(a,still)||stable(a,pan)||changed(a,pan)!=1||changed(pan,pan2)!=2||plausible(Vec{NAN,0,0})) return 1;
    Candidate world{0,{100,200,80},{150,200,80},{150,250,80},{150,202,80},1,0};
    Candidate flags{0,{0,0,0},{0,1,0},{1,1,0},{0,1,0},2,0};
    Candidate wrong=world;wrong.d={150,300,80};
    if(rankMotion(world)<=rankMotion(flags)||rankMotion(wrong)>=0)return 1;
    std::cout<<"camera candidate filter and reverse-motion ranking self-test: OK\n"; return 0;
}
int main(int argc,char** argv) {
    if(argc==2 && std::string(argv[1])=="--self-test") return selfTest();
    if(argc!=2){std::cerr<<"Usage: camera_scan PID\n";return 2;}
    char* end=nullptr; unsigned long pid=std::strtoul(argv[1],&end,10); if(!pid||!end||*end)return 2;
    Handle process{OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,pid)};
    if(!process.h){std::cerr<<"Read-only OpenProcess failed: "<<GetLastError()<<"\n";return 1;}
    wchar_t path[32768]{}; DWORD n=static_cast<DWORD>(std::size(path));
    if(!QueryFullProcessImageNameW(process.h,0,path,&n)){return 1;}
    const wchar_t* name=std::wcsrchr(path,L'\\'); if(!name||_wcsicmp(name+1,L"StarWarsG.exe")!=0){std::cerr<<"Unexpected image\n";return 2;}
    std::vector<Region> regions; size_t scanned=0; unsigned long long eligible=0;
    std::cout<<"Use movement keys or screen-edge scrolling only. Do not rotate, zoom or order units during A-G. Stop fully before pressing ENTER.\n";
    prompt("A: Start away from the map edges. Hold the camera still.");
    for(uintptr_t addr=0;;) {
        MEMORY_BASIC_INFORMATION mbi{}; if(!VirtualQueryEx(process.h,reinterpret_cast<LPCVOID>(addr),&mbi,sizeof(mbi)))break;
        uintptr_t base=reinterpret_cast<uintptr_t>(mbi.BaseAddress), next=base+mbi.RegionSize;
        if(next<=addr)break;
        if(qualified(mbi)){
            eligible+=mbi.RegionSize;
            for(size_t off=0;off<mbi.RegionSize && scanned<Budget;){
                size_t size=std::min({static_cast<size_t>(mbi.RegionSize-off),static_cast<size_t>(Chunk),static_cast<size_t>(Budget-scanned)});
                if(size<sizeof(Vec))break;
                Region r{}; r.base=base+off;r.size=size;
                if(readable(process.h,r.base,r.size,r.baseline)){scanned+=size;regions.push_back(std::move(r));}
                off+=size;
            }
        }
        addr=next;
    }
    std::cout<<"Coverage: "<<scanned/(1024*1024)<<" MiB captured of "<<eligible/(1024*1024)<<" MiB eligible (512 MiB cap).\n";
    if(regions.empty()){std::cerr<<"No readable regions.\n";return 1;}
    std::vector<unsigned char> bytes;
    prompt("B: Keep the camera at exactly the same location. Wait two seconds.");
    for(auto& r:regions){
        if(!readable(process.h,r.base,r.size,bytes)){r.baseline.clear();continue;}
        r.stable.resize(r.size/4);
        for(size_t off=0;off+4<=r.size;off+=4) {
            float a,b;std::memcpy(&a,r.baseline.data()+off,4);std::memcpy(&b,bytes.data()+off,4);
            r.stable[off/4]=std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=0.005f;
        }
    }
    prompt("C: Move RIGHT across the battlefield. Stop without rotating or zooming.");
    size_t count=0, omitted=0;
    for(auto& r:regions){
        if(r.baseline.empty()||!readable(process.h,r.base,r.size,bytes)){r.baseline.clear();r.stable.clear();continue;}
        for(size_t off=0;off+sizeof(Vec)<=r.size;off+=4){
            size_t i=off/4;if(!r.stable[i]||!r.stable[i+1]||!r.stable[i+2])continue;
            Vec a=vecAt(r.baseline,off),b=vecAt(bytes,off);unsigned m=changed(a,b);
            if(!plausible(a)||!plausible(b)||!m)continue;
            if(count>=CandidateLimit){omitted++;continue;}
            r.candidates.push_back(Candidate{off,a,b,{},{},m,0});count++;
        }
        std::vector<unsigned char>().swap(r.baseline);std::vector<unsigned char>().swap(r.stable);
    }
    std::cout<<"After moving right: "<<count<<" retained; "<<omitted<<" omitted by cap.\n";
    prompt("D: Leave the camera in the same new location. Wait two seconds.");
    for(auto& r:regions){
        if(r.candidates.empty())continue;
        if(!readable(process.h,r.base,r.size,bytes)){r.candidates.clear();continue;}
        r.candidates.erase(std::remove_if(r.candidates.begin(),r.candidates.end(),[&](const Candidate& c){return !stable(c.b,vecAt(bytes,c.offset));}),r.candidates.end());
    }
    prompt("E: Move toward the TOP of the screen across the battlefield. Stop without rotating or zooming.");
    for(auto& r:regions){
        if(r.candidates.empty())continue;
        if(!readable(process.h,r.base,r.size,bytes)){r.candidates.clear();continue;}
        for(auto& c:r.candidates)c.c=vecAt(bytes,c.offset);
        r.candidates.erase(std::remove_if(r.candidates.begin(),r.candidates.end(),[](const Candidate& c){return !plausible(c.c)||!changed(c.b,c.c);}),r.candidates.end());
    }
    prompt("F: Leave the camera at the same location as E. Wait two seconds.");
    for(auto& r:regions){
        if(r.candidates.empty())continue;
        if(!readable(process.h,r.base,r.size,bytes)){r.candidates.clear();continue;}
        r.candidates.erase(std::remove_if(r.candidates.begin(),r.candidates.end(),[&](const Candidate& c){return !stable(c.c,vecAt(bytes,c.offset));}),r.candidates.end());
    }
    prompt("G: Move toward the BOTTOM of the screen about the same distance as in E. Stop near the location from C.");
    struct Ranked {uintptr_t address;Candidate c;};
    std::vector<Ranked> ranked;
    for(auto& r:regions){
        if(r.candidates.empty()||!readable(process.h,r.base,r.size,bytes))continue;
        for(auto c:r.candidates){
            c.d=vecAt(bytes,c.offset);
            if(!plausible(c.d))continue;
            c.rank=rankMotion(c);
            if(c.rank>=0)ranked.push_back({r.base+c.offset,c});
        }
    }
    std::stable_sort(ranked.begin(),ranked.end(),[](const Ranked& a,const Ranked& b){return a.c.rank>b.c.rank;});
    std::cout<<"Candidates: "<<ranked.size()<<" (not verified coordinates). Showing at most 30.\n";
    auto print=[](const Vec& v){std::cout<<"["<<v[0]<<","<<v[1]<<","<<v[2]<<"]";};
    for(size_t i=0;i<std::min<size_t>(30,ranked.size());i++){
        auto& r=ranked[i];std::cout<<"0x"<<std::hex<<r.address<<std::dec<<" score="<<r.c.rank<<" A=";print(r.c.a);std::cout<<" C=";print(r.c.b);std::cout<<" E=";print(r.c.c);std::cout<<" G=";print(r.c.d);std::cout<<"\n";
    }
    return 0;
}

