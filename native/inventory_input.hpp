// Route presses only on the last verified inventory grid. Keep short taps between rendered frames.
#pragma once
#include <Windows.h>
#include "../include/nickel/inventory_tweaks.hpp"
#include <mutex>
#include <atomic>

namespace nickel::tweaks {
struct Press {
    Gesture action = Gesture::Count;
    unsigned chord = 0;
    Slot slot{};
    int direction = 0;
    uint64_t stamp = 0;
    bool release = false;
    bool motion = false;
};

struct Capture {
    std::mutex guard;
    std::atomic<uint64_t> deadline{0};
    Bindings binds{};
    Layout grid{};
    float w{}, h{};
    std::array<bool, 256> owned{}, previous{};
    std::array<unsigned, 256> active{};
    std::array<uint64_t, 256> taken{};   // time of the last press queued for each key
    unsigned stroke = 0;
    Slot lastPoint{};
    uint64_t motionAt = 0;
    std::vector<Press> presses;
    int wheel = 0;
    unsigned wheelCode = 0;
    Slot wheelSlot{};

    static bool down(int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; }

    static unsigned mods() {
        return (down(VK_SHIFT) ? Shift : 0u) | (down(VK_CONTROL) ? Ctrl : 0u) | (down(VK_MENU) ? Alt : 0u);
    }

    // One physical press reaches GameInput, the messages and the key state at slightly different times.
    static constexpr uint64_t samePress = 50;

    bool justTaken(unsigned key, uint64_t now) const {
        return taken[key] && now >= taken[key] && now - taken[key] < samePress;
    }

    static bool held(unsigned chord) {
        return (chord & 255) != Wheel && down(chord & 255) && mods() == (chord & ~255u);
    }

    void clear() {
        std::lock_guard<std::mutex> l(guard);
        deadline = 0;
        presses.clear();
        owned = {};
        wheel = 0;
        wheelCode = 0;
        previous = {};
        stroke = 0;
        lastPoint = {};
        motionAt = 0;
    }

    void publish(const Bindings& bindings, const Layout& cells, float width, float height, uint64_t now) {
        std::lock_guard<std::mutex> l(guard);
        if (!deadline || now > deadline) {
            presses.clear();
            owned = {};
            previous = {};
            wheel = 0;
            stroke = 0;
            lastPoint = {};
            motionAt = 0;
            for (unsigned chord : bindings) {
                if (chord && (chord & 255) != Wheel) {
                    previous[chord & 255] = down(chord & 255);
                }
            }
        }
        binds = bindings;
        grid = cells;
        w = width;
        h = height;
        deadline = now + 180;
    }

    Slot current(HWND hwnd, POINT p, bool screen) {
        RECT box{};
        DWORD pid{};
        if (!hwnd || !GetWindowThreadProcessId(hwnd, &pid) || pid != GetCurrentProcessId()
            || GetForegroundWindow() != GetAncestor(hwnd, GA_ROOT) || !GetClientRect(hwnd, &box) || box.right <= 0
            || box.bottom <= 0 || (screen && !ScreenToClient(hwnd, &p))) {
            return {};
        }
        return grid.at(p.x * w / box.right, p.y * h / box.bottom);
    }

    bool take(unsigned key, unsigned mask, Slot slot, int delta, uint64_t now) {
        if (!slot.valid() || down(VK_LWIN) || down(VK_RWIN)) {
            return false;
        }
        const unsigned chord = key | mask;
        const auto action = resolveGesture(binds, chord, grid.count != 0, slot.side == Side::Pack);
        if (action == Gesture::Count) {
            return false;
        }
        if (key == Wheel) {
            if (wheelCode != chord || wheelSlot != slot) {
                wheel = 0;
            }
            wheelCode = chord;
            wheelSlot = slot;
            wheel = std::clamp(wheel + delta, -12 * WHEEL_DELTA, 12 * WHEEL_DELTA);
            while (std::abs(wheel) >= WHEEL_DELTA) {
                const int dir = wheel > 0 ? 1 : -1;
                wheel -= dir * WHEEL_DELTA;
                if (presses.size() < 24) {
                    presses.push_back({action, chord, slot, dir, now});
                }
            }
        } else {
            owned[key] = previous[key] = true;
            active[key] = chord;
            taken[key] = now;
            if (action == Gesture::Sweep) {
                stroke = chord;
                lastPoint = slot;
                motionAt = now;
            }
            if (presses.size() < 24) {
                presses.push_back({action, chord, slot, 0, now});
            }
        }
        return true;
    }

    void sample(Slot slot, uint64_t now) {
        if (!stroke) {
            return;
        }
        motionAt = now;
        if (slot == lastPoint) {
            return;
        }
        lastPoint = slot;
        if (presses.size() < 96) {
            presses.push_back({Gesture::Sweep, stroke, slot, 0, now, false, true});
        }
    }

    bool dragging(unsigned chord, uint64_t now) {
        std::lock_guard<std::mutex> l(guard);
        return chord
               && (held(chord) || (chord == stroke && motionAt && now >= motionAt && now - motionAt < 75)
                       || (active[chord & 255] == chord && justTaken(chord & 255, now)));
    }

    // Resume only a previously owned press on an unchanged, verified surface.
    void resume(unsigned chord, Slot hover) {
        if (!chord || !held(chord)) {
            return;
        }
        std::lock_guard<std::mutex> l(guard);
        const auto key = chord & 255;
        if (stroke || binds[size_t(Gesture::Sweep)] != chord) {
            return;
        }
        for (const auto& e : presses) {
            if (e.release || e.action == Gesture::Count) {
                return;
            }
        }
        stroke = active[key] = chord;
        owned[key] = previous[key] = true;
        lastPoint = hover;
    }

    bool message(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_KILLFOCUS || msg == WM_DESTROY || (msg == WM_ACTIVATEAPP && !wp)) {
            clear();
            return false;
        }
        if (msg == WM_MOUSEMOVE) {
            if (!(wp & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON)) || !deadline.load()) {
                return false;
            }
            const auto time = GetTickCount64();
            std::lock_guard<std::mutex> l(guard);
            if (!stroke || time > deadline) {
                return false;
            }
            const auto button = stroke & 255;
            const auto flag = button == Left ? MK_LBUTTON : button == Middle ? MK_MBUTTON : MK_RBUTTON;
            const unsigned mask =
                    (wp & MK_SHIFT ? Shift : 0u) | (wp & MK_CONTROL ? Ctrl : 0u) | (down(VK_MENU) ? Alt : 0u);
            if ((wp & flag) && (button | mask) == stroke) {
                sample(current(hwnd, {short(LOWORD(lp)), short(HIWORD(lp))}, false), time);
            }
            return false;
        }
        unsigned key = 0;
        bool release = false, mouse = true;
        switch (msg) {
            case WM_LBUTTONUP:
                release = true;
                [[fallthrough]];
            case WM_LBUTTONDBLCLK:
            case WM_LBUTTONDOWN:
                key = VK_LBUTTON;
                break;
            case WM_RBUTTONUP:
                release = true;
                [[fallthrough]];
            case WM_RBUTTONDBLCLK:
            case WM_RBUTTONDOWN:
                key = VK_RBUTTON;
                break;
            case WM_MBUTTONUP:
                release = true;
                [[fallthrough]];
            case WM_MBUTTONDBLCLK:
            case WM_MBUTTONDOWN:
                key = VK_MBUTTON;
                break;
            case WM_MOUSEWHEEL:
                key = Wheel;
                break;
            case WM_SYSKEYUP:
            case WM_KEYUP:
                release = true;
                [[fallthrough]];
            case WM_SYSKEYDOWN:
            case WM_KEYDOWN:
                mouse = false;
                key = unsigned(wp);
                break;
            default:
                return false;
        }
        if (!key || key >= 256) {
            return false;
        }
        const auto now = GetTickCount64();
        std::lock_guard<std::mutex> l(guard);
        if (release) {
            bool claimed = owned[key] && now <= deadline;
            if (mouse && claimed && presses.size() < 100) {
                POINT p{short(LOWORD(lp)), short(HIWORD(lp))};
                const auto at = current(hwnd, p, false);
                presses.push_back({Gesture::Count, active[key], at, 0, now, true});
            }
            if ((stroke & 255) == key) {
                stroke = 0;
                motionAt = 0;
            }
            owned[key] = previous[key] = false;
            return claimed;
        }
        if (now > deadline) {
            return false;
        }
        if (owned[key]) {
            return true;
        }
        if (mouse && key != Wheel && justTaken(key, now)) {
            return owned[key] = previous[key] = true;
        }
        if (!mouse && (lp & (1LL << 30))) {
            return false;
        }
        POINT p{short(LOWORD(lp)), short(HIWORD(lp))};
        if (!mouse && !GetCursorPos(&p)) {
            return false;
        }
        const auto mask =
                mouse ? ((wp & MK_SHIFT ? Shift : 0u) | (wp & MK_CONTROL ? Ctrl : 0u) | (down(VK_MENU) ? Alt : 0u))
                      : mods();
        const bool ok =
                take(key, mask, current(hwnd, p, !mouse || key == Wheel), key == Wheel ? short(HIWORD(wp)) : 0, now);
        if (!ok && key != Wheel) {
            previous[key] = true;
        }
        if (!ok && mouse && key != Wheel) {
            presses.clear();
            stroke = 0;
            motionAt = 0;
            presses.push_back({Gesture::Count, 0, {}, 0, now});
        }
        return ok;
    }

    // GameInput and Win32 may describe the same physical press. Only the first source queues it.
    // `pressed`: the caller has just seen the button go down itself, the key state may follow a little later.
    bool claim(unsigned key, bool pressed = false) {
        if (!key || key >= Wheel || !deadline.load(std::memory_order_relaxed)) {
            return false;
        }
        const auto now = GetTickCount64();
        std::lock_guard<std::mutex> l(guard);
        if (now > deadline) {
            return false;
        }
        if (owned[key] || (pressed && justTaken(key, now))) {
            return true;
        }
        if (!pressed && (previous[key] || !down(key))) {
            return false;
        }
        POINT p{};
        if (!GetCursorPos(&p)) {
            return false;
        }
        auto at = current(GetForegroundWindow(), p, true);
        previous[key] = true;
        return take(key, mods(), at, 0, now);
    }

    bool wheelBound() {
        std::lock_guard<std::mutex> l(guard);
        if (GetTickCount64() > deadline) {
            return false;
        }
        POINT p{};
        if (!GetCursorPos(&p)) {
            return false;
        }
        const auto slot = current(GetForegroundWindow(), p, true);
        return slot.valid()
               && resolveGesture(binds, Wheel | mods(), grid.count != 0, slot.side == Side::Pack) != Gesture::Count;
    }

    void drain(Slot hover, uint64_t now, std::vector<Press>& result) {
        std::lock_guard<std::mutex> l(guard);
        result.clear();
        if (now > deadline) {
            return;
        }
        const auto mask = mods();
        for (unsigned chord : binds) {
            const auto key = chord & 255;
            if (!key || key == Wheel) {
                continue;
            }
            const bool hit = down(key) || (owned[key] && justTaken(key, now))
                             || (stroke && (stroke & 255) == key && motionAt && now >= motionAt && now - motionAt < 75);
            if (!hit && (stroke & 255) == key) {
                stroke = 0;
                motionAt = 0;
            }
            if (!hit) {
                owned[key] = false;
            } else if (!previous[key] && !owned[key]) {
                take(key, mask, hover, 0, now);
            }
            previous[key] = hit;
        }
        result.swap(presses);
    }
};

inline Capture& capture() {
    static Capture input;
    return input;
}
} // namespace nickel::tweaks
