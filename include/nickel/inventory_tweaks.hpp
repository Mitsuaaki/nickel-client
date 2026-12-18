// Inventory Tweaks: verified nine-column layouts, drag selection and immutable bulk-action plans.
#pragma once
#include "inventory_bindings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nickel::tweaks {
enum class Side {
    None,
    Chest,
    Pack,
    Offhand
};
enum class Mode {
    None,
    Sweep,
    Matching,
    Drop,
    Box,
    WheelOne,
    WheelStack,
    Sort,
    Deposit,
    Restock,
    Swap,
    Hand
};

struct Slot {
    Side side = Side::None;
    int index = -1;

    bool valid() const {
        return index >= 0 && ((side == Side::Chest && index < 54) || (side == Side::Pack && index < 36));
    }

    bool operator==(Slot other) const { return side == other.side && index == other.index; }

    bool operator!=(Slot other) const { return !(*this == other); }
};

struct Cell {
    float x = 0, y = 0, size = 0;
};

struct Row {
    float x = 0, y = 0, step = 0;
};

struct Point {
    float x = 0, y = 0;
};

struct Layout {
    Row pack{}, hotbar{}, chest{};
    int count = 0;

    bool ready() const { return pack.step > 0 && hotbar.step > 0; }

    static int cell(Row r, float x, float y, int rows) {
        if (!std::isfinite(x) || !std::isfinite(y) || !r.step || x < r.x || y < r.y || x >= r.x + 9 * r.step
            || y >= r.y + rows * r.step) {
            return -1;
        }
        return int((y - r.y) / r.step) * 9 + int((x - r.x) / r.step);
    }

    Slot at(float x, float y) const {
        if (!ready()) {
            return {};
        }
        const int c = cell(chest, x, y, count / 9), b = cell(pack, x, y, 3), h = cell(hotbar, x, y, 1);
        if (c >= 0) {
            return {Side::Chest, c};
        }
        if (b >= 0) {
            return {Side::Pack, 9 + b};
        }
        if (h >= 0) {
            return {Side::Pack, h};
        }
        return {};
    }

    Cell rect(Slot s) const {
        if (!s.valid() || !ready() || (s.side == Side::Chest && s.index >= count)) {
            return {};
        }
        const auto row = s.side == Side::Chest ? chest : s.index < 9 ? hotbar : pack;
        const int index = s.side == Side::Pack && s.index >= 9 ? s.index - 9 : s.index;
        return {row.x + index % 9 * row.step, row.y + index / 9 * row.step, row.step};
    }
};

// Keep status and confirmation outside the slot grid and away from the native item tooltip.
inline Point feedbackPosition(const Layout& grid, Point screen, Point scale, Point size, float gap) {
    constexpr float edge = 4.f;
    const auto& bar = grid.hotbar;
    const float maxX = std::max(edge, screen.x - size.x - edge), maxY = std::max(edge, screen.y - size.y - edge);
    const float middle = (bar.x + 4.5f * bar.step) * scale.x;
    const float x = std::clamp(middle - size.x * .5f, edge, maxX);
    const float bottom = (bar.y + 1.33f * bar.step) * scale.y;
    if (bottom <= maxY) {
        return {x, std::min(bottom + gap, maxY)};
    }
    const float top = grid.count ? (grid.chest.y - 1.2f * grid.chest.step) * scale.y : screen.y - bottom;
    if (top - size.y >= edge) {
        return {x, std::max(edge, top - size.y - gap)};
    }
    const float left = (bar.x - .45f * bar.step) * scale.x - gap - size.x;
    const float right = (bar.x + 9.45f * bar.step) * scale.x + gap;
    const float sideY = std::clamp((bar.y + bar.step) * scale.y - size.y, edge, maxY);
    if (left >= edge) {
        return {left, sideY};
    }
    if (right <= maxX) {
        return {right, sideY};
    }
    return {x, edge};
}

inline bool aligned(Row a, Row b) {
    return std::abs(a.x - b.x) <= .85f && std::abs(a.step - b.step) <= .22f;
}

inline bool sameRow(Row a, Row b) {
    return aligned(a, b) && std::abs(a.y - b.y) <= .85f;
}

inline bool sameLayout(const Layout& a, const Layout& b) {
    return a.count == b.count && sameRow(a.pack, b.pack) && sameRow(a.hotbar, b.hotbar)
           && (!a.count || sameRow(a.chest, b.chest));
}

// Detect rows from repeated drawn squares. Background, item image and hit target may share the same centre.
inline std::vector<Row> findRows(std::vector<Cell>& input, float width, float height) {
    std::vector<Row> rows;
    if (input.size() > 4096 || width < 120 || height < 80 || !(width < 16384 && height < 16384)) {
        return rows;
    }
    input.erase(std::remove_if(input.begin(),
                               input.end(),
                               [&](Cell& c) {
                                   if (!(c.size >= 8 && c.size <= 64 && c.x >= -1 && c.y >= -1
                                         && c.x + c.size <= width + 1 && c.y + c.size <= height + 1)) {
                                       return true;
                                   }
                                   c.x += c.size * .5f;
                                   c.y += c.size * .5f;
                                   return false;
                               }),
                input.end());
    std::sort(input.begin(), input.end(), [](auto& a, auto& b) { return a.y == b.y ? a.x < b.x : a.y < b.y; });
    for (size_t n = 0; n < input.size();) {
        auto end = n + 1;
        while (end < input.size() && input[end].y - input[n].y <= .68f) {
            ++end;
        }
        if (end - n >= 9) {
            std::sort(input.begin() + n, input.begin() + end, [](auto& a, auto& b) { return a.x < b.x; });
            std::vector<Cell> unique;
            for (auto i = n; i < end; ++i) {
                const auto& c = input[i];
                if (unique.empty() || c.x - unique.back().x > .70f) {
                    unique.push_back(c);
                } else if (c.size > unique.back().size) {
                    unique.back() = c;
                }
            }
            if (unique.size() <= 100) {
                for (size_t i = 0; i + 8 < unique.size(); ++i) {
                    const auto a = unique[i];
                    const float step = (unique[i + 8].x - a.x) / 8.f;
                    if (step < 10 || step > 64 || a.size > step * 1.10f || a.size < step * .61f) {
                        continue;
                    }
                    bool ok = true;
                    for (size_t j = 1; j <= 8; ++j) {
                        const auto& c = unique[i + j];
                        if (std::abs(a.x + step * float(j) - c.x) > .75f || c.size < step * .61f
                            || c.size > step * 1.10f) {
                            ok = false;
                            break;
                        }
                    }
                    if (ok) {
                        rows.push_back({a.x - step * .5f, a.y - step * .5f, step});
                    }
                    if (rows.size() > 96) {
                        return {};
                    }
                }
            }
        }
        n = end;
    }
    return rows;
}

inline Layout resolveRows(const std::vector<Row>& rows, float h, int chestSize) {
    Layout found;
    auto series = [&](Row base, int n) {
        for (int i = 1; i < n; ++i) {
            Row wanted{base.x, base.y + i * base.step, base.step};
            if (std::none_of(rows.begin(), rows.end(), [&](Row r) { return sameRow(r, wanted); })) {
                return false;
            }
        }
        return true;
    };
    for (const auto& bag : rows) {
        if (!series(bag, 3) || bag.y + 1.5f * bag.step < h * .43f) {
            continue;
        }
        for (const auto& hot : rows) {
            const auto pitch = (hot.y - bag.y) / bag.step;
            if (!aligned(bag, hot) || pitch < 3.07f || pitch > 3.80f) {
                continue;
            }
            Layout candidate{bag, hot, {}, chestSize};
            if (chestSize) {
                const int n = chestSize / 9;
                bool seen = false;
                for (const auto& box : rows) {
                    const auto gap = (bag.y - box.y) / bag.step - n;
                    if (!aligned(bag, box) || gap < .25f || gap > 1.65f || !series(box, n)) {
                        continue;
                    }
                    if (seen && !sameRow(candidate.chest, box)) {
                        return {};
                    }
                    candidate.chest = box;
                    seen = true;
                }
                if (!seen) {
                    continue;
                }
            }
            if (found.ready() && !sameLayout(found, candidate)) {
                return {};
            }
            found = candidate;
        }
    }
    return found;
}

// A hover skin can replace one square with a differently sized control. Use a complete row
// as the pitch anchor and require all eight other centres on the exact same baseline.
inline Layout
recoverHover(const std::vector<Cell>& centres, const std::vector<Row>& complete, float h, int count, Point pointer) {
    if (complete.empty() || complete.size() > 32 || centres.size() > 4096 || !std::isfinite(pointer.x)
        || !std::isfinite(pointer.y)) {
        return {};
    }
    Layout result;
    for (size_t a = 0; a < complete.size(); ++a) {
        const auto anchor = complete[a];
        if (pointer.x < anchor.x || pointer.x >= anchor.x + 9 * anchor.step) {
            continue;
        }
        bool seen = false;
        for (size_t i = 0; i < a; ++i) {
            if (aligned(complete[i], anchor)) {
                seen = true;
                break;
            }
        }
        if (seen) {
            continue;
        }
        const unsigned hover = unsigned((pointer.x - anchor.x) / anchor.step);
        for (size_t i = 0; i < centres.size();) {
            const float top = centres[i].y - .5f * anchor.step;
            size_t end = i + 1;
            while (end < centres.size() && std::abs(centres[end].y - centres[i].y) <= .68f) {
                ++end;
            }
            unsigned mask = 0;
            if (end - i >= 8 && pointer.y >= top && pointer.y < top + anchor.step) {
                for (size_t k = i; k < end; ++k) {
                    const auto& c = centres[k];
                    float pos = (c.x - anchor.x) / anchor.step - .5f;
                    const int col = int(std::round(pos));
                    if (col < 0 || col > 8 || std::abs(pos - col) * anchor.step > .75f || c.size < .61f * anchor.step
                        || c.size > 1.10f * anchor.step) {
                        continue;
                    }
                    mask |= 1u << col;
                }
            }
            i = end;
            if ((mask | (1u << hover)) != 511u) {
                continue;
            }
            const Row extra{anchor.x, top, anchor.step};
            if (std::any_of(complete.begin(), complete.end(), [&](Row r) { return sameRow(r, extra); })) {
                continue;
            }
            auto rows = complete;
            rows.push_back(extra);
            auto candidate = resolveRows(rows, h, count);
            auto slot = candidate.at(pointer.x, pointer.y);
            if (!slot.valid() || std::abs(candidate.rect(slot).y - top) > .85f) {
                continue;
            }
            if (result.ready() && !sameLayout(candidate, result)) {
                return {};
            }
            result = candidate;
        }
    }
    return result;
}

inline Layout
resolve(std::vector<Cell> cells, float w, float h, int chestSize, Point hover = {-1, -1}, Point previous = {-1, -1}) {
    if (chestSize != 0 && chestSize != 27 && chestSize != 54) {
        return {};
    }
    const auto rows = findRows(cells, w, h);
    auto solved = resolveRows(rows, h, chestSize);
    if (solved.ready() || rows.size() < size_t(3 + chestSize / 9)) {
        return solved;
    }
    solved = recoverHover(cells, rows, h, chestSize, hover);
    if (!solved.ready() && previous.x >= 0) {
        solved = recoverHover(cells, rows, h, chestSize, previous);
    }
    return solved;
}

inline bool chestScreen(std::string_view s) {
    return s == "small_chest_screen" || s == "large_chest_screen" || s == "chest_screen" || s == "barrel_screen"
           || s == "shulker_box_screen" || s == "ender_chest_screen";
}

inline bool storageTitle(std::string_view s) {
    return s.empty() || s == "Chest" || s == "Large Chest" || s == "Barrel" || s == "Ender Chest" || s == "Shulker Box"
           || s == "container.chest" || s == "container.chestDouble" || s == "container.barrel"
           || s == "container.enderchest" || s == "container.shulkerBox"
           || s == u8"\u0421\u0443\u043d\u0434\u0443\u043a"
           || s == u8"\u0411\u043e\u043b\u044c\u0448\u043e\u0439 \u0441\u0443\u043d\u0434\u0443\u043a"
           || s == u8"\u0411\u043e\u0447\u043a\u0430"
           || s == u8"\u0421\u0443\u043d\u0434\u0443\u043a \u041a\u0440\u0430\u044f"
           || s == u8"\u0428\u0430\u043b\u043a\u0435\u0440\u043e\u0432\u044b\u0439 \u044f\u0449\u0438\u043a";
}

struct Item {
    uint64_t type = 0, block = 0;
    int aux = 0, amount = 0;
    std::string tags;
    bool safe = false;
    std::string name;
    int capacity = 0;

    bool empty() const { return safe && !type && !amount; }

    bool occupied() const { return safe && type && amount > 0; }

    bool same(const Item& other) const {
        return safe && other.safe && amount > 0 && other.amount > 0 && type && type == other.type
               && block == other.block && aux == other.aux && tags == other.tags;
    }

    bool unchanged(const Item& other) const {
        return (empty() && other.empty()) || (amount == other.amount && same(other));
    }
};

struct Config {
    bool sweep = true, match = true, drop = true, protectHotbar = false, merge = true;
    int delay = 40, hold = 300;
    bool adaptive = true, highlight = true, feedback = true, locks = true;
    Bindings bindings = defaults;
    uint64_t packLocks = 0, chestLocks = 0;

    bool locked(Slot s) const {
        if (!s.valid()) {
            return false;
        }
        if (s.side == Side::Pack && protectHotbar && s.index < 9) {
            return true;
        }
        return locks && (((s.side == Side::Pack ? packLocks : chestLocks) >> s.index) & 1);
    }
};

// Merge only ordinary, positively identified stacks. Complex items always move whole into free slots.
struct Destination {
    int slot = -1, amount = 0;
    bool merge = false;
};

template <class Read>
inline Destination destination(const Item& source, int capacity, int count, bool pack, bool protect, const Read& read) {
    Destination freeSlot{}, partial{};
    if (!source.safe || !source.type || source.amount <= 0 || (pack ? count != 36 : (count != 27 && count != 54))) {
        return {};
    }
    const bool merge = source.tags.empty() && capacity > 1 && capacity <= 64 && source.amount <= capacity;
    for (int n = 0; n < count; ++n) {
        const int i = pack ? (n + 9) % count : n;
        if (pack && protect && i < 9) {
            continue;
        }
        const auto candidate = read(i);
        if (candidate.safe && !candidate.type && !candidate.amount && freeSlot.slot < 0) {
            freeSlot = {i, source.amount, false};
            if (!merge) {
                return freeSlot;
            }
        }
        if (!merge || !source.same(candidate) || candidate.amount >= capacity) {
            continue;
        }
        const int fit = std::min(source.amount, capacity - candidate.amount);
        if (fit == source.amount) {
            return {i, fit, true};
        }
        if (fit > partial.amount) {
            partial = {i, fit, true};
        }
    }
    return partial.slot >= 0 ? partial : freeSlot;
}

struct Keys {
    bool shift = false, ctrl = false, left = false, q = false;
};

struct Entry {
    Slot slot;
    Item expect;
    Slot target{};
    Item prior{};
    int quantity = 0;
};

struct Plan {
    std::deque<Entry> queue;
    Mode mode = Mode::None;
    Side source = Side::None;
    Slot origin{};
    Point previous{};
    uint64_t visited = 0, armed = 0, next = 0;
    int completed = 0, units = 0;
    bool preview = false, drag = false, havePoint = false, leftBefore = false, qBefore = false;
    Item chosen;
    Slot transit{};
    uint64_t transitUntil = 0;

    void reset() { *this = Plan{}; }

    void cancel() {
        const bool lb = leftBefore, qb = qBefore;
        reset();
        leftBefore = lb;
        qBefore = qb;
    }

    bool busy() const { return drag || preview || !queue.empty(); }

    bool skipSweepSlot() {
        if (mode != Mode::Sweep || queue.empty()) {
            return false;
        }
        units = std::max(0, units - queue.front().expect.amount);
        queue.pop_front();
        return true;
    }

    bool permitted(Slot s, const Config& cfg) const { return s.valid() && s.side == source && !cfg.locked(s); }

    template <class Read>
    void add(Slot slot, const Config& cfg, const Read& read) {
        if (!permitted(slot, cfg)) {
            return;
        }
        const auto bit = uint64_t{1} << slot.index;
        if (visited & bit) {
            return;
        }
        visited |= bit;
        Item value = read(slot);
        if (!value.occupied() || ((mode == Mode::Matching || mode == Mode::Drop) && !chosen.same(value))) {
            return;
        }
        units += value.amount;
        queue.push_back({slot, std::move(value)});
    }

    template <class Read>
    void input(const Layout& layout, Point point, Keys keys, const Config& cfg, uint64_t now, const Read& read) {
        const auto at = layout.at(point.x, point.y);
        const bool newQ = keys.q && !qBefore, newLeft = keys.left && !leftBefore;
        leftBefore = keys.left;
        qBefore = keys.q;
        if (preview) {
            if (!keys.q || !keys.ctrl || !keys.shift || keys.left || !cfg.drop || at != origin
                || !chosen.unchanged(read(at))) {
                cancel();
                return;
            }
            if (now >= armed + uint64_t(cfg.hold)) {
                preview = false;
            }
            return;
        }
        if (drag) {
            if (!keys.left || !keys.shift || keys.q || keys.ctrl || !cfg.sweep) {
                drag = false;
                havePoint = false;
                return;
            }
            // Sample the straight sweep between frames, but never cross over to the receiving inventory.
            if (!permitted(at, cfg)) {
                havePoint = false;
                return;
            }
            if (havePoint) {
                const float dx = point.x - previous.x, dy = point.y - previous.y;
                const int parts = std::clamp(int(std::ceil(std::hypot(dx, dy) * 3 / layout.pack.step)), 1, 40);
                for (int i = 1; i < parts; ++i) {
                    add(layout.at(previous.x + dx * i / parts, previous.y + dy * i / parts), cfg, read);
                }
            }
            add(at, cfg, read);
            previous = point;
            havePoint = true;
            return;
        }
        if (!queue.empty() || !at.valid() || !keys.shift || keys.q == keys.left) {
            return;
        }
        const bool dropping = newQ && keys.ctrl && cfg.drop && (at.side == Side::Pack || layout.count);
        if (!dropping && !(newLeft && layout.count && (keys.ctrl ? cfg.match : cfg.sweep))) {
            return;
        }
        cancel();
        origin = at;
        source = at.side;
        if (!permitted(at, cfg)) {
            cancel();
            return;
        }
        if (!dropping && !keys.ctrl) {
            mode = Mode::Sweep;
            drag = havePoint = true;
            previous = point;
            add(at, cfg, read);
            return;
        }
        mode = dropping ? Mode::Drop : Mode::Matching;
        chosen = read(at);
        if (!chosen.safe || !chosen.amount) {
            cancel();
            return;
        }
        const int count = at.side == Side::Chest ? layout.count : 36;
        for (int i = 0; i < count; ++i) {
            add({at.side, i}, cfg, read);
        }
        if (queue.empty()) {
            cancel();
            return;
        }
        preview = dropping && cfg.hold > 0;
        armed = now;
    }

    void dispatched(int amount, uint64_t now, int delay) {
        if (queue.empty() || amount <= 0 || amount > queue.front().expect.amount) {
            cancel();
            return;
        }
        auto& remaining = queue.front().expect.amount;
        remaining -= amount;
        if (queue.front().quantity) {
            queue.front().quantity -= amount;
        }
        if (!remaining || mode == Mode::WheelOne || (mode == Mode::Restock && queue.front().quantity == 0)) {
            ++completed;
            queue.pop_front();
        }
        transit = {};
        transitUntil = 0;
        next = now + uint64_t(delay);
    }

    bool ready(uint64_t now) const { return !preview && !queue.empty() && now >= next; }
};
} // namespace nickel::tweaks
