// Decide whether a foreground game's last input is old enough for Anti AFK.
#pragma once
#include <cstdint>

namespace game {
inline bool AfkInputIdle(bool sampled, std::uint32_t now, std::uint32_t last, double delayMs, bool held) {
    // Both Windows timestamps wrap after 49.7 days. A slightly newer input is activity too.
    const std::uint32_t elapsed = now - last;
    return sampled && !held && elapsed < 0x80000000u && elapsed > delayMs;
}
// A controller is in use when a button is down, a trigger is past its threshold or a stick is out of its dead zone
// (XInput's documented values: 30, 7849 left, 8689 right); stick noise inside the dead zone is not activity.
inline bool AfkPadInUse(std::uint16_t buttons, std::uint8_t lt, std::uint8_t rt, std::int16_t lx, std::int16_t ly, std::int16_t rx, std::int16_t ry) {
    auto out = [](int v, int zone) { return v > zone || v < -zone; };
    return buttons || lt > 30 || rt > 30 || out(lx, 7849) || out(ly, 7849) || out(rx, 8689) || out(ry, 8689);
}
}
