// Edition Faker login and outgoing input rules for the verified Bedrock build.
#pragma once
#include "generated_edition_faker_1_26_71_1.hpp"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace nickel::edition {
inline constexpr int kTouch = 2, kEditorIntent = 0;
inline constexpr int kPocketUi = 1, kGuiScale = 0, kMaxViewDistance = 22;
inline constexpr uint32_t kPersistSneakBit = 24; // Protocol 2259, independent of the player's crouch state.
inline constexpr int kScreenPlay = 2;
enum class Interaction : int32_t { Touch = 0, Crosshair = 1 };
inline constexpr Interaction InteractionFor(std::string_view value) {
    return value == "Touch" ? Interaction::Touch : Interaction::Crosshair;
}
// Cardinal directions, up diagonals and down diagonals in protocol 2259.
inline constexpr uint64_t kDigitalDirections = (0x3full << 10) | (3ull << 51);
struct Stick {
    float x, z;
    bool valid() const {
        return std::isfinite(x) && std::isfinite(z) && std::abs(x) <= 2.f && std::abs(z) <= 2.f;
    }
    bool idle() const { return x == 0.f && z == 0.f; }
};
static_assert(sizeof(Stick) == 8);

// Keep the full stick deflection while the game scales walking speed for sneak or item use.
inline Stick TouchStick(Stick move, Stick raw) {
    if (move.idle()) return {};
    return raw.valid() && !raw.idle() ? raw : move;
}

// Immutable strings use the release MSVC small-string layout and outlive every menu frame.
struct ModelString {
    char data[16]{};
    uint64_t size, capacity = 15;
    template<size_t N> constexpr ModelString(const char (&text)[N]) : size(N - 1) {
        static_assert(N <= sizeof(data), "Model must fit inline");
        for (size_t i = 0; i < N; ++i) data[i] = text[i];
    }
};
static_assert(sizeof(ModelString) == 32 && offsetof(ModelString, capacity) == 24);

// Bedrock PlatformType groups several device OS values under a single UI family.
enum class Kind : int { Desktop = 0, Mobile = 1, Console = 2 };
struct Platform {
    const char* name;
    int deviceOs;
    Kind kind;
    ModelString model;
    constexpr bool mobile() const { return kind == Kind::Mobile; }
};
inline constexpr Platform kPlatforms[] = {
    {"Android", 1, Kind::Mobile, "SM-S918B"},
    {"iOS", 2, Kind::Mobile, "iPhone"},
    {"Windows", 8, Kind::Desktop, "Windows"},
    {"Xbox", 13, Kind::Console, "Xbox"},
    {"PlayStation", 11, Kind::Console, "PlayStation"},
    {"Nintendo Switch", 12, Kind::Console, "Nintendo Switch"}
};
inline constexpr auto& kDefaultPlatform = kPlatforms[0];
inline constexpr const Platform& PlatformFor(std::string_view name) {
    for (const auto& platform : kPlatforms)
        if (name == platform.name) return platform;
    return kDefaultPlatform;
}

inline constexpr int ClaimInteger(uint32_t caller, int original, bool enabled, bool touch, bool loginSettings=false,
                                  const Platform& platform=kDefaultPlatform) {
    if (!enabled) return original;
    if (caller == game::edition71::kDeviceOsReturn) return platform.deviceOs;
    if (caller == game::edition71::kPlatformTypeReturn) return static_cast<int>(platform.kind);
    if (touch && (caller == game::edition71::kDefaultInputReturn || caller == game::edition71::kCurrentInputReturn))
        return kTouch;
    if (!platform.mobile()) return original;
    if(caller == game::edition71::kEditorIntentReturn) return kEditorIntent;
    if(caller == game::edition71::kGuiScaleReturn) return kGuiScale;
    if(loginSettings&&caller == game::edition71::kUiProfileReturn) return kPocketUi;
    if(loginSettings&&caller == game::edition71::kMaxViewDistanceReturn) return kMaxViewDistance;
    return original;
}
inline constexpr uint8_t ClaimBoolean(uint32_t caller,uint8_t original,bool enabled,
                                      const Platform& platform=kDefaultPlatform){
    return enabled&&platform.mobile()&&caller==game::edition71::kEditorCapableReturn?uint8_t(0):original;
}
// Apply after rotation and combat subscribers so they cannot overwrite the declared control type.
inline constexpr int PacketInput(int id,int original,bool enabled,bool touch,bool verified){
    return id==0x90&&enabled&&touch&&verified?kTouch:original;
}
inline const void* ClaimModel(uint32_t caller, const void* original, bool enabled,
                              const Platform& platform=kDefaultPlatform) {
    return enabled && caller == game::edition71::kDeviceModelReturn ? &platform.model : original;
}
}
