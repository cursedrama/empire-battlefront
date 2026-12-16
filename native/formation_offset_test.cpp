#include "formation_offset.hpp"
#include <iostream>
#include <limits>
#include <cstdlib>
using namespace formation;
void check(bool ok,const char* name){
    if(!ok){std::cerr<<"FAIL "<<name<<"\n";std::exit(1);}
}
Sample soldier(){return {{40165,40175,100,1},{12,-12}};}
int main(){
    unsigned scenarios=0;
    {
        auto s=soldier();OffsetLease lease;
        const auto sibling=soldier();
        const XY center{100,200};
        check(lease.update(s,{},true,true,true)==Result::idle,"idle");
        for(int i=0;i<100;++i)
            check(lease.update(s,{12,0},true,true,true)==Result::applied&&s.base==XY{24,-12},"bounded hold");
        check(lease.update(s,{-12,0},true,true,true)==Result::applied&&s.base==XY{0,-12},"reverse input");
        check(lease.update(s,{},true,true,true)==Result::restored&&s.base==soldier().base,"key release");
        check(sibling.base==soldier().base&&center==XY{100,200},"unrelated state");
        ++scenarios;
    }
    // Each cancellation must restore only the matching, still-owned slot.
    for(int reason=0;reason<4;++reason){
        auto s=soldier();OffsetLease lease;
        lease.update(s,{0,12},true,true,true);
        auto result=reason==3?lease.release(s):lease.update(s,{0,12},reason!=0,reason!=1,reason!=2);
        check(result==Result::restored&&s.base==soldier().base&&!lease.active(),"cancellation");
        check(lease.release(s)==Result::idle,"release twice");++scenarios;
    }
    for(int releaseOnly=0;releaseOnly<2;++releaseOnly)
    for(int change=0;change<8;++change){
        auto s=soldier();OffsetLease lease;
        lease.update(s,{12,0},true,true,true);
        switch(change){
        case 0: ++s.identity.member;break;
        case 1: ++s.identity.team;break;
        case 2: ++s.identity.locomotor;break;
        case 3: ++s.identity.generation;break; // same addresses, new assignment
        case 4: s.alive=false;break;
        case 5: s.membership=false;break;
        case 6: s.base={9,9};break; // engine overwrote our slot
        case 7: ++s.identity.generation;s.base={24,-12};break; // ABA value
        }
        const auto before=s.base;
        const auto result=releaseOnly?lease.release(s):lease.update(s,{0,12},true,true,true);
        check(result==Result::abandoned&&s.base==before,"stale update or release");
        check(lease.release(s)==Result::idle&&s.base==before,"stale restoration");++scenarios;
    }
    {
        auto s=soldier();OffsetLease lease;s.alive=false;
        check(lease.update(s,{12,0},true,true,true)==Result::rejected&&!lease.active(),"dead acquisition");
        s.alive=true;s.identity.generation=0;
        check(lease.update(s,{12,0},true,true,true)==Result::rejected&&!lease.active(),"unknown assignment");
        ++scenarios;
    }
    for(XY invalid:{XY{13,0},XY{12,12},XY{std::numeric_limits<float>::quiet_NaN(),0},
                    XY{0,std::numeric_limits<float>::infinity()}}){
        auto s=soldier();OffsetLease lease;
        lease.update(s,{12,0},true,true,true);
        check(lease.update(s,invalid,true,true,true)==Result::rejected&&s.base==soldier().base&&!lease.active(),"invalid proposal restores");
        ++scenarios;
    }
    std::cout<<"Formation offset fixture: "<<scenarios<<" scenarios passed; no live writes\n";
}
