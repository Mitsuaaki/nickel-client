// Remember only directions physically held across the inventory-to-game transition. A direction the game sees held by
// itself leaves the handoff; the others stay until their key is released.
#pragma once
#include <cstdint>

namespace game {
struct InventoryHandoff {
    uintptr_t owner=0;
    unsigned directions=0;
    void capture(uintptr_t actor,unsigned keys){owner=actor;directions=keys;}
    unsigned resume(uintptr_t actor,bool hud,bool focused,unsigned held,unsigned native){
        if(!hud||!focused||actor!=owner)directions=0;
        directions&=held&~native;
        return directions?directions|(native&held):0;
    }
};
}
