// Camera commands are consumed on the thread that owns the engine camera.
// This module has no process attachment, memory patching or game addresses.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <optional>
#include <thread>

namespace eb {
struct CameraCommand {
    uint64_t seq;
    std::array<float,3> focus;
    float relativeRotationDegrees;
    float zoom;
};
inline bool valid(const CameraCommand& c) {
    for(float x:c.focus)if(!std::isfinite(x)||std::abs(x)>100000.f)return false;
    return std::isfinite(c.relativeRotationDegrees)&&std::abs(c.relativeRotationDegrees)<=180.f &&
        std::isfinite(c.zoom)&&c.zoom>=0.f&&c.zoom<=1.f;
}
struct CameraFunctions {
    void* context;
    void (*point)(void*, const float*);
    void (*rotateRelative)(void*, float);
    void (*zoom)(void*, float, bool);
};
// The host calls tick from a confirmed camera-update thread. Network/UI
// producers submit requests only; they never receive engine function pointers.
class CameraDispatch {
    std::mutex mutex_;
    std::thread::id owner_;
    bool enabled_=false;
    uint64_t last_=0;
    std::optional<CameraCommand> pending_;
public:
    explicit CameraDispatch(std::thread::id owner):owner_(owner){}
    void enable(bool enabled) {
        std::lock_guard<std::mutex> lock(mutex_);
        enabled_=enabled;
        if(!enabled)pending_.reset();
    }
    bool submit(const CameraCommand& c) {
        std::lock_guard<std::mutex> lock(mutex_);
        if(!enabled_||!valid(c)||c.seq<=last_||pending_)return false;
        pending_=c;last_=c.seq;return true;
    }
    // Execute one command at most. The verified game-mode check belongs to
    // the host callback and is repeated on every tick.
    bool tick(bool landMode, const CameraFunctions& api) {
        if(std::this_thread::get_id()!=owner_)return false;
        std::lock_guard<std::mutex> lock(mutex_);
        if(!landMode){enabled_=false;pending_.reset();return false;}
        if(!enabled_||!pending_||!api.context||!api.point||!api.rotateRelative||!api.zoom)return false;
        const auto c=*pending_;pending_.reset();
        api.point(api.context,c.focus.data());
        api.rotateRelative(api.context,c.relativeRotationDegrees);
        api.zoom(api.context,c.zoom,false);
        return true;
    }
};
}
