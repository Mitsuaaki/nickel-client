// Select an existing hotbar sword on a player attack. Never move items between slots. A held mace is kept (its smash
// attack is worth more than any sword), and so is another held weapon that hits at least as hard as the best sword.
#pragma once
#include "use_rules.hpp"

namespace game {
inline void SelectHotbarSword(uintptr_t local,uintptr_t target){
    Context c{};
    if(menuPause||!overlay::GameplayInputAllowed()||!Local(&c)||c.actor!=local||
       !target||target==local||!CombatTargetValid(c,target,true)||ActionCursorBusy(c,local))return;
    const auto bag=ActionContainer(local);
    auto* slot=ActionSelected(local);
    if(!slot||*slot<0||*slot>8||!bag||ActionSize(c,bag)<9)return;
    const int initial=*slot;
    int best=-1,tier=-1;
    float damage=0;
    for(int i=0;i<9;++i){
        const auto stack=ActionStackAt(c,bag,i),item=StackItem(stack);
        if(!item||!PbIsSword(item))continue;
        const float candidate=PbDamage(c,item,stack);
        const int quality=PbTier(item);
        if(PreferSword(candidate,quality,i==initial,damage,tier)){
            best=i;damage=candidate;tier=quality;
        }
    }
    const auto heldStack=ActionStackAt(c,bag,initial),held=StackItem(heldStack);
    if(held&&!PbIsSword(held)&&(ActionNameIs(heldStack,"mace")||PbDamage(c,held,heldStack)>=damage))return;
    if(best>=0&&best!=initial&&*slot==initial&&ActionContainer(local)==bag)*slot=best;
}
}
