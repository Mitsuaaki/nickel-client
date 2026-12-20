// Rules for optional item delays, held actions and hotbar selection.
#pragma once
#include <cmath>
#include <cstdint>
#include <string_view>

namespace game {
inline bool PreserveUse(std::string_view item,bool food,bool preserveFood,bool preserveDraw){
    if(item.substr(0,10)=="minecraft:")item.remove_prefix(10);
    if(preserveDraw&&(item=="bow"||item=="crossbow"||item=="trident"||item=="shield"))return true;
    return preserveFood&&(food||item=="potion"||item=="milk_bucket"||item=="honey_bottle"||
        item=="golden_apple"||item=="enchanted_golden_apple"||item=="golden_head"||item=="appleenchanted");
}
// A changed native deadline marks a new cooldown. Do not restart a timer on each query.
struct UseTimer {
    uintptr_t owner=0;
    uint64_t deadline=0,start=0;
    bool ready(uintptr_t actor,uint64_t native,uint64_t now,unsigned delay){
        if(actor!=owner||native!=deadline||now<start){
            owner=actor;deadline=native;start=now;
        }
        return native&&now-start>=delay;
    }
};
inline bool PreferSword(float damage,int tier,bool selected,float bestDamage,int bestTier){
    return std::isfinite(damage)&&damage>0&&
        (damage>bestDamage||(damage==bestDamage&&(tier>bestTier||(tier==bestTier&&selected))));
}
inline bool UsableFlight(float speed,float gravity,float drag,float angle,int samples){
    return samples>0&&std::isfinite(speed)&&speed>0&&speed<=20&&
        std::isfinite(gravity)&&gravity>=0&&gravity<=1&&std::isfinite(drag)&&drag>0&&drag<=1&&
        std::isfinite(angle)&&std::abs(angle)<=90;
}
}
