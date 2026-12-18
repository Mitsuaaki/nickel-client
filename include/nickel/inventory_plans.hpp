// Plan moves against snapshots. Execution rechecks source and destination before each action.
#pragma once
#include "inventory_tweaks.hpp"

namespace nickel::tweaks {
inline bool canUseOffhand(std::string_view name) {
    if (name.substr(0, 10) == "minecraft:") {
        name.remove_prefix(10);
    }
    for (auto id : {"totem_of_undying",
                    "magic_item:talisman",
                    "talisman",
                    "shield",
                    "arrow",
                    "tipped_arrow",
                    "firework_rocket",
                    "filled_map",
                    "map",
                    "nautilus_shell"}) {
        if (name == id) {
            return true;
        }
    }
    return false;
}

inline int column(Slot s) {
    return s.index % 9;
}

inline int rowIndex(Slot s) {
    return s.side == Side::Pack ? (s.index < 9 ? 3 : s.index / 9 - 1) : s.index / 9;
}

inline int sideCount(Side s, int size) {
    return s == Side::Pack ? 36 : size;
}

inline Side opposite(Side s) {
    return s == Side::Chest ? Side::Pack : Side::Chest;
}

// Inventory::dropSlot accepts player inventory slots only. Never merge a staged stack with owned items.
template <class Read>
Slot freeTransit(const Config& cfg, const Read& read) {
    for (int i = 0; i < 36; ++i) {
        const Slot s{Side::Pack, (i + 9) % 36};
        if (!cfg.locked(s) && read(s).empty()) {
            return s;
        }
    }
    return {};
}
enum class Transit {
    Wait,
    Drop,
    Stop
};

inline Transit transitState(const Plan& p, const Config& cfg, uint64_t now, const Item& chest, const Item& bag) {
    if (p.mode != Mode::Drop || p.source != Side::Chest || p.preview || p.queue.empty() || !p.transit.valid()
        || p.transit.side != Side::Pack || cfg.locked(p.transit) || !p.permitted(p.queue.front().slot, cfg) || !cfg.drop
        || now >= p.transitUntil) {
        return Transit::Stop;
    }
    const auto& original = p.queue.front().expect;
    if (!original.occupied() || !original.same(p.chosen)) {
        return Transit::Stop;
    }
    if (chest.empty() && original.unchanged(bag)) {
        return Transit::Drop;
    }
    if ((chest.empty() || original.unchanged(chest)) && (bag.empty() || original.unchanged(bag))) {
        return Transit::Wait;
    }
    return Transit::Stop;
}

inline bool inside(Slot s, Slot a, Slot b) {
    return s.valid() && a.valid() && b.valid() && a.side == s.side && b.side == s.side
           && column(s) >= std::min(column(a), column(b)) && column(s) <= std::max(column(a), column(b))
           && rowIndex(s) >= std::min(rowIndex(a), rowIndex(b)) && rowIndex(s) <= std::max(rowIndex(a), rowIndex(b));
}

template <class Read>
void rectangle(Plan& plan, Slot a, Slot b, int size, const Config& cfg, const Read& read) {
    plan.reset();
    if (!size || !a.valid() || !b.valid() || a.side != b.side) {
        return;
    }
    plan.mode = Mode::Box;
    plan.source = a.side;
    plan.origin = a;
    for (int i = 0; i < sideCount(a.side, size); ++i) {
        Slot s{a.side, i};
        if (inside(s, a, b)) {
            plan.add(s, cfg, read);
        }
    }
}

// Reorder only items in the hovered container. Preserve unreadable cells and the hotbar.
template <class Read>
void sortSide(Plan& plan, Side side, int count, const Config& cfg, const Read& read) {
    plan.reset();
    plan.mode = Mode::Sort;
    plan.source = side;
    std::vector<std::pair<Slot, Item>> cells;
    for (int i = side == Side::Pack ? 9 : 0; i < sideCount(side, count); ++i) {
        Slot slot{side, i};
        if (cfg.locked(slot)) {
            continue;
        }
        auto value = read(slot);
        if (value.empty() || (value.occupied() && !value.name.empty())) {
            cells.emplace_back(slot, std::move(value));
        }
    }
    const auto less = [](const Item& a, const Item& b) {
        if (a.empty() || b.empty()) {
            return !a.empty() && b.empty();
        }
        if (a.name != b.name) {
            return a.name < b.name;
        }
        if (a.aux != b.aux) {
            return a.aux < b.aux;
        }
        if (a.tags != b.tags) {
            return a.tags < b.tags;
        }
        return a.amount > b.amount;
    };
    for (size_t i = 0; i < cells.size(); ++i) {
        size_t best = i;
        for (size_t j = i + 1; j < cells.size(); ++j) {
            if (less(cells[j].second, cells[best].second)) {
                best = j;
            }
        }
        if (best == i) {
            continue;
        }
        plan.queue.push_back({cells[best].first, cells[best].second, cells[i].first, cells[i].second});
        plan.units += cells[best].second.amount;
        std::swap(cells[i].second, cells[best].second);
    }
}

template <class Read>
void exchange(Plan& plan, Slot from, Slot to, const Config& cfg, const Read& read) {
    plan.reset();
    if (!from.valid() || from == to || cfg.locked(from) || cfg.locked(to)) {
        return;
    }
    if (!to.valid() && to != Slot{Side::Offhand, 1}) {
        return;
    }
    auto item = read(from), target = read(to);
    if (to.side == Side::Offhand && (!item.occupied() || !canUseOffhand(item.name))) {
        return;
    }
    if (!item.safe || !target.safe || item.unchanged(target)) {
        return;
    }
    if (item.empty()) {
        std::swap(from, to);
        std::swap(item, target);
    }
    if (!item.occupied()) {
        return;
    }
    plan.mode = to.side == Side::Offhand ? Mode::Hand : Mode::Swap;
    plan.source = from.side;
    plan.units = item.amount;
    plan.queue.push_back({from, item, to, target});
}

// Deposit matches the chest's original contents. Restock fills existing partial stacks only.
template <class Read>
void matchStorage(Plan& plan, bool deposit, int size, const Config& cfg, const Read& read) {
    plan.reset();
    if (!size) {
        return;
    }
    plan.source = deposit ? Side::Pack : Side::Chest;
    plan.mode = deposit ? Mode::Deposit : Mode::Restock;
    std::vector<Item> wanted;
    const auto target = opposite(plan.source);
    for (int i = 0; i < sideCount(target, size); ++i) {
        Slot s{target, i};
        if (!cfg.locked(s)) {
            const auto v = read(s);
            if (v.occupied() && (deposit || (v.tags.empty() && v.capacity > v.amount))) {
                wanted.push_back(v);
            }
        }
    }
    for (int i = 0; i < sideCount(plan.source, size); ++i) {
        Slot s{plan.source, i};
        if (cfg.locked(s)) {
            continue;
        }
        const auto v = read(s);
        if (!v.occupied()) {
            continue;
        }
        int n = 0;
        for (auto& t : wanted) {
            if (!v.same(t)) {
                continue;
            }
            if (deposit) {
                n = v.amount;
                break;
            }
            const int take = std::min(v.amount - n, t.capacity - t.amount);
            n += take;
            t.amount += take;
            if (n == v.amount) {
                break;
            }
        }
        if (n) {
            plan.queue.push_back({s, v, {}, {}, n});
            plan.units += n;
        }
    }
}

// Up sends to storage, down to the player. Reverse scrolling pulls the same item from the opposite side.
template <class Read>
void scrollMove(Plan& plan, Slot hover, bool one, int direction, int size, const Config& cfg, const Read& read) {
    plan.reset();
    if (!size || !hover.valid() || cfg.locked(hover) || !direction) {
        return;
    }
    const auto item = read(hover);
    if (!item.occupied()) {
        return;
    }
    plan.mode = one ? Mode::WheelOne : Mode::WheelStack;
    plan.source = direction > 0 ? Side::Pack : Side::Chest;
    Slot from = hover;
    if (hover.side != plan.source) {
        from = {};
        const int n = sideCount(plan.source, size);
        for (int i = 0; i < n; ++i) {
            Slot s{plan.source, plan.source == Side::Pack ? (i + 9) % 36 : i};
            if (!cfg.locked(s) && item.same(read(s))) {
                from = s;
                break;
            }
        }
        if (!from.valid()) {
            return;
        }
    }
    const auto source = read(from);
    if (!source.occupied() || !item.same(source)) {
        return;
    }
    if (one && source.amount > 1 && (!source.tags.empty() || source.capacity < source.amount)) {
        return;
    }
    plan.units = one ? 1 : source.amount;
    plan.queue.push_back({from, source, {}, {}, plan.units});
}

template <class Read>
Destination nextDestination(const Plan& plan, const Config& cfg, int size, const Read& read) {
    if (plan.queue.empty()) {
        return {};
    }
    const auto& job = plan.queue.front();
    const auto dest = opposite(job.slot.side);
    Item part = job.expect;
    if (job.quantity > 0) {
        part.amount = std::min(part.amount, job.quantity);
    }
    const bool merge = cfg.merge || plan.mode == Mode::Restock || plan.mode == Mode::WheelOne;
    return destination(
            part, merge ? part.capacity : 0, sideCount(dest, size), dest == Side::Pack, cfg.protectHotbar, [&](int i) {
                const Slot s{dest, i};
                if (cfg.locked(s)) {
                    return Item{};
                }
                auto target = read(s);
                if (plan.mode == Mode::Restock && target.empty()) {
                    return Item{};
                }
                return target;
            });
}
} // namespace nickel::tweaks
