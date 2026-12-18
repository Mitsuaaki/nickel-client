// Gesture state and selection previews. This layer never reads game memory or sends moves.
#pragma once
#include "../../include/nickel/inventory_plans.hpp"
#include "../inventory_input.hpp"
#include <atomic>
#include <mutex>
#include <unordered_map>

namespace game {
namespace iv = nickel::tweaks;

struct InvFeedback {
    const char* status = nullptr;
    unsigned stacks = 0, items = 0, done = 0;
    float hold = 0, w = 0, h = 0;
    bool warning = false, preview = false, dropping = false;
    iv::Layout grid{};
    std::string item;
    uint64_t stamp = 0;
    std::vector<iv::Cell> selected, locked;
};

struct InvTweaksShared {
    std::mutex guard;
    std::atomic<bool> enabled{false};
    std::atomic<uint64_t> revision{0};
    iv::Config config{};
    std::atomic<uint64_t> packLocks{0};
    std::atomic<bool> saveLocks{false};
    InvFeedback feedback;
    volatile long fault = 0;
};

inline InvTweaksShared& InvTweaks() {
    static auto* state = new InvTweaksShared;
    return *state;
}

inline void SetInvTweaks(bool enabled, const iv::Config& options) {
    auto& state = InvTweaks();
    std::lock_guard<std::mutex> l(state.guard);
    auto& old = state.config;
    if (state.enabled == enabled && old.delay == options.delay && old.hold == options.hold && old.drop == options.drop
        && old.sweep == options.sweep && old.match == options.match && old.protectHotbar == options.protectHotbar
        && old.merge == options.merge && old.adaptive == options.adaptive && old.highlight == options.highlight
        && old.feedback == options.feedback && old.locks == options.locks && old.bindings == options.bindings) {
        return;
    }
    ++state.revision;
    old = options;
    state.feedback = {};
    state.enabled = enabled;
    iv::capture().clear();
}

inline InvFeedback InventoryTweaksView() {
    auto& state = InvTweaks();
    std::lock_guard<std::mutex> l(state.guard);
    return state.feedback;
}

struct InvSurface {
    uint64_t actor = 0, bag = 0, box = 0, view = 0, session = 0, serial = 0;
    int count = 0;
    uint8_t window = 0, group = 0;
    float w = 0, h = 0;

    bool same(const InvSurface& a) const {
        return actor == a.actor && bag == a.bag && box == a.box && view == a.view && session == a.session
               && serial == a.serial && window == a.window && count == a.count && group == a.group
               && std::abs(w - a.w) < .01f && std::abs(h - a.h) < .01f;
    }

    bool sameChest(const InvSurface& a) const {
        return serial && serial == a.serial && session == a.session && actor == a.actor && bag == a.bag && box == a.box
               && count == a.count && window == a.window && group == a.group && w == a.w && h == a.h;
    }
};

struct InvGesture {
    iv::Plan plan;

    struct Pending {
        iv::Press press;
        iv::Item expected;
    };

    std::deque<Pending> waiting;
    std::vector<iv::Press> events;
    unsigned heldChord = 0;
    iv::Slot boxFrom{}, boxTo{}, marked{};
    std::unordered_map<int, iv::Item> boxItems;
    iv::Point cursor{}, capturedAt{-1, -1};
    std::vector<iv::Cell> priorCells, highlights;
    std::string hoverName;
    unsigned hoverItems = 0;
    uint64_t highlightAt = 0, chestLocks = 0, pingAt = 0, nextSend = 0;
    uint64_t pinSession = 0, pinSerial = 0;
    int64_t ping = 0;
    iv::Layout grid{};
    InvSurface last{};
    std::vector<iv::Cell> cells;
    bool collecting = false;
    uint64_t revision = 0, frameAt = 0, noticeAt = 0, busySince = 0, gridMissing = 0;
    const char* notice = nullptr;
    bool warn = false;

    void message(const char* label, bool warning, uint64_t now) {
        notice = label;
        noticeAt = now;
        warn = warning;
    }

    // Pins belong to the open container, even when focus loss discards the render surface.
    void bindSurface(const InvSurface& view) {
        if (!view.serial || pinSession != view.session || pinSerial != view.serial) {
            chestLocks = 0;
        }
        pinSession = view.session;
        pinSerial = view.serial;
        last = view;
    }

    void clearBox() {
        boxFrom = {};
        boxTo = {};
        boxItems.clear();
    }

    void cancel() {
        waiting.clear();
        plan.reset();
        heldChord = 0;
        clearBox();
        marked = {};
        highlights.clear();
        highlightAt = 0;
        busySince = 0;
    }

    void stop() {
        if (!frameAt && !collecting && !plan.busy() && waiting.empty()) {
            return;
        }
        collecting = false;
        cancel();
        cells.clear();
        priorCells.clear();
        frameAt = noticeAt = nextSend = 0;
        gridMissing = pingAt = 0;
        ping = 0;
        capturedAt = {-1, -1};
        notice = nullptr;
        last = {};
        grid = {};
        iv::capture().clear();
    }
};

inline InvGesture& IvSession() {
    static thread_local InvGesture run;
    return run;
}

inline iv::Point IvCentre(const iv::Layout& grid, iv::Slot s) {
    auto r = grid.rect(s);
    return {r.x + r.size / 2, r.y + r.size / 2};
}

// Remember even empty cells on first entry. Resizing the box must not select a replacement stack.
template <class Read>
void IvBox(InvGesture& run, iv::Slot end, bool commit, const iv::Config& cfg, uint64_t now, const Read& read) {
    if (!end.valid() || end.side != run.boxFrom.side) {
        run.cancel();
        return;
    }
    if (run.boxTo != end) {
        run.boxTo = end;
        iv::rectangle(run.plan, run.boxFrom, end, run.grid.count, cfg, [&](iv::Slot s) {
            auto [it, added] = run.boxItems.try_emplace(s.index);
            if (added) {
                it->second = read(s);
            }
            return it->second;
        });
        run.plan.preview = true;
    }
    if (!commit) {
        return;
    }
    for (const auto& entry : run.plan.queue) {
        if (!entry.expect.unchanged(read(entry.slot))) {
            run.cancel();
            run.message("Slot changed. Action stopped", true, now);
            return;
        }
    }
    run.clearBox();
    run.heldChord = 0;
    run.plan.preview = false;
}

template <class Read>
void IvPress(InvGesture& run, const iv::Press& e, iv::Config& cfg, uint64_t now, const Read& read) {
    using G = iv::Gesture;
    auto& p = run.plan;
    const auto s = e.slot;
    if (now > e.stamp && now - e.stamp > 500) {
        return;
    }
    if (e.motion) {
        if (p.drag && run.heldChord == e.chord) {
            if (!s.valid() || s.side != p.source) {
                p.havePoint = false;
                return;
            }
            p.input(run.grid, IvCentre(run.grid, s), {true, false, true, false}, cfg, now, read);
        }
        return;
    }
    if (e.release) {
        if (!run.heldChord || run.heldChord != e.chord) {
            return;
        }
        if (run.boxFrom.valid()) {
            IvBox(run, s, true, cfg, now, read);
            return;
        } else if (p.drag) {
            if (s.valid() && s.side == p.source) {
                p.input(run.grid, IvCentre(run.grid, s), {true, false, true, false}, cfg, now, read);
            }
            p.drag = p.havePoint = false;
        }
        run.heldChord = 0;
        return;
    }
    if (e.action == G::Count) {
        run.cancel();
        return;
    }
    if (!s.valid()) {
        return;
    }
    if (e.action == G::Lock) {
        run.cancel();
        if (cfg.protectHotbar && s.side == iv::Side::Pack && s.index < 9) {
            run.message("Hotbar protected", true, now);
            return;
        }
        const auto mask = uint64_t{1} << s.index;
        if (s.side == iv::Side::Pack) {
            cfg.packLocks = InvTweaks().packLocks.fetch_xor(mask) ^ mask;
            InvTweaks().saveLocks = true;
        } else {
            cfg.chestLocks = run.chestLocks ^= mask;
        }
        run.notice = nullptr;
        return;
    }
    if (cfg.locked(s)) {
        run.message("Slot locked", true, now);
        return;
    }
    if (p.preview || run.boxFrom.valid()) {
        run.cancel();
        return;
    }
    if (e.action == G::Sweep && p.mode == iv::Mode::Sweep && p.source == s.side && !p.queue.empty()) {
        p.drag = p.havePoint = true;
        p.previous = IvCentre(run.grid, s);
        p.add(s, cfg, read);
        run.heldChord = e.chord;
        return;
    }
    if (!p.queue.empty()) {
        // Preserve the pressed item across a short backlog. Never defer a destructive gesture.
        if (e.action != G::Drop && e.action != G::Box && run.waiting.size() < 20) {
            run.waiting.push_back({e, read(s)});
        }
        return;
    }
    p.reset();
    run.heldChord = e.chord;
    run.notice = nullptr;
    run.highlightAt = 0;
    auto start = [&](iv::Keys keys) {
        p.input(run.grid, IvCentre(run.grid, s), keys, cfg, std::min(e.stamp, now), read);
    };
    switch (e.action) {
        case G::Sweep:
            start({true, false, true, false});
            break;
        case G::Matching:
            start({true, true, true, false});
            break;
        case G::Drop:
            start({true, true, false, true});
            break;
        case G::Box:
            run.boxFrom = s;
            IvBox(run, s, false, cfg, now, read);
            break;
        case G::One:
        case G::Stack:
            iv::scrollMove(p, s, e.action == G::One, e.direction, run.grid.count, cfg, read);
            break;
        case G::Deposit:
        case G::Restock:
            iv::matchStorage(p, e.action == G::Deposit, run.grid.count, cfg, read);
            break;
        case G::Sort:
            iv::sortSide(p, s.side, run.grid.count, cfg, read);
            break;
        case G::Hand:
            iv::exchange(p, s, {iv::Side::Offhand, 1}, cfg, read);
            break;
        default:
            if (e.action >= G::Bar1 && e.action <= G::Bar9) {
                iv::exchange(p, s, {iv::Side::Pack, int(e.action) - int(G::Bar1)}, cfg, read);
            }
    }
    if (!p.busy() && e.action == G::One && read(s).amount > 1 && !read(s).tags.empty()) {
        run.message("Move this stack whole", true, now);
    } else if (!p.busy() && e.action == G::Hand) {
        run.message("Cannot equip in offhand", true, now);
    } else if (!p.busy() && (e.action == G::Deposit || e.action == G::Restock)) {
        run.message("No matching stacks", false, now);
    }
}

template <class Read>
void IvContinue(InvGesture& run, const iv::Config& cfg, iv::Slot at, uint64_t now, const Read& read) {
    auto& p = run.plan;
    const bool held =
            p.drag ? iv::capture().dragging(run.heldChord, now) : run.heldChord && iv::Capture::held(run.heldChord);
    if (run.boxFrom.valid()) {
        if (!held && iv::Capture::down(run.heldChord & 255)) {
            run.cancel();
            return;
        }
        IvBox(run, at, !held, cfg, now, read);
    } else if (p.preview) {
        p.input(run.grid, run.cursor, {held, held, false, held}, cfg, now, read);
    } else if (p.drag) {
        p.input(run.grid, run.cursor, {held, false, held, false}, cfg, now, read);
    }
}

template <class Read>
void IvHover(InvGesture& run, iv::Slot hover, const iv::Config& cfg, uint64_t now, const Read& read) {
    if (!cfg.highlight || run.plan.busy() || !iv::Capture::down(VK_CONTROL) || !hover.valid()) {
        run.marked = {};
        run.highlights.clear();
        run.hoverItems = 0;
        run.highlightAt = 0;
        return;
    }
    if (run.marked == hover && run.highlightAt && now - run.highlightAt < 120) {
        return;
    }
    run.marked = hover;
    run.highlightAt = now;
    run.highlights.clear();
    run.hoverItems = 0;
    const auto item = read(hover);
    run.hoverName = item.name;
    if (!item.occupied()) {
        return;
    }
    for (auto side : {iv::Side::Pack, iv::Side::Chest}) {
        for (int i = 0; i < iv::sideCount(side, run.grid.count); ++i) {
            iv::Slot s{side, i};
            if (cfg.locked(s)) {
                continue;
            }
            const auto v = read(s);
            if (item.same(v)) {
                run.hoverItems += v.amount;
                run.highlights.push_back(run.grid.rect(s));
            }
        }
    }
}

inline void IvPublish(InvGesture& run, const InvSurface& v, const iv::Config& cfg, uint64_t now) {
    auto& plan = run.plan;
    InvFeedback live;
    live.stamp = now;
    live.w = v.w;
    live.h = v.h;
    live.grid = run.grid;
    live.dropping = plan.mode == iv::Mode::Drop;
    if (cfg.packLocks || cfg.chestLocks || cfg.protectHotbar) {
        for (auto side : {iv::Side::Pack, iv::Side::Chest}) {
            for (int i = 0; i < iv::sideCount(side, v.count); ++i) {
                iv::Slot slot{side, i};
                if (cfg.locked(slot)) {
                    live.locked.push_back(run.grid.rect(slot));
                }
            }
        }
    }
    if (plan.busy()) {
        live.stacks = unsigned(plan.queue.size()) + plan.completed;
        live.items = plan.units;
        live.done = plan.completed;
        if (plan.mode == iv::Mode::Drop || plan.mode == iv::Mode::Matching) {
            live.item = plan.chosen.name;
        }
        if (plan.preview && live.dropping) {
            live.warning = live.preview = true;
            live.status = plan.source == iv::Side::Chest ? "Drop from chest" : "Hold to drop matching stacks";
            live.hold = std::min(1.f, float(now - plan.armed) / std::max(1, cfg.hold));
        } else if (plan.preview) {
            live.status = "Release to move";
        } else if (!plan.queue.empty()) {
            live.status = live.dropping ? "Dropping stacks" : "Moving stacks";
        }
        for (const auto& entry : plan.queue) {
            live.selected.push_back(run.grid.rect(entry.slot));
        }
    } else if (run.notice && now - run.noticeAt <= 700) {
        live.status = run.notice;
        live.warning = run.warn;
    } else if (!run.highlights.empty()) {
        live.status = "";
        live.item = run.hoverName;
        live.items = run.hoverItems;
        live.selected = run.highlights;
        live.stacks = unsigned(live.selected.size());
    }
    if (!cfg.feedback && !live.dropping && !live.warning) {
        live.status = nullptr;
    }
    auto& shared = InvTweaks();
    std::lock_guard<std::mutex> l(shared.guard);
    shared.feedback = std::move(live);
}

// A transient redraw may omit rows. Pause an active sweep without trusting stale coordinates.
inline void IvUpdateGrid(InvGesture& run, const InvSurface& view, uint64_t now = 0) {
    if (run.collecting) {
        const auto& a = run.cells;
        const auto& b = run.priorCells;
        const bool same = a.size() == b.size()
                          && std::equal(a.begin(), a.end(), b.begin(), [](const iv::Cell& x, const iv::Cell& y) {
                                 return x.x == y.x && x.y == y.y && x.size == y.size;
                             });
        if (!same || run.gridMissing || (!run.grid.ready() && !run.cells.empty())) {
            run.priorCells.swap(run.cells);
            const auto found = iv::resolve(run.priorCells, view.w, view.h, view.count, run.cursor, run.capturedAt);
            if (now && run.grid.ready() && !found.ready() && run.plan.mode == iv::Mode::Sweep && run.plan.busy()
                && (!run.gridMissing || now - run.gridMissing <= 220)) {
                if (!run.gridMissing) {
                    run.gridMissing = now;
                }
                run.cells.clear();
                run.capturedAt = run.cursor;
                return;
            }
            run.gridMissing = 0;
            if (!iv::sameLayout(run.grid, found)) {
                run.cancel();
                iv::capture().clear();
            }
            run.grid = found;
        }
    }
    run.cells.clear();
    run.capturedAt = run.cursor;
    run.collecting = true;
}
} // namespace game
