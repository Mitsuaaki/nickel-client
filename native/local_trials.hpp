// Local module tests. Synthetic labels are shared only with the test plugin on this PC.
#pragma once
#include <windows.h>
#include <string>
#include <string_view>
#include <cstdio>
#include <cstdint>

namespace nickel::trials {
// Only optional same-PC features need a session identifier. Module activation never depends on the address.
struct Session {
    bool joined = false;
    unsigned port = 0;
    uint64_t server = 0;

    static Session From(bool joined, bool solo, std::string_view host, unsigned port) {
        if (!joined || solo || host.empty() || !port || port > 65535) {
            return {joined};
        }
        // Distinguish two servers using the same port without writing their addresses to disk.
        if (host.size() >= 2 && host.front() == '[' && host.back() == ']') {
            host = host.substr(1, host.size() - 2);
        }
        if (host.empty()) {
            return {joined};
        }
        uint64_t key = 14695981039346656037ull;
        for (unsigned char c : host) {
            if (c >= 'A' && c <= 'Z') {
                c += 'a' - 'A';
            }
            key = (key ^ c) * 1099511628211ull;
        }
        key = (key ^ port) * 1099511628211ull;
        return {true, port, key ? key : 1};
    }
};

struct Profile {
    bool active = false, saved = false;
    uint64_t server = 0;
    unsigned fields = 0, generation = 0;
    ULONGLONG updated = 0;
    std::string platform, preview, labels, guestPreview;

    // Reuse a profile until a toggle, platform change or new local session.
    void Update(Session next, unsigned mask, const std::string& os, const std::wstring& folder, ULONGLONG now) {
        const bool enabled = next.joined && (mask != 0 || !os.empty());
        const bool changed = active != enabled || server != next.server || fields != mask || platform != os;
        if (!changed && (!enabled || now - updated < 3000)) {
            return;
        }
        const bool share = enabled && next.server && ((mask & 15) || !os.empty());
        const bool withdraw = active && server && ((fields & 15) || !platform.empty()) && !share;
        active = enabled;
        server = next.server;
        fields = mask;
        platform = os;
        updated = now;
        if (changed) {
            saved = false;
            labels.clear();
            guestPreview.clear();
            preview.clear();
            if (active) {
                char tag[32]{};
                std::snprintf(tag, sizeof(tag), "%08X-%04X", unsigned(now), ++generation);
                preview = std::string("Test ") + tag + "  " + os;
                if (mask & 1) {
                    labels += "device=TEST-D-" + std::string(tag) + "\n";
                }
                if (mask & 2) {
                    labels += "self=TEST-S-" + std::string(tag) + "\n";
                }
                if (mask & 4) {
                    labels += "client=TEST-C-" + std::string(tag) + "\n";
                }
                if (mask & 8) {
                    labels += "model=TEST-M-" + std::string(tag) + "\n";
                }
                // Keep guest examples in the preview only, outside the test plugin and the login flow.
                if (mask & 16) {
                    guestPreview = "TEST-G-" + std::string(tag);
                }
                if (!os.empty()) {
                    labels += "platform=" + os + "\n";
                }
            }
        }
        if (folder.empty() || (!withdraw && !share)) {
            return;
        }
        const std::wstring file = folder + L"\\test-profile.properties";
        const std::wstring tmp = file + L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        const std::string data =
                withdraw ? "version=0\n" : "version=1\nport=" + std::to_string(next.port) + "\n" + labels;
        HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        saved = false;
        if (f == INVALID_HANDLE_VALUE) {
            return;
        }
        DWORD bytes = 0;
        bool ok = WriteFile(f, data.data(), DWORD(data.size()), &bytes, nullptr) && bytes == data.size();
        CloseHandle(f);
        if (ok && MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            saved = !withdraw;
        } else {
            DeleteFileW(tmp.c_str());
        }
    }
};

inline Profile& Current() {
    static Profile p;
    return p;
}
} // namespace nickel::trials
