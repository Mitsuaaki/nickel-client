// Read one INI section per module, independently of the overlay and renderer lifecycle.
#include "module_preferences.hpp"
#include "text_encoding.hpp"
#include <algorithm>
#include <cmath>
#include <cwctype>
#include <cwchar>

namespace overlay::config {
void LoadPreferences(const std::wstring& configPath,
                     const std::vector<Module>& defaults,
                     std::vector<Module>& modules,
                     KeyNames& keybinds,
                     KeyCodes& keycodes) {
    keybinds.clear();
    keycodes.clear();
    for (size_t i = 0; i < defaults.size() && i < modules.size(); ++i) {
        modules[i] = defaults[i];
    }
    // one section read per module (it was one INI parse per setting: several thousand calls on a config load)
    std::vector<wchar_t> buffer(1 << 16);
    for (size_t index = 0; index < modules.size(); ++index) {
        auto& item = modules[index];
        const std::wstring section = Wide(item.id);
        DWORD got = 0;
        for (;;) {
            got = GetPrivateProfileSectionW(section.c_str(), buffer.data(), (DWORD)buffer.size(), configPath.c_str());
            if (got < buffer.size() - 2 || buffer.size() >= (1u << 24)) {
                break;
            }
            buffer.resize(buffer.size() * 2);
        }
        std::map<std::wstring, std::wstring> values;
        for (const wchar_t* at = buffer.data(); got && *at; at += wcslen(at) + 1) {
            const wchar_t* eq = wcschr(at, L'=');
            if (!eq) {
                continue;
            }
            std::wstring key(at, eq), value(eq + 1);
            auto trim = [](std::wstring& t) {
                while (!t.empty() && (t.back() == L' ' || t.back() == L'\t')) {
                    t.pop_back();
                }
                size_t f = 0;
                while (f < t.size() && (t[f] == L' ' || t[f] == L'\t')) {
                    ++f;
                }
                t.erase(0, f);
            };
            trim(key);
            trim(value);
            if (value.size() >= 2
                && ((value.front() == L'"' && value.back() == L'"')
                    || (value.front() == L'\'' && value.back() == L'\''))) {
                value = value.substr(1, value.size() - 2); // as GetPrivateProfileString
            }
            for (auto& ch : key) {
                ch = (wchar_t)towlower(ch);
            }
            values.emplace(key, value);
        }
        auto get = [&](const std::wstring& key) -> const std::wstring* {
            std::wstring low = key;
            for (auto& ch : low) {
                ch = (wchar_t)towlower(ch);
            }
            auto it = values.find(low);
            return it == values.end() ? nullptr : &it->second;
        };
        {
            auto v = get(L"enabled");
            item.enabled = v ? _wtoi(v->c_str()) == 1 : index < defaults.size() && defaults[index].enabled;
        }
        {
            auto b = get(L"keybind");
            auto c = get(L"keycode");
            const int code = c ? _wtoi(c->c_str()) : 0;
            if (b && !b->empty() && code > 0) {
                keybinds[item.id] = Utf8(*b);
                keycodes[item.id] = code;
            }
        }
        for (auto& setting : item.settings) {
            auto found = get(Wide(setting.id));
            // A saved empty list or text is the player's choice (settings are written only on change); keep it.
            if (!found || (found->empty() && setting.kind != "list" && setting.kind != "text")) {
                continue;
            }
            const wchar_t* text = found->c_str(); // long lists (Xray can exceed 600 characters)
            if (setting.kind == "range") {
                wchar_t* end{};
                double low = wcstod(text, &end);
                if (end && end != text && *end == L';') {
                    wchar_t* last{};
                    double high = wcstod(end + 1, &last);
                    if (last && last != end + 1 && !*last && std::isfinite(low) && std::isfinite(high)
                        && low >= setting.minimum && high <= setting.maximum && low <= high) {
                        setting.number = low;
                        setting.text = std::to_string(high);
                    }
                }
            } else if (setting.kind == "number" || setting.kind == "bool") {
                wchar_t* end{};
                double value = wcstod(text, &end);
                if (end && !*end && std::isfinite(value)
                    && (setting.kind == "bool" ? (value == 0 || value == 1)
                                               : (value >= setting.minimum && value <= setting.maximum))) {
                    setting.number = value;
                }
            } else {
                auto value = Utf8(text);
                if (setting.kind == "color"
                            ? (value.size() == 9 && value[0] == '#'
                               && value.find_first_not_of("0123456789abcdefABCDEF", 1) == std::string::npos)
                            : (setting.kind != "enum"
                               || std::find(setting.options.begin(), setting.options.end(), value)
                                          != setting.options.end())) {
                    setting.text = value;
                }
            }
        }
        // Both directions selected in old profiles used to silence the logger.
        if (item.id == "packet_logger") {
            Setting* receive = nullptr;
            Setting* send = nullptr;
            for (auto& field : item.settings) {
                if (field.id == "receive_only") receive = &field;
                if (field.id == "send_only") send = &field;
            }
            if (receive && send && receive->number && send->number) receive->number = send->number = 0;
        }
    }
}
} // namespace overlay::config
