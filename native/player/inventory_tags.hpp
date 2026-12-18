// Compare complete typed tags in memory. A redacted or partial NBT tree never authorizes bulk operations.
#pragma once
#include "../json_value.hpp"
#include <algorithm>
#include <numeric>
#include <vector>

namespace nickel::tweaks {
inline nickel::json::Value canonical(const nickel::json::Value& v) {
    using V = nickel::json::Value;
    if (v.IsObject()) {
        V result = V::MakeObject();
        std::vector<size_t> keys(v.size());
        std::iota(keys.begin(), keys.end(), size_t{0});
        std::sort(keys.begin(), keys.end(), [&](size_t a, size_t b) { return v.KeyAt(a) < v.KeyAt(b); });
        for (auto i : keys) {
            result.Set(v.KeyAt(i), canonical(v.At(i)));
        }
        return result;
    }
    if (v.IsArray()) {
        V result = V::MakeArray();
        for (size_t i = 0; i < v.size(); ++i) {
            result.Push(canonical(v.At(i)));
        }
        return result;
    }
    return v;
}

inline bool comparable(const nickel::json::Value& nbt, bool partial, bool redacted, std::string& signature) {
    if (nbt.IsNull() || partial || redacted) {
        return false;
    }
    signature = nickel::json::Serialize(canonical(nbt));
    return !signature.empty();
}
} // namespace nickel::tweaks
