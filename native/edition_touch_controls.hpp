// Optional local stick and tap-to-crouch controls, independent of the platform selection.
#pragma once
#include "edition_faker_rules.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nickel::edition {
inline constexpr uint32_t kSmoothStick = 1u, kTapCrouch = 2u;
inline constexpr uint32_t kHeldDirections = 0xfu << 13;
inline constexpr uint64_t kStickTravelMs = 120;
inline constexpr uint64_t kMaxInputGapMs = 250;
inline constexpr float kInitialDeflection = 0.55f;

// Keep attacks on blocks and entities, alternate hands, item use and unknown picks native.
inline constexpr bool airAttack(bool playing, bool local, bool fromAttackInput,
                                uint8_t source, uint8_t hand, int hit) {
    return playing && local && fromAttackInput && source == 4 && hand == 0 && hit == 3;
}

inline float magnitude(Stick v) { return std::sqrt(v.x*v.x + v.z*v.z); }
inline Stick scale(Stick v,float k) { return {v.x*k, v.z*k}; }
inline bool sameStick(Stick a,Stick b) {
    return std::abs(a.x-b.x) < 0.0001f && std::abs(a.z-b.z) < 0.0001f;
}

// Ease between actual key directions. Release immediately, including after a lost focus or a long frame.
struct StickTravel {
    Stick start{},target{},value{};
    uint64_t changedAt=0,lastAt=0;
    Stick update(Stick requested,uint64_t now) {
        if(!requested.valid() || requested.idle()) {
            *this={};
            return {};
        }
        if(now<lastAt || now-lastAt>kMaxInputGapMs) *this={};
        const float length=magnitude(requested);
        if(length>1.f)requested=scale(requested,1.f/length);
        if(!sameStick(target,requested)){
            // A reversal must never take a step in the released direction.
            const float dot=value.x*requested.x + value.z*requested.z;
            start=value.idle() || dot<0.f ? scale(requested,kInitialDeflection) : value;
            target=requested;
            changedAt=now;
        }
        lastAt=now;
        const float t=float(std::min(now-changedAt,kStickTravelMs))/float(kStickTravelMs);
        const float u=t*t*(3.f-2.f*t);
        value=t>=1.f ? target : Stick{start.x+(target.x-start.x)*u,start.z+(target.z-start.z)*u};
        return value;
    }
};

// Track physical edges separately from the two held bits written into MoveInput.
inline constexpr uint32_t kSneakHeld = 1u | (1u<<21);
enum class CrouchChange : uint8_t { None, Hold, Release };
struct TapCrouch {
    bool armed=false,physical=false,latched=false,owned=false;
    CrouchChange sample(bool enabled,bool pressed) {
        if(!enabled){
            const bool release=owned&&!pressed;
            *this={};
            return release ? CrouchChange::Release : CrouchChange::None;
        }
        // Never reinterpret a key held while entering the game as a new tap.
        if(!armed){armed=!pressed;return CrouchChange::None;}
        if(pressed&&!physical)latched=!latched;
        physical=pressed;
        if(pressed){
            // The physical key takes ownership until release.
            owned=false;
            return CrouchChange::None;
        }
        if(latched){owned=true;return CrouchChange::Hold;}
        if(owned){owned=false;return CrouchChange::Release;}
        return CrouchChange::None;
    }
    static uint32_t apply(uint32_t value,CrouchChange change) {
        if(change==CrouchChange::Hold)return value | kSneakHeld;
        if(change==CrouchChange::Release)return value & ~kSneakHeld;
        return value;
    }
};

inline Stick keyboardStick(uint32_t held) {
    const int x=int((held>>15)&1)-int((held>>16)&1);
    const int z=int((held>>13)&1)-int((held>>14)&1);
    const float k=x&&z ? .70710678118f : 1.f;
    return {float(x)*k,float(z)*k};
}

// Preserve the game's own speed multiplier while turning the input vector.
inline Stick steer(Stick current,Stick source,Stick output) {
    if(!current.valid() || current.idle() || !source.valid() || source.idle() || !output.valid()) return current;
    const float ratio=magnitude(current)/magnitude(source);
    if(!std::isfinite(ratio) || ratio>1.001f) return current;
    if(!sameStick(current,scale(source,ratio)))return current;
    return scale(output,ratio);
}

// One time-based sample feeds both the local motion and the outgoing native input fields.
struct StickSample {
    Stick target{},value{};
    uint64_t stamp=0;
    long world=0;
    bool applies(Stick raw,uint64_t now,long scene) const {
        return scene==world && now>=stamp && now-stamp<=100 && !target.idle() &&
               !sameStick(target,value) && sameStick(raw,target);
    }
    bool adjust(Stick& move,Stick& raw,uint64_t now,long scene) const {
        if(move.idle() || !applies(raw,now,scene))return false;
        if(!sameStick(move,value)) {
            const Stick translated=steer(move,target,value);
            if(sameStick(move,translated))return false;
            move=translated;
        }
        raw=value;
        return true;
    }
};
}
