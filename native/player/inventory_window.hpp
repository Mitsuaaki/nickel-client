// Track the identity of the open storage window and refuse named menu containers.
#pragma once
#include "inventory_nbt.hpp"

namespace game {
namespace ivwindow {
namespace api = nickel::tweaks::nbt;

struct Memory {
    template <class T>
    bool read(uint64_t at, T* value) const {
        return at && Read(at, value);
    }

    bool bytes(uint64_t at, void* out, size_t count) const {
        return at && count <= 262144 && ReadBytes(at, static_cast<uint8_t*>(out), int(count));
    }
};

struct ChestTitle {
    std::array<int32_t, 3> pos{};
    uint64_t time = 0;
    std::string label;
};

struct Window {
    uint64_t openedAt = 0, serial = 0;
    bool open = false;
    uint8_t id = 0;
    int8_t type = -1;
    std::array<int32_t, 3> pos{};
    std::string title;
};

struct State {
    std::mutex guard;
    uint64_t session = 0, windowSerial = 0;
    Window window;
    std::deque<ChestTitle> titles;
};

inline State& state() {
    static State instance;
    return instance;
}

// Only pair a chest title with the matching open window. No block contents or coordinates are exported.
inline void observeTitle(uintptr_t packet, uint64_t now) {
    ChestTitle entry;
    entry.time = now;
    char label[513]{};
    if (!NbtString(packet + 0x40, "CustomName", label, sizeof(label)) || !label[0] || !api::validText(label)
        || !ReadBytes(packet + 0x30, reinterpret_cast<uint8_t*>(entry.pos.data()), 12)) {
        return;
    }
    entry.label = label;
    auto& s = state();
    std::lock_guard<std::mutex> lock(s.guard);
    if (s.window.open && s.window.pos == entry.pos) {
        s.window.title = entry.label;
    }
    if (s.titles.size() >= 8) {
        s.titles.pop_front();
    }
    s.titles.push_back(std::move(entry));
}

} // namespace ivwindow

inline void IvResetWindow() {
    auto& s = ivwindow::state();
    std::lock_guard<std::mutex> lock(s.guard);
    s.window = {};
    s.titles.clear();
    ++s.session;
}

inline void IvWindowEvent(uintptr_t packet) {
    using namespace ivwindow;
    const auto id = PacketIdOf(packet);
    if (id == 5 || id == 11 || id == 61) {
        IvResetWindow();
        return;
    }
    if (id == 47) {
        uint8_t window{};
        if (!Read(packet + 0x30, &window)) {
            return;
        }
        auto& current = ivwindow::state();
        std::lock_guard<std::mutex> lock(current.guard);
        if (current.window.open && current.window.id == window) {
            current.window = {};
        }
        return;
    }
    if (id != 46 && id != 0x38) {
        return;
    }
    const auto now = GetTickCount64();
    if (id == 0x38) {
        observeTitle(packet, now);
        return;
    }
    auto& s = ivwindow::state();
    Window win;
    if (!Read(packet + 0x30, &win.id) || !Read(packet + 0x31, &win.type) || win.type < 0
        || !ReadBytes(packet + 0x34, reinterpret_cast<uint8_t*>(win.pos.data()), 12)) {
        return;
    }
    win.open = true;
    win.openedAt = now;
    std::lock_guard<std::mutex> lock(s.guard);
    win.serial = ++s.windowSerial;
    for (auto it = s.titles.rbegin(); it != s.titles.rend(); ++it) {
        if (now >= it->time && now - it->time <= 8000 && it->pos == win.pos) {
            win.title = it->label;
            break;
        }
    }
    s.window = std::move(win);
}

inline void IvReceive(uintptr_t packet) {
    GuardVoid("Inventory Tweaks: window", &InvTweaks().fault, IvWindowEvent, packet);
}

inline bool IvForeground() {
    DWORD process = 0;
    return GetWindowThreadProcessId(GetForegroundWindow(), &process) != 0 && process == GetCurrentProcessId();
}
} // namespace game
