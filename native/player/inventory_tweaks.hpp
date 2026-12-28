// Dispatch manual inventory actions using the live grid and native inventory scheduler.
#pragma once
#include "inventory_gestures.hpp"
#include "inventory_window.hpp"
#include "inventory_tags.hpp"

namespace game {
// Collect geometry on the rendering thread only, and use it only on a second frame of the exact same live window.
inline void IvCaptureCell(void* control) {
    auto& run = IvSession();
    if (!run.collecting || !control || run.cells.size() >= 4096 || !InvTweaks().enabled) {
        return;
    }
    if (!iv::chestScreen(currentScreen) && std::strcmp(currentScreen, "inventory_screen")) {
        return;
    }
    const auto at = uintptr_t(control);
    float wh[2]{}, p[2]{};
    if (!Floats(at + 0x48, wh, 2) || !(wh[0] >= 8 && wh[0] <= 64 && std::abs(wh[0] - wh[1]) <= .75f)
        || !Floats(at + 0x10, p, 2)) {
        return;
    }
    run.cells.push_back({p[0], p[1], wh[0]});
}

inline bool IvSurfaceOf(const Context& c, InvSurface& v) {
    uint64_t gui{};
    float size[6]{};
    if (!Read(c.client + F_CLIENT(0x668), &gui) || !gui || !Floats(gui + 0x40, size, 6)
        || !(size[4] >= 120 && size[5] >= 80 && size[4] < 16384 && size[5] < 16384)) {
        return false;
    }
    v.w = size[4];
    v.h = size[5];
    v.actor = c.actor;
    v.bag = ActionContainer(c.actor);
    v.view = uintptr_t(screenViewCurrent);
    if (!v.bag || !v.view || ActionSize(c, v.bag) != 36) {
        return false;
    }
    auto& windows = ivwindow::state();
    ivwindow::Window win;
    {
        std::lock_guard<std::mutex> l(windows.guard);
        win = windows.window;
        v.session = windows.session;
    }
    if (!std::strcmp(currentScreen, "inventory_screen")) {
        return !win.open;
    }
    if (!iv::chestScreen(currentScreen) || !win.open || !win.serial || win.type != 0
        || !iv::storageTitle(StripFormatting(win.title))) {
        return false;
    }
    uint64_t mgr{}, model{};
    uint8_t id{};
    int8_t type{};
    if (!Read(c.actor + F_ACTOR(0x5c8), &model) || !model || !Read(model + 0x50, &id) || id != win.id
        || !Read(model + 0x51, &type) || type != win.type || !Read(c.actor + F_ACTOR(0xae0), &mgr) || !mgr) {
        return false;
    }
    v.window = id;
    v.serial = win.serial;
    for (uint8_t kind : {uint8_t(7), uint8_t(0x3a), uint8_t(0x1e)}) {
        auto box = PbContainer(c, mgr, kind);
        if (!box || box == v.bag) {
            continue;
        }
        const int count = ActionSize(c, box);
        if (count != 27 && count != 54) {
            continue;
        }
        v.box = box;
        v.count = count;
        v.group = kind;
        return true;
    }
    return false;
}

inline bool IvPointer(const InvSurface& v, iv::Point& p) {
    const HWND w = GetForegroundWindow();
    POINT cursor{};
    RECT r{};
    DWORD process{};
    if (!w || !GetWindowThreadProcessId(w, &process) || process != GetCurrentProcessId() || !GetClientRect(w, &r)
        || r.right <= 0 || r.bottom <= 0 || !GetCursorPos(&cursor) || !ScreenToClient(w, &cursor)) {
        return false;
    }
    p = {cursor.x * v.w / r.right, cursor.y * v.h / r.bottom};
    return cursor.x >= 0 && cursor.y >= 0 && cursor.x < r.right && cursor.y < r.bottom;
}

inline iv::Item IvRead(const Context& c, const InvSurface& view, iv::Slot s, uint64_t onlyType = 0) {
    iv::Item item;
    const bool hand = s == iv::Slot{iv::Side::Offhand, 1};
    if ((!s.valid() && !hand) || (s.side == iv::Side::Chest && s.index >= view.count)) {
        return {};
    }
    const auto container = hand ? EquipmentContainer(c, c.actor, 0) : s.side == iv::Side::Chest ? view.box : view.bag;
    if (!container || (hand && ActionSize(c, container) <= 1)) {
        return {};
    }
    const auto stack = ActionStackAt(c, container, s.index);
    int16_t aux{};
    uint64_t tag{};
    uint8_t amount{};
    if (!stack || !Read(stack + 0x22, &amount)) {
        return {};
    }
    // An empty slot has no item. Its count is not always 0: a slot the server sent empty reads 1.
    if (!StackItem(stack)) {
        item.safe = true;
        return item;
    }
    if (!amount) {
        return {};
    }
    item.amount = amount;
    if (!(item.type = ActionItem(stack)) || (onlyType && item.type != onlyType) || !Read(stack + 0x18, &item.block)
        || !Read(stack + 0x20, &aux) || !Read(stack + 0x10, &tag)) {
        return {};
    }
    item.aux = aux;
    if (!onlyType) {
        PbName(item.type, &item.name);
    }
    item.capacity = PbItemLimit(item.type);
    if (tag) {
        ivwindow::Memory memory;
        iv::nbt::Budget budget;
        iv::nbt::TagReport report;
        iv::nbt::NbtReader<ivwindow::Memory> reader(memory, budget, report);
        auto nbt = reader.read(tag);
        if (!iv::comparable(nbt, report.partial, report.redacted, item.tags)) {
            return item;
        }
    }
    item.safe = true;
    return item;
}

// Resolve the target just before each request. Plans never operate on a replacement stack.
inline bool
IvDispatch(InvGesture& run, const Context& c, const InvSurface& surface, const iv::Config& cfg, uint64_t now) {
    auto& plan = run.plan;
    if (!plan.ready(now) || now < run.nextSend) {
        return false;
    }
    auto fail = [&](const char* reason) {
        if (auto log = screenNameLog) {
            log(reason);
        }
        run.message(reason, true, now);
        run.cancel();
        return false;
    };
    auto skip = [&](const char* reason) {
        if (!plan.skipSweepSlot()) {
            return fail(reason);
        }
        run.busySince = 0;
        return false;
    };
    auto& job = plan.queue.front();
    const auto source = job.slot;
    InvSurface fresh;
    if (!InvTweaks().enabled || menuPause || !IvForeground() || InvTweaks().revision != run.revision
        || !IvSurfaceOf(c, fresh) || !surface.same(fresh)) {
        return fail("Slot changed. Action stopped");
    }
    const auto actual = IvRead(c, fresh, source);
    if (!plan.permitted(source, cfg) || (!plan.transit.valid() && !job.expect.unchanged(actual))) {
        return skip("Slot changed. Action stopped");
    }
    int amount = job.expect.amount;
    if (plan.mode == iv::Mode::Drop) {
        if (!cfg.drop || !Rva(0x2af140) || !job.expect.same(plan.chosen)) {
            return fail("Drop unavailable");
        }
        auto slot = source;
        if (source.side == iv::Side::Chest) {
            if (!fresh.box || !fresh.group) {
                return fail("Container unavailable");
            }
            if (!plan.transit.valid()) {
                slot = iv::freeTransit(cfg, [&](iv::Slot s) { return IvRead(c, fresh, s, ~uint64_t{0}); });
                if (!slot.valid()) {
                    return fail("Free one inventory slot");
                }
                const int result = PbTransfer(c, c.actor, 1, fresh.group, source.index, 0xc, slot.index, amount);
                if (result == 2) {
                    if (!run.busySince) {
                        run.busySince = now;
                    }
                    if (now - run.busySince > 550) {
                        return fail("Move rejected");
                    }
                    plan.next = now + 12;
                    return false;
                }
                if (result) {
                    return fail("Move rejected");
                }
                run.busySince = 0;
                plan.transit = slot;
                plan.transitUntil = now + 1600;
                plan.next = now + std::max(40, iv::pacedDelay(cfg.delay, run.ping, cfg.adaptive));
                run.nextSend = plan.next;
                return true;
            }
            slot = plan.transit;
            const auto state = iv::transitState(plan, cfg, now, actual, IvRead(c, fresh, slot));
            if (state == iv::Transit::Wait) {
                plan.next = now + 15;
                return false;
            }
            if (state != iv::Transit::Drop) {
                return fail("Slot changed. Action stopped");
            }
        }
        if (!slot.valid() || slot.side != iv::Side::Pack || cfg.locked(slot)) {
            return fail("Drop unavailable");
        }
        reinterpret_cast<void (*)(uint64_t, int, bool, bool, bool)>(c.base + Rva(0x2af140))(
                fresh.bag, slot.index, false, true, false);
    } else {
        auto group = [&](iv::Side s) -> uint8_t {
            return s == iv::Side::Pack ? 0xc : s == iv::Side::Offhand ? 0x22 : fresh.group;
        };
        iv::Slot target = job.target;
        int action = 1;
        if (target.side != iv::Side::None) {
            if (cfg.locked(target) || !job.prior.unchanged(IvRead(c, fresh, target))) {
                return fail("Slot changed. Action stopped");
            }
            action = job.prior.empty() ? 1 : 2;
        } else {
            if (!fresh.box || !fresh.group) {
                return fail("Container unavailable");
            }
            const auto dest = iv::nextDestination(plan, cfg, fresh.count, [&](iv::Slot s) {
                return IvRead(c, fresh, s, job.expect.tags.empty() ? job.expect.type : ~uint64_t{0});
            });
            if (dest.slot < 0) {
                if (plan.mode == iv::Mode::Sweep) {
                    run.message("No empty destination slot", true, now);
                }
                return skip("No empty destination slot");
            }
            amount = dest.amount;
            target = {iv::opposite(source.side), dest.slot};
            action = dest.merge ? 3 : amount < job.expect.amount ? 4 : 1;
        }
        const int status = PbTransfer(
                c, c.actor, action, group(source.side), source.index, group(target.side), target.index, amount);
        if (status == 2) {
            if (!run.busySince) {
                run.busySince = now;
            }
            if (now - run.busySince > 550) {
                return skip("Move rejected");
            }
            plan.next = now + 12;
            return false;
        }
        if (status) {
            return skip("Move rejected");
        }
    }
    run.busySince = 0;
    if (cfg.adaptive && (!run.pingAt || now - run.pingAt >= 600)) {
        PingTrace trace{};
        int64_t ping = 0;
        run.ping = ReadPing(&ping, &trace) == 1 ? ping : 0;
        run.pingAt = now;
    }
    const auto delay = iv::pacedDelay(cfg.delay, run.ping, cfg.adaptive);
    plan.dispatched(amount, now, delay);
    run.nextSend = plan.next;
    run.highlightAt = 0;
    run.notice = nullptr;
    return true;
}

inline bool IvWork() {
    auto& shared = InvTweaks();
    auto& run = IvSession();
    const auto now = GetTickCount64();
    const bool pack = !std::strcmp(currentScreen, "inventory_screen");
    if (!shared.enabled || menuPause || !IvForeground()) {
        run.stop();
        return false;
    }
    if (!pack && !iv::chestScreen(currentScreen)) {
        if (now > run.frameAt + 220
            || (currentScreen[0] && !strstr(currentScreen, "hud_") && std::strcmp(currentScreen, "debug_screen")
                && std::strcmp(currentScreen, "toast_screen"))) {
            run.stop();
        }
        return false;
    }
    Context c{};
    InvSurface view{};
    iv::Point cursor{};
    if (!Local(&c) || !IvSurfaceOf(c, view) || !IvPointer(view, cursor)) {
        run.stop();
        return false;
    }
    iv::Config cfg;
    uint64_t rev = 0;
    {
        std::lock_guard<std::mutex> l(shared.guard);
        cfg = shared.config;
        rev = shared.revision;
    }
    auto& gate = iv::capture();
    const bool resume = run.plan.drag && run.last.sameChest(view) && gate.held(run.heldChord);
    const bool first =
            run.revision != rev || (!run.last.same(view) && !resume) || now > run.frameAt + (resume ? 450 : 220);
    if (first) {
        run.stop();
        run.revision = rev;
    }
    run.bindSurface(view);
    run.frameAt = now;
    run.cursor = cursor;
    cfg.packLocks = shared.packLocks.load();
    cfg.chestLocks = run.chestLocks;
    IvUpdateGrid(run, view, now);
    if (run.gridMissing && !gate.down(VK_ESCAPE)) {
        return true;
    }
    if (!run.grid.ready() || gate.down(VK_ESCAPE)) {
        gate.clear();
        run.cancel();
        IvPublish(run, view, cfg, now);
        return false;
    }
    const auto hover = run.grid.at(cursor.x, cursor.y);
    if (ActionCursorBusy(c, c.actor)) {
        if (!run.busySince) {
            run.busySince = now;
        }
        if (run.plan.mode == iv::Mode::Sweep && run.plan.busy() && now - run.busySince <= 450) {
            IvPublish(run, view, cfg, now);
            return true;
        }
        if (run.plan.preview || now - run.busySince > 450) {
            run.cancel();
        }
        gate.clear();
        IvPublish(run, view, cfg, now);
        return run.plan.busy();
    }
    gate.publish(cfg.bindings, run.grid, view.w, view.h, now);
    if (run.plan.drag) {
        gate.resume(run.heldChord, hover);
    }
    auto& events = run.events;
    gate.drain(hover, now, events);
    auto read = [&](iv::Slot s) {
        return IvRead(c, view, s);
    };
    if (!run.plan.busy() && !run.waiting.empty()) {
        auto pending = std::move(run.waiting.front());
        run.waiting.pop_front();
        const auto actual = read(pending.press.slot);
        const bool same = actual.unchanged(pending.expected)
                          || (pending.press.action == iv::Gesture::One && actual.same(pending.expected));
        if (same && (now <= pending.press.stamp || now - pending.press.stamp <= 1600)) {
            pending.press.stamp = now;
            IvPress(run, pending.press, cfg, now, read);
        } else {
            run.cancel();
            run.message("Slot changed. Action stopped", true, now);
        }
    }
    for (const auto& e : events) {
        IvPress(run, e, cfg, now, read);
    }
    IvContinue(run, cfg, hover, now, read);
    const bool claimed = run.plan.busy() || !events.empty() || !run.waiting.empty();
    IvDispatch(run, c, view, cfg, now);
    if (run.notice && now - run.noticeAt > 700) {
        run.notice = nullptr;
    }
    uint64_t type = 0;
    IvHover(run, hover, cfg, now, [&](iv::Slot s) {
        if (!type) {
            auto chosen = IvRead(c, view, s);
            type = chosen.type;
            return chosen;
        }
        return IvRead(c, view, s, type);
    });
    IvPublish(run, view, cfg, now);
    return claimed || gate.down(VK_SHIFT);
}

inline bool InventoryTweaksFrame() {
    auto& state = InvTweaks();
    if (!state.enabled || FeatureStopped(&state.fault)) {
        return false;
    }
    __try {
        return IvWork();
    } __except (FeatureFault("Inventory Tweaks", &state.fault, GetExceptionInformation())) {
        FeatureFlush();
        iv::capture().clear();
        IvSession().stop();
        return false;
    }
}
} // namespace game
