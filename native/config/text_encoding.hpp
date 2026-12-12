// Shared UTF-8 / UTF-16 conversions for Windows preferences and the menu.
#pragma once
#include <windows.h>
#include <string>

namespace overlay {
inline std::wstring Wide(const std::string& text) {
    if (text.empty()) {
        return {};
    }
    int count = MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0);
    std::wstring value(count, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), (int)text.size(), value.data(), count);
    return value;
}

inline std::string Utf8(const std::wstring& text) {
    if (text.empty()) {
        return {};
    }
    int count = WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0, nullptr, nullptr);
    std::string value(count, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), value.data(), count, nullptr, nullptr);
    return value;
}
} // namespace overlay
