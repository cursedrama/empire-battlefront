// Offline read-only candidate reference discovery; results are hypotheses until restart verification.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cwchar>
#include <iostream>
#include <string>
#include <vector>
constexpr uintptr_t MaxOffset=0x1000;
constexpr size_t Budget=768ull*1024*1024,Chunk=1024*1024,RefCap=8192,PathCap=50000;
struct Handle{HANDLE h;~Handle(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);}};
struct Ref{uintptr_t slot,offset,target;};
struct Path{uintptr_t rva,first,second,target;bool two;};
bool nearBelow(uintptr_t p,uintptr_t target){return p!=0&&p<=target&&target-p<=MaxOffset;}
bool readable(const MEMORY_BASIC_INFORMATION&m){
    auto p=m.Protect&0xff;
    return m.State==MEM_COMMIT&&!(m.Protect&PAGE_GUARD)&&
        (p==PAGE_READONLY||p==PAGE_READWRITE||p==PAGE_WRITECOPY||p==PAGE_EXECUTE_READ||p==PAGE_EXECUTE_READWRITE||p==PAGE_EXECUTE_WRITECOPY);
}
bool writable(const MEMORY_BASIC_INFORMATION&m){
    auto p=m.Protect&0xff;return readable(m)&&(p==PAGE_READWRITE||p==PAGE_WRITECOPY||p==PAGE_EXECUTE_READWRITE||p==PAGE_EXECUTE_WRITECOPY);
}
template<class F> size_t scan(HANDLE process,uintptr_t begin,uintptr_t end,size_t limit,bool module,F fn){
    std::vector<unsigned char> buf;size_t total=0;
    for(uintptr_t addr=begin;addr<end&&total<limit;){
        MEMORY_BASIC_INFORMATION mbi{};
        if(!VirtualQueryEx(process,reinterpret_cast<LPCVOID>(addr),&mbi,sizeof(mbi)))break;
        uintptr_t base=reinterpret_cast<uintptr_t>(mbi.BaseAddress),next=base+mbi.RegionSize;
        if(next<=addr)break;
        if((module?readable(mbi):(writable(mbi)&&(mbi.Type==MEM_PRIVATE||mbi.Type==MEM_IMAGE)))){
            uintptr_t from=std::max(addr,base),to=std::min(next,end);
            for(uintptr_t p=from;p<to&&total<limit;){
                size_t size=std::min({size_t(to-p),Chunk,limit-total});
                if(!size)break;buf.resize(size);SIZE_T got=0;
                if(ReadProcessMemory(process,reinterpret_cast<LPCVOID>(p),buf.data(),size,&got)&&got==size){
                    total+=size;
                    size_t align=(8-(p%8))%8;
                    for(size_t i=align;i+8<=size;i+=8){uintptr_t value=0;std::memcpy(&value,buf.data()+i,8);fn(p+i,value);}
                }
                p+=size;
            }
        }
        addr=next;
    }
    return total;
}
int main(int argc,char**argv){
    static_assert(sizeof(uintptr_t)==8,"x64 only");
    if(argc==2&&std::string(argv[1])=="--self-test"){
        if(!nearBelow(0x1000,0x1100)||nearBelow(0x1000,0x3000)||nearBelow(0x2000,0x1000))return 1;
        std::cout<<"pointer reference filter self-test: OK\n";return 0;
    }
    if(argc<3||argc>10){std::cerr<<"Usage: camera_refs PID ADDRESS [ADDRESS...]\n";return 2;}
    char* end=nullptr;auto pid=std::strtoul(argv[1],&end,10);if(!pid||!end||*end)return 2;
    Handle hp{OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,pid)};
    if(!hp.h){std::cerr<<"OpenProcess read-only failed\n";return 1;}
    wchar_t path[32768]{};DWORD n=static_cast<DWORD>(std::size(path));
    if(!QueryFullProcessImageNameW(hp.h,0,path,&n))return 1;
    const wchar_t* name=std::wcsrchr(path,L'\\');if(!name||_wcsicmp(name+1,L"StarWarsG.exe")!=0)return 2;
    Handle snap{CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,pid)};
    if(snap.h==INVALID_HANDLE_VALUE)return 1;
    MODULEENTRY32W module{};module.dwSize=sizeof(module);
    if(!Module32FirstW(snap.h,&module)||_wcsicmp(module.szModule,L"StarWarsG.exe")!=0)return 1;
    uintptr_t modBase=reinterpret_cast<uintptr_t>(module.modBaseAddr),modEnd=modBase+module.modBaseSize;
    std::vector<uintptr_t> targets;
    for(int i=2;i<argc;i++){
        end=nullptr;auto p=std::strtoull(argv[i],&end,0);if(!p||!end||*end||p%4)return 2;
        float xyz[3]{};SIZE_T got=0;
        if(!ReadProcessMemory(hp.h,reinterpret_cast<LPCVOID>(p),xyz,sizeof(xyz),&got)||got!=sizeof(xyz)){
            std::cerr<<"Candidate unreadable; same live session required.\n";return 2;
        }
        targets.push_back(static_cast<uintptr_t>(p));
    }
    std::vector<Ref> refs;size_t omitted=0;
    SYSTEM_INFO info{};GetSystemInfo(&info);
    uintptr_t endAddress=reinterpret_cast<uintptr_t>(info.lpMaximumApplicationAddress);
    size_t bytes=scan(hp.h,reinterpret_cast<uintptr_t>(info.lpMinimumApplicationAddress),endAddress,Budget,false,[&](uintptr_t slot,uintptr_t value){
        for(auto target:targets)if(nearBelow(value,target)){
            if(refs.size()<RefCap)refs.push_back({slot,target-value,target});else omitted++;
        }
    });
    std::sort(refs.begin(),refs.end(),[](const Ref&a,const Ref&b){return a.slot<b.slot;});
    std::cout<<"Coverage: "<<bytes/(1024*1024)<<" MiB (768 MiB cap); first references="<<refs.size()<<", omitted="<<omitted<<"\n";
    std::vector<Path> paths;size_t dropped=0;
    auto add=[&](Path p){if(paths.size()<PathCap)paths.push_back(p);else dropped++;};
    scan(hp.h,modBase,modEnd,module.modBaseSize,true,[&](uintptr_t slot,uintptr_t value){
        for(auto target:targets)if(nearBelow(value,target))add({slot-modBase,target-value,0,target,false});
        if(!value||value>endAddress-MaxOffset)return;
        auto it=std::lower_bound(refs.begin(),refs.end(),value,[](const Ref&r,uintptr_t v){return r.slot<v;});
        for(;it!=refs.end()&&it->slot<=value+MaxOffset;++it)if(it->slot!=slot)add({slot-modBase,it->slot-value,it->offset,it->target,true});
    });
    std::sort(paths.begin(),paths.end(),[](const Path&a,const Path&b){
        if(a.two!=b.two)return a.two<b.two;
        if(a.first+a.second!=b.first+b.second)return a.first+a.second<b.first+b.second;
        return a.rva<b.rva;
    });
    std::cout<<"Module-rooted paths: "<<paths.size()<<", omitted="<<dropped<<" (not restart-verified). Showing up to 40.\n";
    for(size_t i=0;i<std::min<size_t>(40,paths.size());i++){
        const auto&p=paths[i];std::cout<<std::hex<<"target=0x"<<p.target<<" ";
        if(p.two)std::cout<<"[[StarWarsG.exe+0x"<<p.rva<<"]+0x"<<p.first<<"]+0x"<<p.second;
        else std::cout<<"[StarWarsG.exe+0x"<<p.rva<<"]+0x"<<p.first;
        std::cout<<std::dec<<"\n";
    }
    return 0;
}

