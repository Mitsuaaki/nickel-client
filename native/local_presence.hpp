// An opt-in marker scoped to this Windows session and the current server.
#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
#include <string_view>

namespace nickel::practice {
inline std::wstring Marker(uint64_t server, std::string_view name) {
    if (!server || name.empty()) {
        return {};
    }
    uint64_t id = 14695981039346656037ull;
    for (unsigned char c : name) {
        id = (id ^ c) * 1099511628211ull;
    }
    return L"Local\\Nickel.Presence." + std::to_wstring(server) + L"." + std::to_wstring(id);
}

// The last handle closes automatically on process exit. Never persist a roster.
class Presence {
    std::wstring key;
    HANDLE handle = nullptr;

public:
    Presence() = default;
    Presence(const Presence&) = delete;
    Presence& operator=(const Presence&) = delete;

    ~Presence() {
        if (handle) {
            CloseHandle(handle);
        }
    }

    void Share(uint64_t server, std::string_view name, bool consent) {
        const auto next = consent ? Marker(server, name) : std::wstring{};
        if (next == key) {
            return;
        }
        if (handle) {
            CloseHandle(handle);
        }
        handle = next.empty() ? nullptr : CreateEventW(nullptr, TRUE, FALSE, next.c_str());
        key = handle ? next : std::wstring{};
    }

    static bool Visible(uint64_t server, std::string_view name) {
        const auto key = Marker(server, name);
        HANDLE test = key.empty() ? nullptr : OpenEventW(SYNCHRONIZE, FALSE, key.c_str());
        if (!test) {
            return false;
        }
        CloseHandle(test);
        return true;
    }
};
} // namespace nickel::practice
