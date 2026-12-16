#pragma once
#include <array>
#include <cmath>
#include <cstdint>

// Simulation-only policy. No process access and no live observer integration.
// A future adapter must supply an authoritative assignment generation and run
// validation plus mutation atomically on the owning simulation thread.
namespace formation {
using XY=std::array<float,2>;
struct Identity {
    uint64_t member{},team{},locomotor{},generation{};
    bool operator==(const Identity& b)const{
        return member==b.member&&team==b.team&&locomotor==b.locomotor&&generation==b.generation;
    }
};
struct Sample {
    Identity identity;
    XY base;
    bool alive=true,membership=true;
};
enum class Result { idle, applied, restored, abandoned, rejected };
class OffsetLease {
    Identity identity_{};
    XY original_{},written_{};
    bool active_=false;
    static bool finite(XY p){return std::isfinite(p[0])&&std::isfinite(p[1]);}
    bool owns(const Sample& s)const{
        return s.alive&&s.membership&&s.identity==identity_&&s.base==written_;
    }
public:
    bool active()const{return active_;}
    // Caller supplies a fresh validated snapshot in the same serialized update.
    // Returning a value models a field mutation, never a team movement order.
    Result release(Sample& s){
        if(!active_)return Result::idle;
        active_=false;
        if(!owns(s))return Result::abandoned;
        s.base=original_;
        return Result::restored;
    }
    Result update(Sample& s,XY delta,bool focused,bool selected,bool connected){
        if(!focused||!selected||!connected)return release(s);
        if(active_&&!owns(s)){
            active_=false;
            return Result::abandoned;
        }
        // Reject the entire proposal, including NaN, rather than retaining motion.
        if(!finite(delta)||std::hypot(delta[0],delta[1])>12.001f){
            release(s);
            return Result::rejected;
        }
        if(delta==XY{})return release(s);
        if(!active_){
            if(!s.alive||!s.membership||!s.identity.member||!s.identity.team||
               !s.identity.locomotor||!s.identity.generation||!finite(s.base))return Result::rejected;
            identity_=s.identity;
            original_=written_=s.base;
            active_=true;
        }
        // Delta is measured from the assigned base, never accumulated from lag.
        written_={original_[0]+delta[0],original_[1]+delta[1]};
        if(!finite(written_)){active_=false;return Result::rejected;}
        s.base=written_;
        return Result::applied;
    }
};
}
