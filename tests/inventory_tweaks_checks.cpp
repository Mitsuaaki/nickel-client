// Inventory shortcuts are tested without sending any input, moving inventory or dropping real items.
#include "../include/nickel/inventory_plans.hpp"
#include "player/inventory_tags.hpp"
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "player/inventory_gestures.hpp"
#endif
#include <cstdio>
#include <limits>
#include <random>

namespace {
using namespace nickel::tweaks;
int errors = 0, passed = 0;

void check(bool ok, const char* label) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", label);
    if (ok) {
        ++passed;
    } else {
        ++errors;
    }
}

void grid(std::vector<Cell>& cells, Row top, int rows) {
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < 9; ++x) {
            const auto cx = top.x + x * top.step, cy = top.y + y * top.step;
            cells.push_back({cx, cy, top.step});
            cells.push_back({cx + 1, cy + 1, top.step - 2});
            cells.push_back({cx + 1, cy + 1, top.step - 2});
        }
    }
}

Layout demo(int count, float dx = 0, float dy = 0, float scale = 1.f, bool gap = true) {
    const float step = 18 * scale, top = dy + 18, base = count == 0 ? dy + 116 : top + step * (count / 9 + .64f);
    return {{dx + 35, base, step}, {dx + 35, base + step * (gap ? 3.25f : 3.f), step}, {dx + 35, top, step}, count};
}

std::vector<Cell> controls(const Layout& g) {
    std::vector<Cell> cells;
    if (g.count) {
        grid(cells, g.chest, g.count / 9);
    }
    grid(cells, g.pack, 3);
    grid(cells, g.hotbar, 1);
    return cells;
}

Point centre(const Layout& grid, Slot s) {
    auto rect = grid.rect(s);
    return {rect.x + rect.size * .5f, rect.y + rect.size * .5f};
}

void feedback() {
    // Client pixels exclude the title bar in the reference 1920x1200 screenshot.
    const Layout singleChest{{239, 197.33f, 18}, {239, 254.33f, 18}, {239, 132.33f, 18}, 27};
    const auto badge = feedbackPosition(singleChest, {1920, 1166}, {3, 3}, {220, 34}, 10);
    check(badge.x == 850 && badge.y > 832 && badge.y + 34 < 1162,
          "match count centres below the chest and native tooltip");
    const auto bar = feedbackPosition(singleChest, {1920, 1166}, {3, 3}, {400, 41}, 10);
    check(bar.x == 760 && bar.y == badge.y, "confirmation bar uses the same fixed centre");
    const auto high = feedbackPosition(singleChest, {1920, 850}, {3, 3}, {400, 41}, 10);
    check(high.x == 760 && high.y > 0 && high.y + 41 < 337, "short window leaves the chest header clear");
    const Layout doubleChest{{159, 142, 18}, {159, 199, 18}, {159, 22, 18}, 54};
    const auto side = feedbackPosition(doubleChest, {1920, 900}, {4, 4}, {300, 32}, 8);
    check(side.x > 0 && side.x + 300 < 604 && side.y + 32 < 900, "large chest uses free space beside the panel");
    const auto compact = feedbackPosition(demo(54), {464, 432}, {2, 2}, {410, 30}, 8);
    check(compact.x >= 4 && compact.x + 410 <= 460 && compact.y >= 4 && compact.y + 30 <= 36,
          "narrow window keeps text above slots");
    const auto inv = feedbackPosition(demo(0, 55), {960, 720}, {3, 3}, {240, 30}, 8);
    check(inv.x == 393 && inv.y > 600 && inv.y + 30 < 720, "shifted inventory anchors to the actual hotbar");
}

void layouts() {
    std::mt19937 rand(114);
    int matched = 0;
    for (int count : {0, 27, 54}) {
        for (int k = 0; k < 60; ++k) {
            float scale = .82f + k * .012f;
            auto sample = demo(count, 21.5f, 13.2f, scale);
            auto cells = controls(sample);
            cells.push_back({3, 5, 10});
            cells.push_back({-20, 2, 16});
            cells.push_back({0, std::numeric_limits<float>::quiet_NaN(), 18});
            std::shuffle(cells.begin(), cells.end(), rand);
            const auto height = sample.hotbar.y + sample.pack.step + 14;
            auto map = resolve(cells, 450, height, count);
            bool works = map.ready();
            auto verify = [&](Slot slot) {
                const auto p = centre(sample, slot);
                return map.at(p.x, p.y) == slot;
            };
            for (int i = 0; i < 36; ++i) {
                works &= verify({Side::Pack, i});
            }
            for (int i = 0; i < count; ++i) {
                works &= verify({Side::Chest, i});
            }
            if (works) {
                ++matched;
            }
        }
    }
    check(matched == 180, "180 shuffled layouts with duplicates and scaled chests, pack and hotbar");
    int underPointer = 0;
    for (int count : {0, 27, 54}) {
        for (float scale : {.83f, 1.f, 1.55f}) {
            const auto g = demo(count, 18, 8, scale);
            const auto height = g.hotbar.y + g.hotbar.step + 14;
            const auto full = controls(g);
            for (int i = 0; i < 36 + count; ++i) {
                Slot s = i < count ? Slot{Side::Chest, i} : Slot{Side::Pack, i - count};
                const auto cell = g.rect(s);
                auto hidden = full;
                hidden.erase(std::remove_if(hidden.begin(),
                                            hidden.end(),
                                            [&](Cell b) { return g.at(b.x + b.size * .5f, b.y + b.size * .5f) == s; }),
                             hidden.end());
                for (float position : {.06f, .5f, .94f}) {
                    Point p{cell.x + cell.size * position, cell.y + cell.size * position};
                    auto recovered = resolve(hidden, 460, height, count, p);
                    if (recovered.at(p.x, p.y) == s) {
                        ++underPointer;
                    }
                }
            }
        }
    }
    check(underPointer == 1701, "1701 hidden icons at slot centres and edges across three UI scales");
    auto real = demo(27);
    real.chest = {52.f, 266.f / 3, 18};
    real.pack = {52.f, 462.f / 3, 18};
    real.hotbar = {52.f, 638.f / 3, 18};
    auto mapped = resolve(controls(real), 413, 280, 27);
    check(mapped.at(346 / 3.f, 347 / 3.f) == Slot{Side::Chest, 12},
          "reference chest screenshot maps the thirteenth cell");
    check(mapped.at(53, 155) == Slot{Side::Pack, 9} && mapped.at(53, 214) == Slot{Side::Pack, 0},
          "correct Bedrock backpack numbering");
    check(!mapped.at(55, 210).valid() && !mapped.at(214, 154).valid() && !mapped.at(-1, 20).valid(),
          "gaps, borders and outside clicks ignored");
    check(!resolve(controls(real), 413, 280, 54).ready(), "wrong model size refused");
    auto partial = controls(real);
    partial.erase(partial.begin() + 6, partial.begin() + 9);
    check(!resolve(partial, 413, 280, 27).ready(), "missing slot refuses the layout");
    check(resolve(partial, 413, 280, 27, centre(real, {Side::Chest, 2})).ready(),
          "missing hovered square recovers from its eight neighbours");
    check(!resolve(partial, 413, 280, 27, centre(real, {Side::Chest, 3})).ready(),
          "a different missing slot cannot be justified by the cursor");
    partial.erase(partial.begin() + 6, partial.begin() + 9);
    check(!resolve(partial, 413, 280, 27, centre(real, {Side::Chest, 2})).ready(), "two missing cells are not guessed");
    auto other = real;
    other.chest.x += 173;
    other.pack.x += 173;
    other.hotbar.x += 173;
    auto all = controls(real);
    auto second = controls(other);
    all.insert(all.end(), second.begin(), second.end());
    check(!resolve(all, 435, 280, 27).ready(), "two plausible complete grids are ambiguous");
    check(!resolve(controls(demo(27, 0, 0, 1, false)), 410, 200, 27).ready(),
          "recipe grids without a hotbar gap are not inventory");
    check(chestScreen("small_chest_screen") && !chestScreen("chat_screen") && !chestScreen("crafting_screen")
                  && storageTitle("Chest")
                  && !storageTitle(u8"\u0417\u0430\u043f\u043e\u043b\u043d\u0438\u0442\u044c "
                                   u8"\u0431\u0443\u0442\u044b\u043b\u043a\u0443 \u043d\u0430")
                  && !storageTitle("Auction"),
          "container and seller menu boundaries");
}

Item sample(int type, int count = 64) {
    return {uint64_t(type), 0, 0, count, "", true};
}

void matching() {
    auto a = sample(13), b = a;
    b.amount = 3;
    check(a.same(b) && !a.unchanged(b), "same item in different stack counts");
    b = a;
    b.aux = 6;
    check(!a.same(b), "different damage or aux is distinct");
    b = a;
    b.block = 42;
    check(!a.same(b), "different block states are distinct");
    b = a;
    b.tags = "named";
    check(!a.same(b), "NBT variants are distinct");
    b = a;
    b.safe = false;
    check(!a.same(b), "unverified stack cannot match");
    using J = nickel::json::Value;
    auto obj = J::MakeObject();
    obj.Set("Damage", J::MakeInt(4));
    obj.Set("Name", J::MakeString("Ruby"));
    auto other = J::MakeObject();
    other.Set("Name", J::MakeString("Ruby"));
    other.Set("Damage", J::MakeInt(4));
    std::string one, two;
    check(comparable(obj, false, false, one) && comparable(other, false, false, two) && one == two,
          "compound key order does not split equal NBT");
    other.Set("Damage", J::MakeInt(7));
    check(comparable(other, false, false, two) && one != two, "damage differences survive canonicalization");
    check(!comparable(obj, true, false, one) && !comparable(obj, false, true, one)
                  && !comparable({}, false, false, one),
          "partial, redacted and absent tag reads cannot authorize a bulk action");
}

void stacking() {
    Item slots[54]{};
    for (auto& slot : slots) {
        slot.safe = true;
    }
    const auto read = [&](int i) {
        return slots[i];
    };
    auto base = sample(42, 27);
    slots[11] = sample(42, 20);
    const auto d = destination(base, 64, 36, true, false, read);
    check(d.merge && d.slot == 11 && d.amount == 27, "fill a compatible stack before an empty slot");
    slots[11] = sample(42, 54);
    slots[20] = sample(42, 63);
    const auto split = destination(base, 64, 36, true, false, read);
    check(split.merge && split.slot == 11 && split.amount == 10, "split only the quantity that fits");
    Plan p;
    p.queue.push_back({{Side::Chest, 4}, base});
    p.dispatched(10, 110, 55);
    check(!p.ready(164) && p.ready(165) && p.queue.front().expect.amount == 17 && !p.completed,
          "partial transfer keeps the same original stack until the remainder moves");
    p.dispatched(17, 180, 55);
    check(p.queue.empty() && p.completed == 1, "a split stack counts as one job");
    auto custom = base;
    custom.tags = "special";
    slots[12] = sample(42, 5);
    slots[12].tags = custom.tags;
    auto special = destination(custom, 64, 36, true, false, read);
    check(!special.merge && special.slot == 9, "plugin items go to a fresh slot");
    slots[11] = sample(42, 12);
    slots[20] = sample(42, 16);
    check(destination(sample(42, 8), 16, 36, true, false, read).amount == 4, "a 16-item stack limit is respected");
    check(!destination(base, 0, 36, true, false, read).merge, "unknown game limits never merge");
    for (auto& slot : slots) {
        slot = sample(99);
    }
    slots[1] = sample(42, 5);
    slots[5] = {};
    slots[5].safe = true;
    check(destination(base, 64, 36, true, true, read).slot < 0, "do not fill protected hotbar slots");
    slots[25] = sample(42, 12);
    check(destination(base, 64, 36, true, true, read).slot == 25, "supports merging in an otherwise full pack");
    slots[1] = sample(99);
    slots[25] = sample(99);
    slots[5] = {};
    check(destination(base, 64, 36, true, false, read).slot < 0, "unreadable slots do not count as empty");
}
#ifdef _WIN32
void chestProtection() {
    using G = Gesture;
    game::InvGesture run;
    game::InvSurface view;
    view.session = 3;
    view.serial = 77;
    view.count = 27;
    Config cfg;
    const Slot pinned{Side::Chest, 3}, other{Side::Chest, 4};
    auto read = [&](Slot slot) {
        return slot == pinned || slot == other ? sample(11, 10) : Item{};
    };
    auto resume = [&] {
        run.bindSurface(view);
        run.frameAt = 100;
        run.grid = demo(view.count);
        cfg.chestLocks = run.chestLocks;
    };
    auto preview = [&] {
        game::IvPress(run, {G::Drop, Ctrl | Shift | 'Q', other, 0, 110}, cfg, 110, read);
        return run.plan.preview && run.plan.queue.size() == 1 && run.plan.queue.front().slot == other;
    };
    resume();
    game::IvPress(run, {G::Lock, Alt | Left, pinned, 0, 101}, cfg, 101, read);
    check(cfg.locked(pinned) && preview(), "a chest pin excludes a matching stack from the drop preview");
    run.stop();
    check(!run.plan.busy() && !run.grid.ready(), "a pause clears pending work and geometry");
    ++view.view;
    resume();
    check(cfg.locked(pinned) && preview(), "resuming the same chest keeps the pinned stack out of a new drop");
    run.stop();
    ++view.serial;
    resume();
    check(!cfg.locked(pinned), "reopening a chest with a reused window ID clears old pins");
    game::IvPress(run, {G::Lock, Alt | Left, pinned, 0, 101}, cfg, 101, read);
    run.stop();
    ++view.session;
    resume();
    check(!cfg.locked(pinned), "a new session never inherits a pin for an identical serial");
}

void boxChanges() {
    using G = Gesture;
    game::InvGesture run;
    run.grid = demo(27);
    Config cfg;
    const Slot first{Side::Chest, 0}, last{Side::Chest, 1};
    auto a = sample(11, 10), b = sample(12, 5);
    auto read = [&](Slot slot) {
        return slot == first ? a : b;
    };
    auto press = [&] {
        game::IvPress(run, {G::Box, Shift | Alt | Left, first, 0, 100}, cfg, 100, read);
    };
    auto release = [&](Slot end) {
        game::IvPress(run, {G::Count, Shift | Alt | Left, end, 0, 150, true}, cfg, 150, read);
    };
    press();
    a = sample(99, 10);
    release(first);
    check(!run.plan.busy() && run.warn, "a replacement between preview and release cancels the box transfer");
    run.cancel();
    press();
    --a.amount;
    release(last);
    check(!run.plan.busy(), "extending a box on release does not accept a changed count");
    run.cancel();
    a = Item{};
    a.safe = true;
    press();
    a = sample(99, 10);
    release(last);
    check(run.plan.queue.size() == 1 && run.plan.queue.front().slot == last,
          "an originally empty cell cannot add an unexpected item on release");
    run.cancel();
    press();
    release(last);
    check(run.plan.ready(150) && run.plan.queue.size() == 2, "a new selection uses a fresh snapshot");
    run.cancel();
    press();
    game::IvBox(run, last, false, cfg, 110, read);
    game::IvBox(run, first, false, cfg, 120, read);
    b.tags = "changed";
    game::IvBox(run, last, false, cfg, 130, read);
    check(run.plan.preview && run.plan.queue.size() == 2 && run.plan.queue.back().expect.tags.empty(),
          "shrinking and expanding a preview preserves the original item tags");
    game::IvBox(run, last, true, cfg, 150, read);
    check(!run.plan.busy() && run.warn, "a changed stack cancels the entire selection on a sampled release");
    press();
    release({Side::Pack, 9});
    check(!run.plan.busy() && run.boxItems.empty(), "crossing containers discards the preview and its snapshots");
}

void nativeInputs() {
    using G = Gesture;
    auto layout = demo(54);
    auto input = controls(layout);
    game::InvSurface surface;
    surface.w = 450;
    surface.h = layout.hotbar.y + 32;
    surface.count = 54;
    game::InvGesture run;
    run.collecting = true;
    run.cells = input;
    game::IvUpdateGrid(run, surface);
    check(run.grid.ready(), "rendered controls publish a usable grid");
    auto& gate = capture();
    gate.clear();
    auto s = [](int i) {
        return Slot{Side::Chest, i};
    };
    const auto now = GetTickCount64();
    gate.publish(defaults, layout, 450, surface.h, now);
    bool taken = gate.take(Left, Shift, s(0), 0, now);
    check(taken && gate.claim(Left) && gate.presses.size() == 1, "Win32 and GameInput report one left press");
    check(!gate.take(2, Shift, s(3), 0, now), "right-click remains available to the game");
    gate.presses.push_back({G::Count, Left | Shift, s(8), 0, now + 1, true});
    Config cfg;
    auto read = [](Slot) {
        return sample(11, 10);
    };
    for (auto& e : gate.presses) {
        game::IvPress(run, e, cfg, now + 8, read);
    }
    check(!run.plan.drag && run.plan.queue.size() == 9 && run.plan.ready(now + 8),
          "press and release within one frame select a complete nine-cell stroke");
    run.cells = input;
    game::IvUpdateGrid(run, surface);
    check(run.plan.queue.size() == 9, "stationary layout retains in-flight moves");
    run.cancel();
    gate.clear();
    gate.publish(defaults, layout, 450, surface.h, now);
    gate.take(Left, Shift, s(0), 0, now);
    gate.sample(s(1), now + 2);
    gate.sample(s(10), now + 3);
    gate.sample(s(11), now + 4);
    for (auto& e : gate.presses) {
        game::IvPress(run, e, cfg, now + 5, read);
    }
    check(run.plan.drag && run.plan.queue.size() == 4 && run.plan.queue[1].slot == s(1)
                  && run.plan.queue[2].slot == s(10),
          "mouse path keeps the corner even when a full turn occurs between frames");
    run.plan.dispatched(10, now + 6, 40);
    run.plan.dispatched(10, now + 46, 40);
    run.cursor = {-1, -1};
    run.capturedAt = {-1, -1};
    run.cells = input;
    run.cells.erase(run.cells.begin(), run.cells.begin() + 3);
    game::IvUpdateGrid(run, surface, now + 47);
    check(run.gridMissing && run.plan.drag && run.plan.queue.size() == 2,
          "missing grid after the second transfer suspends the stroke");
    run.cells = input;
    game::IvUpdateGrid(run, surface, now + 96);
    check(!run.gridMissing && run.plan.drag && run.plan.queue.size() == 2,
          "redrawing the same chest resumes the same stroke");
    check(run.plan.skipSweepSlot() && run.plan.drag && run.plan.queue.front().slot == s(11),
          "a changed slot cannot stop the remaining sweep");
    run.plan.dispatched(10, now + 101, 40);
    game::IvPress(run, {G::Sweep, Shift | Left, s(12), 0, now + 102, false, true}, cfg, now + 103, read);
    check(run.plan.drag && run.plan.queue.size() == 1 && run.plan.queue.front().slot == s(12),
          "an empty queue still tracks a held stroke");
    auto otherSurface = surface;
    otherSurface.serial = surface.serial = 11;
    otherSurface.view = 7;
    check(surface.sameChest(otherSurface) && !surface.same(otherSurface), "same chest can redraw its view");
    ++otherSurface.serial;
    check(!surface.sameChest(otherSurface), "a second chest never inherits a held gesture");
    run.cells = input;
    run.cells.erase(run.cells.begin(), run.cells.begin() + 3);
    game::IvUpdateGrid(run, surface, now + 105);
    run.cells = input;
    run.cells.erase(run.cells.begin(), run.cells.begin() + 3);
    game::IvUpdateGrid(run, surface);
    check(!run.grid.ready() && !run.plan.busy() && gate.presses.empty(),
          "invalid layout flushes both input and pending work");
    run.grid = layout;
    gate.publish(defaults, layout, 450, surface.h, now);
    for (int delta : {30, 30, 30, 30, 240, -120}) {
        gate.take(Wheel, Shift, s(0), delta, now);
    }
    check(gate.presses.size() == 4 && gate.presses.back().direction == -1,
          "high-resolution scroll preserves notches and direction");
    game::IvPress(run, gate.presses.back(), cfg, now + 15, read);
    auto simple = [](Slot) {
        auto item = sample(11, 10);
        item.capacity = 64;
        return item;
    };
    run.cancel();
    for (auto& e : gate.presses) {
        game::IvPress(run, e, cfg, now + 15, simple);
    }
    check(run.plan.queue.size() == 1 && run.waiting.size() == 3, "fast wheel events queue instead of being lost");
    game::IvPress(run, {G::Count, 0, {}, 0, now + 16}, cfg, now + 16, simple);
    check(run.waiting.empty() && !run.plan.busy(), "normal click cancels remaining actions");
    game::IvPress(run, {G::Box, Shift | Alt | Left, s(0), 0, now}, cfg, now + 17, simple);
    check(run.plan.preview && !run.plan.ready(now + 18), "box selection never dispatches on mouse-down");
    game::IvPress(run, {G::Count, Shift | Alt | Left, s(10), 0, now + 18, true}, cfg, now + 19, simple);
    check(!run.plan.preview && run.plan.queue.size() == 4, "a two-by-two box commits on release");
    gate.clear();
    // GameInput saw the press first: the key state is still up, and the message comes a few milliseconds later.
    const auto first = GetTickCount64();
    std::vector<Press> events;
    gate.publish(defaults, layout, 450, surface.h, first);
    gate.take(Left, Alt, s(4), 0, first);
    gate.drain(s(4), first + 2, events);
    check(events.size() == 1 && events.front().action == G::Lock, "a pin press is queued");
    gate.drain(s(4), first + 6, events);
    check(events.empty() && gate.owned[Left] && gate.claim(Left, true) && gate.presses.empty(),
          "a key state that lags neither repeats the press nor gives it to the game");
    gate.drain(s(4), first + Capture::samePress, events);
    check(events.empty() && !gate.owned[Left], "the press ends once the key state is up");
    gate.clear();
}
#endif
void shortcuts() {
    using G = Gesture;
    auto b = defaults;
    auto get = [&](unsigned chord) {
        return resolveGesture(b, chord, true, true);
    };
    check(get(Shift | Left) == G::Sweep && get(Ctrl | Shift | Left) == G::Matching && get(Left) == G::Count
                  && get(Shift | 2) == G::Count && get(Ctrl | Shift | 2) == G::Count,
          "only modified left-clicks transfer by default, both right-clicks and ordinary clicks pass through");
    check(get(Ctrl | Shift | 'Q') == G::Drop && get('Q') == G::Count && get(Ctrl | 'Q') == G::Count
                  && resolveGesture(b, Ctrl | Shift | 'Q', true, false) == G::Drop,
          "the same chord can preview either inventory side");
    check(get(Shift | Wheel) == G::One && get(Ctrl | Wheel) == G::Stack && get(Wheel) == G::Count
                  && get(Alt | Left) == G::Lock && get(Alt | Shift | Left) == G::Box,
          "wheel, locks and box selection have distinct chords");
    check(resolveGesture(b, Shift | Left, false, true) == G::Count && resolveGesture(b, 'G', false, true) == G::Count
                  && get('1') == G::Bar1 && get('9') == G::Bar9 && get('F') == G::Hand && get(Middle) == G::Sort,
          "inventory-only and container commands");
    b[0] = Ctrl | Left;
    b[2] = 0;
    check(get(Ctrl | Left) == G::Sweep && get(Shift | Left) == G::Count && get(Ctrl | Shift | 'Q') == G::Count
                  && !validChord(G::Drop, 'Q') && !validChord(G::Drop, Alt | 115),
          "rebinding, unbinding and unsafe chord refusal");
    check(pacedDelay(40, 0, true) == 40 && pacedDelay(40, 55, true) == 40 && pacedDelay(40, 240, true) == 120
                  && pacedDelay(40, 10000, true) == 250 && pacedDelay(40, 400, false) == 40,
          "latency spacing has a floor, ceiling and opt-out");
}

void helpers() {
    const auto pack = [](int i) {
        return Slot{Side::Pack, i};
    };
    const auto chest = [](int i) {
        return Slot{Side::Chest, i};
    };
    std::array<Item, 36> bag{};
    std::array<Item, 54> box{};
    Item offhand;
    for (auto& v : bag) {
        v.safe = true;
    }
    for (auto& v : box) {
        v.safe = true;
    }
    offhand.safe = true;
    auto get = [&](Slot s) -> Item& {
        return s.side == Side::Offhand ? offhand : s.side == Side::Chest ? box.at(s.index) : bag.at(s.index);
    };
    auto plain = [](int type, int amount, const char* id) {
        auto it = sample(type, amount);
        it.name = id;
        it.capacity = 64;
        return it;
    };
    Plan p;
    Config cfg;
    auto iron = plain(1, 45, "iron_ingot"), gem = plain(2, 7, "diamond");
    bag[9] = iron;
    bag[10] = iron;
    bag[11] = gem;
    bag[12] = gem;
    bag[12].tags = "different";
    bag[0] = iron;
    box[0] = iron;
    box[0].amount = 60;
    box[1] = iron;
    box[2] = iron;
    cfg.packLocks = (1ull << 10) | 1;
    cfg.chestLocks = (1ull << 1);
    matchStorage(p, true, 27, cfg, get);
    check(p.queue.size() == 1 && p.queue.front().slot == pack(9) && p.units == 45,
          "quick deposit ignores absent and locked items");
    auto d = nextDestination(p, cfg, 27, get);
    check(d.merge && d.slot == 2 && d.amount == 19, "prefer largest compatible gap outside locked cells");
    matchStorage(p, false, 27, cfg, get);
    d = nextDestination(p, cfg, 27, get);
    check(p.units == 19 && d.slot == 9 && d.amount == 19 && p.queue.size() == 1, "restock fills only available room");
    p.dispatched(d.amount, 20, 40);
    check(!p.busy(), "restock ends after filling a stack without taking the remainder");
    scrollMove(p, pack(9), true, 1, 27, cfg, get);
    d = nextDestination(p, cfg, 27, get);
    check(d.merge && d.slot == 0 && d.amount == 1 && p.units == 1, "one upward notch stores exactly one item");
    p.dispatched(1, 40, 40);
    check(!p.busy(), "one notch cannot drain a stack");
    scrollMove(p, pack(9), false, -1, 27, cfg, get);
    check(p.source == Side::Chest && p.queue.front().slot == chest(0),
          "reverse scroll takes a matching stack from the chest");
    scrollMove(p, pack(12), true, 1, 27, cfg, get);
    check(!p.busy(), "one-item split never rewrites tagged items");
    scrollMove(p, pack(11), true, 1, 27, cfg, get);
    d = nextDestination(p, cfg, 27, get);
    check(!d.merge && d.slot == 3 && d.amount == 1, "one unit to the first free cell");
    rectangle(p, pack(1), pack(9), 27, cfg, get);
    check(p.queue.size() == 1 && p.queue.front().slot == pack(9),
          "box spans visual rows, includes hotbar and excludes locks");
    rectangle(p, chest(0), pack(9), 27, cfg, get);
    check(!p.busy(), "box cannot cross containers");
    exchange(p, pack(11), pack(1), cfg, get);
    check(p.queue.size() == 1 && p.queue.front().prior.empty() && p.queue.front().target == pack(1),
          "number key to empty hotbar cell");
    exchange(p, pack(11), pack(0), cfg, get);
    check(!p.busy(), "number key cannot displace a locked item");
    bag[11].name = "magic_item:talisman";
    exchange(p, pack(11), {Side::Offhand, 1}, cfg, get);
    check(p.mode == Mode::Hand && p.queue.size() == 1, "talisman can be moved to the offhand manually");
    exchange(p, pack(9), {Side::Offhand, 1}, cfg, get);
    check(!p.busy(), "offhand rejects ordinary resources");
    bag[11] = gem;
    bag[17] = plain(3, 5, "apple");
    sortSide(p, Side::Pack, 27, cfg, get);
    bool valid = !p.queue.empty();
    for (auto& step : p.queue) {
        valid &= step.slot.index >= 9 && step.target.index >= 9 && !cfg.locked(step.slot) && !cfg.locked(step.target)
                 && step.expect.unchanged(get(step.slot)) && step.prior.unchanged(get(step.target));
        std::swap(get(step.slot), get(step.target));
    }
    check(valid && bag[9].name == "apple" && bag[11].name == "diamond" && bag[0].same(iron) && bag[10].same(iron),
          "sorting plans remain valid through dependent swaps, locked slots and hotbar untouched");
    sortSide(p, Side::Pack, 27, cfg, get);
    check(!p.busy(), "sorted pack is a no-op");
}

void gestures() {
    const auto layout = demo(54);
    const auto pack = [](int i) {
        return Slot{Side::Pack, i};
    };
    const auto chest = [](int i) {
        return Slot{Side::Chest, i};
    };
    Config cfg;
    Plan plan;
    Item items[36];
    items[0] = sample(8, 16);
    items[3] = sample(8, 1);
    items[9] = sample(8, 30);
    items[10] = sample(7, 40);
    items[14] = sample(8, 21);
    items[14].tags = "special";
    items[15] = sample(8, 30);
    items[15].safe = false;
    const auto read = [&](Slot s) {
        if (!s.valid()) {
            return Item{};
        }
        if (s.side == Side::Pack) {
            return items[s.index];
        }
        if (s.index == 3) {
            return Item{};
        }
        return sample(s.index % 2 + 1);
    };
    const auto act = [&](Slot s, Keys keys, uint64_t t) {
        plan.input(layout, centre(layout, s), keys, cfg, t, read);
    };
    Keys drag{true, false, true, false}, bulk{true, true, true, false}, drop{true, true, false, true};
    act(chest(0), drag, 100);
    act(chest(8), drag, 115);
    check(plan.mode == Mode::Sweep && plan.queue.size() == 8 && plan.units == 512,
          "fast sweep crosses skipped frames and skips an empty slot");
    act(chest(0), drag, 125);
    act(pack(9), drag, 130);
    check(plan.queue.size() == 8 && plan.source == Side::Chest,
          "backtracking does not repeat a slot or move in reverse");
    act(pack(9), {}, 140);
    check(!plan.drag && plan.ready(141), "released sweep retains already requested transfers");
    plan.reset();
    act(pack(9), drag, 160);
    act(pack(10), drag, 175);
    check(plan.queue.size() == 2 && plan.source == Side::Pack, "reverse sweep starts in the backpack");
    plan.reset();
    act(chest(0), bulk, 200);
    check(plan.mode == Mode::Matching && plan.source == Side::Chest && plan.queue.size() == 27,
          "one matching gesture in a double chest");
    plan.queue.clear();
    act(chest(1), bulk, 215);
    check(plan.queue.empty(), "held bulk shortcut fires once");
    plan.reset();
    act(pack(9), bulk, 215);
    check(plan.queue.size() == 3 && plan.units == 47,
          "matching from inventory includes hotbar but skips tagged variants");
    plan.reset();
    cfg.chestLocks = 4;
    act(chest(0), drop, 300);
    check(plan.preview && plan.queue.size() == 26
                  && std::all_of(plan.queue.begin(),
                                 plan.queue.end(),
                                 [](auto& job) { return job.slot.side == Side::Chest && job.slot.index != 2; }),
          "chest drop previews only matching unlocked chest slots");
    act(pack(9), drop, 580);
    check(!plan.busy(), "moving from the chest to the backpack cancels the drop");
    act(chest(0), {}, 590);
    act(chest(0), drop, 600);
    act(chest(0), drop, 900);
    Item empty;
    empty.safe = true;
    auto blank = [&](Slot s) {
        return s.index == 10 || s.index == 11 ? empty : sample(1);
    };
    cfg.packLocks = 1ull << 10;
    plan.transit = freeTransit(cfg, blank);
    plan.transitUntil = 1200;
    check(plan.transit == pack(11) && !freeTransit(cfg, [](Slot) { return sample(1); }).valid(),
          "staging skips owned and locked items, a full backpack never displaces a stack");
    check(transitState(plan, cfg, 910, sample(1), empty) == Transit::Wait
                  && transitState(plan, cfg, 945, empty, sample(1)) == Transit::Drop,
          "staged drop waits for both sides to change");
    check(transitState(plan, cfg, 950, empty, sample(2)) == Transit::Stop
                  && transitState(plan, cfg, 950, empty, sample(1, 63)) == Transit::Stop
                  && transitState(plan, cfg, 1250, empty, sample(1)) == Transit::Stop,
          "replacement, quantity mismatch or timeout prevents a staged drop");
    cfg.packLocks |= 1ull << 11;
    check(transitState(plan, cfg, 950, empty, sample(1)) == Transit::Stop,
          "newly locked staging slot stops chest drop");
    plan.dispatched(64, 950, 40);
    check(!plan.transit.valid() && plan.queue.size() == 25, "a drop releases the staging slot");
    cfg.packLocks = cfg.chestLocks = 0;
    plan.reset();
    act(pack(9), drop, 400);
    act(pack(9), drop, 699);
    check(plan.preview && plan.queue.size() == 3 && !plan.ready(699), "preview must elapse before dropping");
    act(pack(9), {}, 700);
    check(!plan.busy(), "releasing the confirmation chord cancels");
    act(pack(9), drop, 850);
    act(pack(10), drop, 860);
    check(!plan.busy(), "moving off the confirmation slot cancels");
    act(pack(9), drop, 900);
    check(!plan.busy(), "dragging back while still holding cannot rearm");
    plan.reset();
    act(pack(9), drop, 1000);
    items[9].amount = 2;
    act(pack(9), drop, 1299);
    check(!plan.busy(), "a replaced source cancels the preview");
    plan.reset();
    act(pack(9), drop, 1500);
    act(pack(9), drop, 1800);
    check(plan.ready(1800) && plan.mode == Mode::Drop && plan.queue.size() == 3,
          "confirmed drop plan includes all exact matches");
    for (const auto& entry : plan.queue) {
        if (entry.slot.side != Side::Pack) {
            ++errors;
        }
    }
    plan.reset();
    cfg.protectHotbar = true;
    act(pack(9), drop, 2100);
    check(plan.queue.size() == 1 && plan.queue.front().slot == pack(9), "protected hotbar is excluded");
    plan.reset();
    act(pack(0), drop, 2200);
    check(!plan.busy(), "protected slot cannot start a bulk drop");
    plan.reset();
    cfg.drop = false;
    act(pack(9), drop, 2300);
    check(!plan.busy(), "drop toggle disables the chord");
    plan.reset();
    cfg.drop = true;
    cfg.hold = 0;
    act(pack(9), drop, 2400);
    check(plan.ready(2400), "optional instant drop still requires the chord");
    plan.reset();
    act(pack(9), {false, false, false, true}, 2500);
    act(pack(9), drop, 2600);
    check(!plan.busy(), "modifiers pressed after Q do not turn a single key into a bulk operation");
    plan.reset();
    auto inv = demo(0);
    plan.input(inv, centre(inv, pack(9)), drag, cfg, 3000, read);
    check(!plan.busy(), "a transfer needs a second container");
}
} // namespace

int main() {
    layouts();
    feedback();
    matching();
    stacking();
    gestures();
    shortcuts();
    helpers();
#ifdef _WIN32
    nativeInputs();
    chestProtection();
    boxChanges();
#endif
    std::printf("%d passed, %d failed\n", passed, errors);
    return errors ? 1 : 0;
}
