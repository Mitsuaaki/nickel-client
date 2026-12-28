// Input and practice rules shared by the game callbacks and offline checks.
#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>

namespace nickel::practice {
inline int BowExtra(int duration,int remaining,int speed) {
    if(duration<=0 || duration>=20 || remaining<=1 || speed<=1) return 0;
    int extra=speed-1;
    if(extra>20-duration) extra=20-duration;
    return extra>=remaining ? remaining-1 : extra;
}

inline bool Equip(bool equipped,bool busy,int slot,int count) {
    return !equipped && !busy && slot>=0 && count>0;
}

// Local equipment observations cannot prove server acceptance. Never replay a keypress.
struct EquipObservation {
    enum class Result { Idle, Waiting, Stable, Reverted, Timeout };
    uintptr_t owner = 0;
    uint64_t started = 0, firstSeen = 0;
    void Begin(uintptr_t actor, uint64_t now) { owner=actor; started=now; firstSeen=0; }
    Result Poll(uintptr_t actor, uint64_t now, bool held) {
        if (!owner || owner!=actor) { owner=0; return Result::Idle; }
        if (held && !firstSeen) firstSeen=now;
        if (held && now-firstSeen>=400) { owner=0; return Result::Stable; }
        if (now-started<1100) return Result::Waiting;
        owner=0;
        return firstSeen && !held ? Result::Reverted : Result::Timeout;
    }
};

inline float Turn(float error,float speed,float responseMs,float dt) {
    if(!(dt>0 && speed>0 && responseMs>0)) return 0;
    if(dt>.05f) dt=.05f;
    const float step=error*(1.f-std::exp(-1000.f*dt/responseMs));
    const float limit=360.f*speed*dt;
    return std::fabs(step)>limit?std::copysign(limit,step):step;
}

// Only consecutive time on a single target counts toward a placement.
struct Dwell {
    uint64_t id=0,since=0;
    bool Ready(uint64_t next,uint64_t now,unsigned delay) {
        if(id!=next){id=next;since=now;}
        return id!=0&&now-since>=delay;
    }
};

// Recover a complete press/release pair only if GameInput missed the press.
// One pending pulse per button. Motion, held buttons and wheel are never queued.
// The game reads several mouse streams (one per device) and counts a press on each: the pulse goes to the streams that
// have carried a real press of this button, for `kPulse` ms, one frame. A press made during a pulse is part of it.
struct Button {
    static constexpr uint64_t kPulse=20;
    bool down=false,seen=false,held=false,pending=false;
    uint64_t pressed=0,lastSample=0,pulse=0;   // pulse: end of the one being shown
    void Edge(bool push,uint64_t now,unsigned window) {
        if(push==down)return;
        down=push;
        if(push) {
            pressed=now;
            seen=held || now<pulse || (lastSample && now-lastSample<=window);
            pending=false;
        } else pending=!seen && now-pressed<=window;
    }
    bool Read(bool physical,uint64_t now,unsigned window) {
        held=physical;
        if(physical){seen=true;pending=false;lastSample=now;return true;}
        if(now<pulse)return true;
        if(!pending)return false;
        pending=false;
        if(now-pressed>window)return false;
        pulse=now+kPulse;
        return true;
    }
};

struct MouseBuffer {
    std::mutex guard;
    std::atomic<unsigned> window{0};
    std::atomic<bool> raw{false};   // the window receives raw mouse input
    Button buttons[2];
    void Reset() {
        std::lock_guard<std::mutex> lock(guard);
        for(auto& b:buttons)b={};
    }
    void Configure(unsigned ms) {
        if(window.exchange(ms)!=ms)Reset();
    }
    void Feed(unsigned edges,uint64_t now) {
        std::lock_guard<std::mutex> lock(guard);
        const unsigned ms=window.load();
        if(!ms)return;
        for(int i=0;i<4;i++)if(edges&(1u<<i))buttons[i/2].Edge((i&1)==0,now,ms);
    }
    // `carried`: buttons this stream has shown pressed, kept by the caller for each stream.
    unsigned Sample(unsigned raw,uint64_t now,unsigned& carried) {
        std::lock_guard<std::mutex> lock(guard);
        carried|=raw&3;
        const unsigned ms=window.load();
        if(ms)for(int i=0;i<2;i++)if((carried&(1u<<i))&&buttons[i].Read((raw&(1u<<i))!=0,now,ms))raw|=1u<<i;
        return raw;
    }
};
inline MouseBuffer& Input(){static auto* buffer=new MouseBuffer;return *buffer;}
}
