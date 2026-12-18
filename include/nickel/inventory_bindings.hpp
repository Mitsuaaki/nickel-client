// Inventory shortcuts are matched against one exact chord at the time of the press.
#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace nickel::tweaks {
enum class Gesture : uint8_t {
    Sweep,
    Matching,
    Drop,
    One,
    Stack,
    Lock,
    Box,
    Sort,
    Deposit,
    Restock,
    Hand,
    Bar1,
    Bar2,
    Bar3,
    Bar4,
    Bar5,
    Bar6,
    Bar7,
    Bar8,
    Bar9,
    Count
};
inline constexpr unsigned Shift = 256, Ctrl = 512, Alt = 1024, Wheel = 255, Left = 1, Middle = 4;
inline constexpr size_t gestureCount = size_t(Gesture::Count);
using Bindings = std::array<unsigned, gestureCount>;
inline constexpr Bindings defaults{Shift | Left,
                                   Ctrl | Shift | Left,
                                   Ctrl | Shift | 'Q',
                                   Shift | Wheel,
                                   Ctrl | Wheel,
                                   Alt | Left,
                                   Alt | Shift | Left,
                                   Middle,
                                   'G',
                                   'R',
                                   'F',
                                   '1',
                                   '2',
                                   '3',
                                   '4',
                                   '5',
                                   '6',
                                   '7',
                                   '8',
                                   '9'};
inline constexpr std::array<const char*, gestureCount> bindingIds{
        "bind_sweep", "bind_all",     "bind_drop",    "bind_one",  "bind_stack", "bind_lock", "bind_box",
        "bind_sort",  "bind_deposit", "bind_restock", "bind_hand", "bind_1",     "bind_2",    "bind_3",
        "bind_4",     "bind_5",       "bind_6",       "bind_7",    "bind_8",     "bind_9"};

inline constexpr size_t bindingIndex(std::string_view id) {
    for (size_t i = 0; i < gestureCount; ++i) {
        if (id == bindingIds[i]) {
            return i;
        }
    }
    return gestureCount;
}

inline bool validChord(Gesture g, unsigned chord) {
    const unsigned key = chord & 255, mods = chord & ~255u;
    if (!key || chord > 2047 || key == 27 || key == 16 || key == 17 || key == 18 || key == 91 || key == 92
        || (key >= 160 && key <= 165) || (key == 115 && (mods & Alt))) {
        return false;
    }
    if (g == Gesture::One || g == Gesture::Stack) {
        return key == Wheel && mods;
    }
    if (key == Wheel) {
        return false;
    }
    if (g == Gesture::Sweep || g == Gesture::Box) {
        return mods && (key == Left || key == 2 || key == Middle);
    }
    if (g == Gesture::Drop) {
        return mods && key > 6;
    }
    if (key == Left || key == 2) {
        return mods != 0;
    }
    return key == Middle || key > 6;
}

inline Gesture resolveGesture(const Bindings& bindings, unsigned chord, bool chest, bool pack) {
    if (!chord) {
        return Gesture::Count;
    }
    for (size_t i = 0; i < bindings.size(); ++i) {
        const auto g = Gesture(i);
        if (chord != bindings[i] || !validChord(g, chord)) {
            continue;
        }
        if (!chest
            && (g == Gesture::Sweep || g == Gesture::Matching || g == Gesture::One || g == Gesture::Stack
                || g == Gesture::Deposit || g == Gesture::Restock || g == Gesture::Box)) {
            continue;
        }
        if (!pack && !chest) {
            continue;
        }
        return g;
    }
    return Gesture::Count;
}

inline int pacedDelay(int base, int64_t ping, bool adaptive) {
    if (!adaptive || ping <= 0) {
        return base;
    }
    const int wait = ping > 500 ? 250 : int((ping + 1) / 2);
    return wait > base ? wait : base;
}
} // namespace nickel::tweaks
