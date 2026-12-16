// Pinned FoC x64 retail offsets; see docs/selection-discovery.md.
// No engine calls, writes or debugger attachment.
struct SelectedObject {
    uintptr_t address{};
    uint32_t id{};
    int32_t owner{};
    Vec position{};
    std::string typeName;
};
struct SelectionRoot {
    uintptr_t mode{}, manager{}, lists{}, playerVector{}, playerEnd{}, playerObject{}, list{}, first{};
    int32_t slot{}, player{}, maxPlayers{};
};
template<class T> bool selectionRead(HANDLE h,uintptr_t p,uintptr_t off,T& out){
    return p>=0x10000 && p<=0x00007fffffffffffULL-off-sizeof(T) && read(h,p+off,out);
}
bool selectionRoot(HANDLE h,uintptr_t base,SelectionRoot& r){
    uintptr_t vt{};
    if(!selectionRead(h,base,0xb15418,r.mode)||
       !selectionRead(h,r.mode,0,vt)||vt!=base+0x8673a0||
       !selectionRead(h,r.mode,0x18,r.manager)||
       !selectionRead(h,r.manager,0,vt)||vt!=base+0x85b9a8||
       !selectionRead(h,r.manager,0x18,r.maxPlayers)||r.maxPlayers<=0||r.maxPlayers>256||
       !selectionRead(h,r.manager,0x1c0,r.lists)||
       !selectionRead(h,base,0xa16fd0,r.playerVector)||
       !selectionRead(h,base,0xa16fd8,r.playerEnd)||
       !selectionRead(h,base,0xa17000,r.slot)||r.slot<0||
       r.playerEnd<r.playerVector||(r.playerEnd-r.playerVector)%8||
       static_cast<uintptr_t>(r.slot)>=(r.playerEnd-r.playerVector)/8||
       !selectionRead(h,r.playerVector,static_cast<uintptr_t>(r.slot)*8,r.playerObject)||
       !selectionRead(h,r.playerObject,0x4c,r.player)||r.player<0||r.player>=r.maxPlayers||
       r.lists<0x10000||r.lists>0x00007fffffffffffULL-0x4800)
        return false;
    r.list=r.lists+static_cast<uintptr_t>(r.player)*0x48;
    return selectionRead(h,r.list,0x10,r.first);
}
bool sameSelectionRoot(const SelectionRoot& a,const SelectionRoot& b){
    return a.mode==b.mode&&a.manager==b.manager&&a.lists==b.lists&&a.playerVector==b.playerVector&&
        a.playerEnd==b.playerEnd&&a.playerObject==b.playerObject&&a.slot==b.slot&&
        a.player==b.player&&a.maxPlayers==b.maxPlayers&&a.list==b.list&&a.first==b.first;
}
std::string selectedTypeName(HANDLE h,uintptr_t object){
    uintptr_t type{}, capacity{}, length{}, chars{};
    if(!selectionRead(h,object,0x298,type)||
       !selectionRead(h,type,0x108,length)||!selectionRead(h,type,0x110,capacity)||
       length==0||length>256||capacity<length||capacity>1048576)return {};
    if(capacity>15){if(!selectionRead(h,type,0xf8,chars))return {};}
    else chars=type+0xf8;
    std::string name;
    for(uintptr_t i=0;i<length;i++){
        char c{};
        if(!selectionRead(h,chars,i,c)||
            !((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'))return {};
        name+=c;
    }
    char end{};
    if(!selectionRead(h,chars,length,end)||end)return {};
    return name;
}
bool readSelection(HANDLE h,uintptr_t base,SelectionRoot& root,std::vector<SelectedObject>& objects){
    objects.clear();
    SelectionRoot start{},finish{};
    if(!selectionRoot(h,base,start))return false;
    const auto sentinel=start.list+8;
    struct Link{uintptr_t node,next,member;};
    std::vector<Link> links;
    std::vector<SelectedObject> result;
    for(auto node=start.first;node!=sentinel;){
        if(links.size()>=512)return false;
        for(const auto& link:links)if(link.node==node)return false;
        Link link{node,0,0};
        if(!selectionRead(h,node,8,link.next)||!selectionRead(h,node,0x18,link.member)||link.member<0x10018)return false;
        SelectedObject o{};
        o.address=link.member-0x18;
        uintptr_t vt{},secondary{};
        if(!selectionRead(h,o.address,0,vt)||vt!=base+0x8661b8||
           !selectionRead(h,o.address,0x18,secondary)||secondary!=base+0x866200||
           !selectionRead(h,o.address,0x50,o.id)||o.id==0x3fffff||
           !selectionRead(h,o.address,0x58,o.owner)||
           !selectionRead(h,o.address,0x78,o.position))return false;
        for(float x:o.position)if(!std::isfinite(x)||std::abs(x)>1000000)return false;
        for(const auto& prior:result)if(prior.address==o.address||prior.id==o.id)return false;
        o.typeName=selectedTypeName(h,o.address);
        links.push_back(link);
        result.push_back(o);
        node=link.next;
    }
    // Recheck structural identity after traversal; do not publish partially read lists.
    for(size_t i=0;i<links.size();++i){
        const auto& link=links[i];
        uintptr_t next{},member{},vt{};
        uint32_t id{};
        if(!selectionRead(h,link.node,8,next)||next!=link.next||
           !selectionRead(h,link.node,0x18,member)||member!=link.member||
           !selectionRead(h,result[i].address,0,vt)||vt!=base+0x8661b8||
           !selectionRead(h,result[i].address,0x50,id)||id!=result[i].id)return false;
    }
    if(!selectionRoot(h,base,finish)||!sameSelectionRoot(start,finish))return false;
    root=start;
    objects=std::move(result);
    return true;
}
// Retail team accessors 0x4052d0 and 0x405300 use TeamData +0x10/+0x18.
inline int rosterIndex(HANDLE process,uintptr_t team,uintptr_t member){
    uintptr_t data{},array{},check{};
    int count{},endCount{};
    if(!selectionRead(process,team,0x110,data)||!selectionRead(process,data,0x10,array)||
       !selectionRead(process,data,0x18,count)||count<1||count>256)return -1;
    for(int i=0;i<count;++i){
        const auto offset=sizeof(uintptr_t)*static_cast<uintptr_t>(i);
        uintptr_t item{};
        if(!selectionRead(process,array,offset,item))return -1;
        if(item==member)return selectionRead(process,team,0x110,check)&&check==data&&
            selectionRead(process,data,0x10,check)&&check==array&&
            selectionRead(process,data,0x18,endCount)&&endCount==count&&
            selectionRead(process,array,offset,check)&&check==member ? i : -1;
    }
    return -1;
}
inline bool containsMember(HANDLE process,uintptr_t team,uintptr_t member){
    return rosterIndex(process,team,member)>=0;
}
bool eligibleSoldier(const SelectionRoot& root,const SelectedObject& o){
    return o.owner==root.player&&o.typeName=="SQUAD_STORMTROOPER";
}
// Only reorder the initial local snapshot. Paired refreshes use locked addresses.
bool prioritizeSoldier(const SelectionRoot& root,std::vector<SelectedObject>& objects,const std::wstring& id){
    for(auto& o:objects){
        if(eligibleSoldier(root,o)&&std::to_wstring(o.id)==id){
            if(&o!=&objects.front())std::swap(objects.front(),o);
            return true;
        }
    }
    return false;
}
struct SoldierTrack {
    uintptr_t address{}, manager{};
    uint32_t id{};
    int32_t player{};
    const SelectedObject* update(const SelectionRoot& root,const std::vector<SelectedObject>& objects){
        // Only a confirmed empty selection rearms acquisition.
        if(objects.empty()){ *this=SoldierTrack{}; return nullptr; }
        for(const auto& o:objects){
            if(!eligibleSoldier(root,o))continue;
            if(!address){
                address=o.address; manager=root.manager; id=o.id; player=root.player;
            }
            if(manager==root.manager&&player==root.player&&address==o.address&&id==o.id)return &o;
        }
        return nullptr;
    }
};
bool soldierTest(){
    SelectionRoot r{};r.manager=123;
    SoldierTrack track{};
    std::vector<SelectedObject> v{{1,40195,0,{},"STORMTROOPER_TEAM"},{2,40185,1,{},"SQUAD_STORMTROOPER"}};
    if(track.update(r,v))return false;
    if(prioritizeSoldier(r,v,L"40185")||prioritizeSoldier(r,v,L"40195"))return false;
    v[1].owner=0;
    if(track.update(r,v)!=&v[1])return false;
    v.insert(v.begin(),SelectedObject{3,40165,0,{},"SQUAD_STORMTROOPER"});
    v[2].position={1002.76f,2628.87f,159.032f};
    if(track.update(r,v)!=&v[2])return false;
    v[2].address=4;
    if(track.update(r,v))return false;
    v.pop_back();
    if(track.update(r,v)||track.update(r,{})||track.update(r,v)!=&v[0])return false;
    // Replay the captured 10 -> 20 -> 0 selection with synthetic addresses.
    SoldierTrack replay{};
    std::vector<SelectedObject> squad;
    for(uint32_t id=40165;id>=40157;--id)
        squad.push_back({0x10000ULL+id,id,0,{},"SQUAD_STORMTROOPER"});
    squad.push_back({0x20000,40175,0,{},"STORMTROOPER_TEAM"});
    squad[0].position={1108.38f,2540.53f,160.134f};
    if(replay.update(r,squad)!=&squad[0])return false;
    squad[0].position={1169.73f,2614.01f,160.125f};
    if(replay.update(r,squad)!=&squad[0])return false;
    squad.insert(squad.begin(),SelectedObject{0x30000,40176,0,{},"STORMTROOPER_TEAM"});
    for(uint32_t id=40166;id<=40174;++id)
        squad.insert(squad.begin(),SelectedObject{0x10000ULL+id,id,0,{},"SQUAD_STORMTROOPER"});
    if(replay.update(r,squad)!=&squad[10])return false;
    squad[10].position={1168.41f,2516.92f,160.599f};
    if(replay.update(r,squad)!=&squad[10]||replay.update(r,{})||replay.address)return false;
    if(prioritizeSoldier(r,squad,L"99999")||!prioritizeSoldier(r,squad,L"40165")||
       squad.front().id!=40165||squad[10].id!=40174)return false;
    std::cout<<"Soldier tracking fixture: ownership, reorder, lost target and reacquisition: OK\n";
    return true;
}
int selectionWatch(HANDLE h,uintptr_t base){
    SoldierTrack track{};
    std::cout<<"Read-only selected-object diagnostic. Select, move and deselect units during the next 20 seconds.\n"<<std::flush;
    unsigned valid=0,nonempty=0;
    for(unsigned i=0;i<40;i++){
        SelectionRoot root{};
        std::vector<SelectedObject> objects;
        if(readSelection(h,base,root,objects)){
            ++valid;
            if(!objects.empty())++nonempty;
            std::cout<<"sample="<<i<<" player="<<root.player<<" count="<<objects.size()<<"\n";
            if(const auto* target=track.update(root,objects)){
                std::cout<<"  trackedSoldier="<<target->id<<" xyz=";
                print(target->position);std::cout<<"\n";
            }else if(track.address)std::cout<<"  trackedSoldier=lost clear selection to rearm\n";
            else std::cout<<"  trackedSoldier=none\n";
            size_t listIndex=0;
            for(const auto& o:objects){
                std::cout<<"  listIndex="<<listIndex++;
                if(o.owner==root.player&&o.typeName=="SQUAD_STORMTROOPER"){
                    uintptr_t parent{};
                    int index=-1;
                    if(selectionRead(h,o.address,0x2b0,parent)){
                        for(const auto& team:objects){
                            if(team.address!=parent||team.owner!=root.player||team.typeName!="STORMTROOPER_TEAM")continue;
                            index=rosterIndex(h,parent,o.address);
                            if(index>=0)std::cout<<" team="<<team.id<<" rosterIndex="<<index;
                            break;
                        }
                    }
                    if(index<0)std::cout<<" rosterIndex=unavailable";
                }
                std::cout<<" id="<<o.id<<" ownerRaw="<<o.owner<<" typeCandidate="<<(o.typeName.empty()?"unknown":o.typeName)<<" position=";
                print(o.position);std::cout<<"\n";
            }
        }else std::cout<<"sample="<<i<<" selection unavailable or changed during read\n";
        std::cout<<std::flush;
        Sleep(500);
    }
    std::cout<<"Selection valid="<<valid<<"/40 nonempty="<<nonempty<<"\n";
    return valid?0:3;
}
bool selectionTest(){
    if(!soldierTest())return false;
    alignas(8) static unsigned char arena[0xb20000]{};
    const auto base=reinterpret_cast<uintptr_t>(arena);
    const auto mode=base+0x1000,manager=base+0x2000,players=base+0x3000,player=base+0x4000;
    const auto lists=base+0x5000,list=lists+0x48,sentinel=list+8,node=base+0x6000,node2=base+0x6100;
    const auto obj=base+0x7000,obj2=base+0x8000,type=base+0x9000;
    auto put=[](uintptr_t p,auto value){std::memcpy(reinterpret_cast<void*>(p),&value,sizeof(value));};
    put(base+0xb15418,mode);put(mode,base+0x8673a0);put(mode+0x18,manager);
    put(manager,base+0x85b9a8);put(manager+0x18,int32_t(2));put(manager+0x1c0,lists);
    put(base+0xa16fd0,players);put(base+0xa16fd8,players+16);put(base+0xa17000,int32_t(0));
    put(players,player);put(player+0x4c,int32_t(1));
    put(list+0x10,sentinel);
    SelectionRoot root{};std::vector<SelectedObject> objects;auto h=GetCurrentProcess();
    if(!readSelection(h,base,root,objects)||!objects.empty()||root.player!=1)return false;
    put(list+0x10,node);put(node+8,node2);put(node+0x18,obj+0x18);
    put(node2+8,sentinel);put(node2+0x18,obj2+0x18);
    for(auto o:{obj,obj2}){
        put(o,base+0x8661b8);put(o+0x18,base+0x866200);put(o+0x50,uint32_t(o==obj?42:43));
        put(o+0x58,int32_t(1));put(o+0x78,Vec{100,200,30});put(o+0x298,type);
    }
    put(type+0x108,uintptr_t(5));put(type+0x110,uintptr_t(15));std::memcpy(reinterpret_cast<void*>(type+0xf8),"UNIT1",6);
    if(!readSelection(h,base,root,objects)||objects.size()!=2||objects[0].id!=42||objects[0].typeName!="UNIT1")return false;
    put(obj+0x78,Vec{150,200,30});
    if(!readSelection(h,base,root,objects)||objects[0].position[0]!=150)return false;
    put(node2+8,node);
    if(readSelection(h,base,root,objects)||!objects.empty())return false;
    put(node2+8,sentinel);put(obj2,uintptr_t(0));
    if(readSelection(h,base,root,objects))return false;
    put(list+0x10,sentinel);
    if(!readSelection(h,base,root,objects)||!objects.empty())return false;
    put(player+0x4c,int32_t(2));
    if(readSelection(h,base,root,objects))return false;
    std::cout<<"Selection fixture: empty, multi-select, movement, deselect, cycle and invalid identity: OK\n";
    return true;
}
