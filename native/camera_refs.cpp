// Offline read-only candidate reference discovery; results are hypotheses until restart verification.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cwchar>
#include <iostream>
#include <string>
#include <vector>
#include <unordered_map>
constexpr uintptr_t MaxOffset=0x2000;
constexpr size_t Budget=768ull*1024*1024,Chunk=1024*1024,RefCap=32768,PathCap=50000,MaxDepth=5;
struct Handle{HANDLE h;~Handle(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);}};
struct Ref{uintptr_t slot,target,cost;size_t depth;std::array<uintptr_t,MaxDepth> offsets{},visited{};};
struct Path{Ref ref;uintptr_t rva;};
bool nearBelow(uintptr_t p,uintptr_t target){return p!=0&&p<=target&&target-p<=MaxOffset;}
Ref extend(const Ref& r,uintptr_t slot,uintptr_t value){
    Ref q=r; q.slot=slot;q.offsets[q.depth]=r.slot-value;q.visited[q.depth]=slot;q.cost+=r.slot-value;++q.depth;return q;
}
bool verify(HANDLE process,const Ref&r){
    uintptr_t p=r.slot;
    for(size_t i=r.depth;i>0;i--){uintptr_t value=0;SIZE_T got=0;
        if(!ReadProcessMemory(process,reinterpret_cast<LPCVOID>(p),&value,sizeof(value),&got)||got!=sizeof(value)||!value||value>UINTPTR_MAX-r.offsets[i-1])return false;
        p=value+r.offsets[i-1];
    }
    return p==r.target;
}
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
        if(!nearBelow(0x1000,0x1100)||nearBelow(0x1000,0x4001)||nearBelow(0x2000,0x1000))return 1;
        Ref leaf{};leaf.slot=leaf.target=0x1100;auto a=extend(leaf,0x4000,0x1000),b=extend(a,0x6000,0x3f00);
        if(b.depth!=2||b.offsets[0]!=0x100||b.offsets[1]!=0x100||b.target!=0x1100||b.cost!=0x200)return 1;
        std::cout<<"multilevel pointer path construction self-test: OK\n";return 0;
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
    std::vector<Ref> refs;
    for(auto target:targets){Ref r{};r.slot=r.target=target;refs.push_back(r);}
    SYSTEM_INFO info{};GetSystemInfo(&info);
    uintptr_t endAddress=reinterpret_cast<uintptr_t>(info.lpMaximumApplicationAddress);
    std::vector<Path> paths;size_t dropped=0;
    for(size_t depth=1;depth<=MaxDepth&&!refs.empty();depth++){
        std::sort(refs.begin(),refs.end(),[](const Ref&a,const Ref&b){return a.slot<b.slot;});
        auto matches=[&](uintptr_t slot,uintptr_t value,auto emit){
            if(!value||value>endAddress-MaxOffset||value>refs.back().slot||value+MaxOffset<refs.front().slot)return;
            auto it=std::lower_bound(refs.begin(),refs.end(),value,[](const Ref&r,uintptr_t v){return r.slot<v;});
            for(;it!=refs.end()&&it->slot<=value+MaxOffset;++it){
                if(it->slot==slot||it->target==slot||std::find(it->visited.begin(),it->visited.begin()+it->depth,slot)!=it->visited.begin()+it->depth)continue;
                emit(extend(*it,slot,value));
            }
        };
        scan(hp.h,modBase,modEnd,module.modBaseSize,true,[&](uintptr_t slot,uintptr_t value){
            matches(slot,value,[&](const Ref&r){if(verify(hp.h,r)){if(paths.size()<PathCap)paths.push_back({r,slot-modBase});else dropped++;}});
        });
        std::cout<<"Depth "<<depth<<": verified current-session module roots="<<paths.size()<<"\n"<<std::flush;
        if(!paths.empty()||depth==MaxDepth)break;
        std::unordered_map<uintptr_t,Ref> next;size_t omitted=0;
        size_t bytes=scan(hp.h,reinterpret_cast<uintptr_t>(info.lpMinimumApplicationAddress),endAddress,Budget,false,[&](uintptr_t slot,uintptr_t value){
            if(slot>=modBase&&slot<modEnd)return;
            matches(slot,value,[&](const Ref&r){
                auto it=next.find(slot);
                if(it!=next.end()){if(r.cost<it->second.cost)it->second=r;return;}
                if(next.size()<RefCap)next.emplace(slot,r);else omitted++;
            });
        });
        refs.clear();refs.reserve(next.size());for(const auto&pair:next)refs.push_back(pair.second);
        std::cout<<"  Coverage: "<<bytes/(1024*1024)<<" MiB; frontier="<<refs.size()<<", omitted="<<omitted<<"\n"<<std::flush;
    }
    std::sort(paths.begin(),paths.end(),[](const Path&a,const Path&b){
        if(a.ref.depth!=b.ref.depth)return a.ref.depth<b.ref.depth;
        if(a.ref.cost!=b.ref.cost)return a.ref.cost<b.ref.cost;
        return a.rva<b.rva;
    });
    std::cout<<"Module-rooted paths: "<<paths.size()<<", omitted="<<dropped<<" (not restart-verified). Showing up to 40.\n";
    for(size_t i=0;i<std::min<size_t>(40,paths.size());i++){
        const auto&p=paths[i];std::cout<<std::hex<<"target=0x"<<p.ref.target<<" ";
        for(size_t j=0;j<p.ref.depth;j++)std::cout<<"[";
        std::cout<<"StarWarsG.exe+0x"<<p.rva;
        for(size_t j=p.ref.depth;j>0;j--)std::cout<<"]+0x"<<p.ref.offsets[j-1];
        std::cout<<std::dec<<"\n";
    }
    return 0;
}

