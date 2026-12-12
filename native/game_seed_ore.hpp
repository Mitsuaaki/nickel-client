// Incremental survey of loaded blocks. Only the tick thread touches block data and the reference.
#pragma once
#include "game_actions.hpp"
#include "game_seed.hpp"
#include "ore_reference.hpp"
#include <algorithm>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace game {
struct OreOptions {
    bool enabled = false, record = false, hideMined = true, referenceOnly = false;
    int radius = 12, limit = 64;
    unsigned mask = 0;
};

struct OreMarker {
    nickel::ores::Pos pos;
    int kind, distance;
};

struct OreFrame {
    uintptr_t actor = 0;
    uint32_t serial = 0;
    int dimension = -1;
    ULONGLONG updated = 0;
    std::vector<OreMarker> points;
    std::string status;
};

struct OreShared {
    std::mutex guard;
    OreOptions options;
    OreFrame frame;
};

inline OreShared& Survey() {
    static auto* data = new OreShared;
    return *data;
}

struct OreScanner {
    nickel::ores::Reference reference;
    std::map<nickel::ores::Pos, int> live;
    std::unordered_map<uint64_t, int> names;
    std::optional<uint64_t> seed;
    uintptr_t actor = 0;
    uint32_t serial = 0;
    int dimension = -1, radius = 0, cursor = 0;
    bool record = false, hideMined = true, referenceOnly = false;

    int Identify(uint64_t block) {
        auto found = names.find(block);
        if (found != names.end()) {
            return found->second;
        }
        std::string name;
        if (!block || !XrayBlockName(block, &name) || name.empty()) {
            return -2;
        }
        const int kind = nickel::ores::Kind(name);
        if (names.size() < 4096) {
            names.emplace(block, kind);
        }
        return kind;
    }

    void Scan(const Context& c,
              uint64_t region,
              const OreOptions& opt,
              OreFrame& frame,
              std::optional<uint64_t> nextSeed,
              const nickel::ores::Pos& center) {
        using namespace nickel::ores;
        if (actor != c.actor || serial != frame.serial || dimension != frame.dimension || seed != nextSeed
            || radius != opt.radius || record != opt.record || hideMined != opt.hideMined
            || referenceOnly != opt.referenceOnly) {
            actor = c.actor;
            serial = frame.serial;
            dimension = frame.dimension;
            seed = nextSeed;
            radius = opt.radius;
            record = opt.record;
            hideMined = opt.hideMined;
            referenceOnly = opt.referenceOnly;
            live.clear();
            names.clear();
            cursor = 0;
        }
        const int side = 2 * radius + 1, total = side * side * side, r2 = radius * radius;
        const int64_t start = ActionNs();
        for (int i = 0; i < 768 && i < total; i++) {
            if (i && i % 32 == 0 && ActionMs(start) > .8) {
                break;
            }
            const int at = (cursor + total / 2) % total;
            cursor = (cursor + 1) % total;
            Pos pos = {center[0] + at % side - radius,
                       center[1] + at / (side * side) - radius,
                       center[2] + (at / side) % side - radius};
            if (Distance2(center, pos) > r2) {
                continue;
            }
            const int kind = Identify(RegionBlock(c, region, pos.data()));
            if (kind == -2) {
                live.erase(pos);
                continue;
            }
            const int mark = reference.Marker(seed, dimension, pos, kind, record, hideMined, referenceOnly);
            if (mark < 0) {
                live.erase(pos);
            } else {
                live[pos] = mark;
            }
        }
        bool hasReference = false;
        for (auto it = live.begin(); it != live.end();) {
            const auto& pos = it->first;
            int distance = Distance2(center, pos);
            if (distance > r2) {
                it = live.erase(it);
                continue;
            }
            if (seed && !hasReference && reference.entries.count({*seed, dimension, pos})) {
                hasReference = true;
            }
            if (opt.mask & (1u << it->second)) {
                frame.points.push_back({pos, it->second, distance});
            }
            ++it;
        }
        const auto count = std::min<size_t>(opt.limit, frame.points.size());
        std::partial_sort(frame.points.begin(),
                          frame.points.begin() + count,
                          frame.points.end(),
                          [](const OreMarker& a, const OreMarker& b) {
                              return a.distance != b.distance ? a.distance < b.distance : a.pos < b.pos;
                          });
        frame.points.resize(count);
        frame.status =
                !seed    ? (referenceOnly ? "Reference needs a seed" : "Live survey / seed unavailable")
                : record ? (reference.entries.size() == Reference::capacity ? "Reference full" : "Recording in memory")
                : hasReference  ? (referenceOnly ? "Reference only" : "Live survey + reference")
                : referenceOnly ? "No matching markers in range"
                                : "Live survey / no nearby reference";
        frame.updated = GetTickCount64();
    }
};

inline void OreWork() {
    static auto* scan = new OreScanner;
    auto& s = Survey();
    OreOptions opt;
    {
        std::lock_guard<std::mutex> lock(s.guard);
        opt = s.options;
    }
    if (!opt.enabled) {
        scan->actor = 0;
        return;
    }
    OreFrame frame;
    Context c{};
    float feet[3]{};
    if (Local(&c) && ReadDimension(&frame.dimension) && ActionPosition(c.actor, feet)) {
        nickel::seed::Result result{};
        WorldSeedGuarded(&result, false, false);
        const auto region = ActorRegion(c);
        if (region) {
            frame.actor = c.actor;
            {
                std::lock_guard<std::mutex> lock(Shared().guard);
                frame.serial = Shared().worldSerial;
            }
            scan->Scan(c,
                       region,
                       opt,
                       frame,
                       nickel::ores::SurveySeed(result),
                       {(int)floorf(feet[0]), (int)floorf(feet[1]), (int)floorf(feet[2])});
        } else {
            frame.status = "Region unavailable";
        }
    }
    if (!frame.actor) {
        scan->actor = 0;
    }
    std::lock_guard<std::mutex> lock(s.guard);
    if (s.options.enabled) {
        s.frame = std::move(frame);
    }
}

inline void OreTick() {
    static volatile long stopped = 0;
    if (!FeatureStopped(&stopped)) {
        __try {
            OreWork();
        } __except (FeatureFault("SeedOre", &stopped, GetExceptionInformation())) {
            FeatureFlush();
        }
    }
}
} // namespace game
