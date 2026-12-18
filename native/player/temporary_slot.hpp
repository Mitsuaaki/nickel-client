// Keep a temporary hotbar selection scoped to one action. Each callback runs synchronously.
#pragma once
#include "transient_state.hpp"
namespace game {
template<class Select, class Use, class Restore>
bool WithBlockSlot(int original,int slot,bool back,Select select,Use use,Restore restore) {
 if(original<0||original>8||slot<0||slot>8)return false;
 if(original==slot)return use();
 bool committed=false;
 nickel::RestoreScope guard([&]{if(back||!committed)restore();});
 if(!select())return false;
 committed=use();
 return committed;
}
}
