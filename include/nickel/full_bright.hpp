// Full Bright settings and the reference curve for the desktop pixel shader.
#pragma once
#include <algorithm>
#include <cmath>
#include <string_view>

namespace nickel::lighting {
inline constexpr float gain = 6.5f;
inline constexpr float cutoff = .76f;

struct Plan {
    float game = 0;
    float shadows = 0;
};

// A missing mode keeps existing profiles on the combined path.
inline Plan plan(bool enabled, std::string_view mode, float percent) {
    if (!enabled || !std::isfinite(percent) || percent <= 0) return {};
    const float amount = std::min(percent, 100.f) * .01f;
    return {mode != "Shadows only" ? amount : 0.f,
            mode != "Game light" ? amount : 0.f};
}

// Keep any stronger night vision supplied by the game.
inline bool needsLight(float amount, bool active, float current) {
    return amount > 0 && (!active || !std::isfinite(current) || current < amount);
}

// Scale RGB together to preserve hue. The gain and its slope reach zero at the cutoff.
inline float shadowScale(float peak, float amount) {
    const float x = std::clamp(peak / cutoff, 0.f, 1.f);
    return 1.f + amount * gain * (1.f - x) * (1.f - x) / (1.f + gain * x);
}
} // namespace nickel::lighting
