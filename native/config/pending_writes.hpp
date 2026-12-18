// Coalesce each INI key independently and retry only writes rejected by Windows.
#pragma once
#include <map>
#include <optional>
#include <string>
#include <tuple>

namespace overlay::config {
class PendingWrites {
    using Key = std::tuple<std::wstring, std::wstring, std::wstring>;
    std::map<Key, std::optional<std::wstring>> entries;
public:
    bool empty() const { return entries.empty(); }
    void Put(const std::wstring& path, const std::wstring& section, const std::wstring& key, const wchar_t* value) {
        auto& pending = entries[{path, section, key}];
        if (value) pending = value;
        else pending.reset();
    }
    template<class Write> bool Flush(Write write) {
        for (auto it = entries.begin(); it != entries.end();) {
            const auto& [path, section, key] = it->first;
            if (write(section.c_str(), key.c_str(), it->second ? it->second->c_str() : nullptr, path.c_str()))
                it = entries.erase(it);
            else
                ++it;
        }
        return entries.empty();
    }
};
}
