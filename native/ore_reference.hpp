// In-memory survey reference, keyed by seed, dimension and integer block position.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include "world_seed_rules.hpp"
#include <string_view>
#include <tuple>

namespace nickel::ores {
using Pos = std::array<int, 3>;
using Key = std::tuple<uint64_t, int, Pos>;
inline constexpr const char* filters[] = {
        "diamond", "emerald", "gold", "iron", "copper", "coal", "lapis", "redstone", "debris", "quartz"};

// Hidden or unavailable seeds must never share records with a real zero-seed world.
inline std::optional<uint64_t> SurveySeed(const nickel::seed::Result& result) {
    if (!nickel::seed::Shown(result)) {
        return std::nullopt;
    }
    return result.raw;
}

inline int Kind(std::string_view name) {
    if (name.substr(0, 10) == "minecraft:") {
        name.remove_prefix(10);
    }
    if (name.substr(0, 4) == "lit_") {
        name.remove_prefix(4);
    }
    if (name.substr(0, 10) == "deepslate_") {
        name.remove_prefix(10);
    }
    if (name == "ancient_debris") {
        return 8;
    }
    if (name == "nether_gold_ore") {
        return 2;
    }
    if (name == "nether_quartz_ore" || name == "quartz_ore") {
        return 9;
    }
    if (name.size() <= 4 || name.substr(name.size() - 4) != "_ore") {
        return -1;
    }
    name.remove_suffix(4);
    for (int i = 0; i < 8; i++) {
        if (name == filters[i]) {
            return i;
        }
    }
    return -1;
}

struct Reference {
    std::map<Key, int> entries;
    static constexpr size_t capacity = 65536;

    int Marker(std::optional<uint64_t> seed,
               int dimension,
               const Pos& pos,
               int live,
               bool record,
               bool hideMined,
               bool referenceOnly) {
        if (!seed) {
            return referenceOnly ? -1 : live;
        }
        return Observe({*seed, dimension, pos}, live, record, hideMined, referenceOnly);
    }

    // Keep an original survey intact when visiting a mined copy.
    int Observe(const Key& key, int live, bool record, bool hideMined, bool referenceOnly = false) {
        if (record) {
            if (live < 0) {
                entries.erase(key);
            } else if (entries.size() < capacity || entries.count(key)) {
                entries[key] = live;
            }
        }
        if (!referenceOnly && (live >= 0 || hideMined)) {
            return live;
        }
        auto found = entries.find(key);
        if (hideMined && (found == entries.end() || found->second != live)) {
            return -1;
        }
        return found == entries.end() ? -1 : found->second;
    }
};

inline int Distance2(const Pos& a, const Pos& b) {
    int d = 0;
    for (int i = 0; i < 3; i++) {
        const int64_t delta = int64_t(a[i]) - b[i];
        if (delta > 24 || delta < -24) {
            return 1729;
        }
        d += int(delta * delta);
    }
    return d;
}
} // namespace nickel::ores
