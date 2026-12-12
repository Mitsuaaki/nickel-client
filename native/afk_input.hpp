// Decide whether a foreground game's last input is old enough for Anti AFK.
#pragma once
#include <cstdint>

namespace game {
inline bool AfkInputIdle(bool sampled, std::uint32_t now, std::uint32_t last, double delayMs, bool held) {
    // Both Windows timestamps wrap after 49.7 days. A slightly newer input is activity too.
    const std::uint32_t elapsed = now - last;
    return sampled && !held && elapsed < 0x80000000u && elapsed > delayMs;
}
}
