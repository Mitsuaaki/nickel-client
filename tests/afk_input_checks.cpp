// Anti AFK must wait for inactivity even if Windows reports no new input events.
#include "afk_input.hpp"

int main() {
    using game::AfkInputIdle;
    if (AfkInputIdle(true, 40000, 0, 20000, true)) return 1;
    if (AfkInputIdle(false, 40000, 0, 20000, false)) return 2;
    if (AfkInputIdle(true, 40000, 20000, 20000, false)) return 3;
    if (!AfkInputIdle(true, 40001, 20000, 20000, false)) return 4;
    if (AfkInputIdle(true, 40000, 40001, 20000, false)) return 5;
    if (!AfkInputIdle(true, 10001, 0xffffd8f0u, 20000, false)) return 6;
    return 0;
}
