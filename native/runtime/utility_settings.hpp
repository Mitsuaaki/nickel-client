// Tick requests, world data and utility state.
#pragma once

static void SyncUtilityTicks(const FrameOptions& frame) {
    // Timer: the tick rate is written every level tick; the previous value is restored on the tick after disabling.
    bool useTick = false;
    game::utilityLog = WriteLog;
    game::actionLog = WriteLog;
    game::faultLog = WriteLog;
    game::instaLog = WriteLog;
    game::rotationLog = WriteLog;
    {
        static Module* timer = ModuleById("timer");
        auto& t = game::Timer();
        const bool on = timer && timer->enabled && !frame.pauseTiming;
        if (on) {
            auto rate = Find(*timer, "tick_rate");
            // Configs saved when the catalogue allowed 0 may still hold it: a 0 TPS level tick never runs again.
            t.rate = rate ? std::max(.5f, (float)rate->number) : 20.f;
        }
        t.enabled = on;
        if (on || t.has) {
            useTick = true;
        }
    }
    // Visual Range, Spammer, Auto Disconnect (game_utility.hpp): level tick subscribers.
    {
        static Module* range = ModuleById("visual_range");
        auto& v = game::VisualRange();
        const bool on = range && range->enabled;
        v.enabled = on;
        if (on) {
            v.leave = Flag(*range, "leave_messages", true);
            useTick = true;
        }
    }
    // Player Log (game_player_log.hpp): the path is written once, before the level tick first sees the module on.
    {
        static Module* list = ModuleById("player_log");
        static const std::wstring folder = NickelDataFolder();
        auto& p = game::PlayerLog();
        const bool on = list && list->enabled;
        if (on) {
            if (p.file.empty() && !folder.empty()) {
                p.file = folder + L"\\player-log.txt";
            }
            p.leaves = Flag(*list, "leave_messages", true);
            p.save = !p.file.empty() && Flag(*list, "save_to_file", false);
            useTick = true;
        }
        p.enabled = on;
    }
    {
        static Module* spam = ModuleById("spammer");
        auto& sp = game::Spammer();
        const bool on = spam && spam->enabled;
        {
            std::lock_guard<std::mutex> lock(sp.guard);
            sp.enabled = on;
            if (on) {
                static TextCache messages;
                if (TextChanged(messages, Find(*spam, "messages"))) {
                    sp.messages = SplitList(messages.text);
                }
                auto delay = Find(*spam, "delay");
                sp.delay = delay ? delay->number : 50;
            }
        }
        if (on || sp.armed) {
            useTick = true;
        }
    }
    {
        static Module* off = ModuleById("auto_disconnect");
        auto& ad = game::AutoDisconnect();
        const bool on = off && off->enabled;
        if (ad.disableRequest.exchange(false) && off && off->enabled) {
            off->enabled = false;
            frame.ui.Persist(*off);
        }
        {
            std::lock_guard<std::mutex> lock(ad.guard);
            ad.enabled = on;
            if (on) {
                auto mode = Find(*off, "mode");
                ad.command = mode && mode->text == "Command Disconnect";
                auto cmd = Find(*off, "disconnect_command");
                ad.text = cmd ? cmd->text : "";
                ad.disableOnExecute = Flag(*off, "disable_on_execute", false);
                auto th = Find(*off, "health_threshold");
                ad.threshold = th ? (int)th->number : 6;
            }
        }
        if (on) {
            useTick = true;
        }
    }
    // Skin Stealer: saves once on activation, on the game thread, then turns itself off.
    {
        static Module* steal = ModuleById("skin_stealer");
        static bool was = false;
        auto& ss = game::SkinStealer();
        const bool on = steal && steal->enabled;
        if (on && !was) {
            ss.done = false;
            ss.request = true;
        }
        was = on;
        if (on) {
            useTick = true;
        }
        if (ss.done.exchange(false) && steal && steal->enabled) {
            steal->enabled = false;
            frame.ui.Persist(*steal);
            was = false;
        }
    }
    // World Seed (game_seed.hpp): read once on the game thread, then the module turns itself off. Chat mode writes it in
    // chat and copies it; Dialog mode shows it in the seed window (menu_seed.hpp) when the menu is open, else in a notification.
    {
        static Module* ws = ModuleById("world_seed");
        static bool was = false;
        static ULONGLONG askedAt = 0;
        auto& s = game::WorldSeed();
        const bool on = ws && ws->enabled;
        game::seedLog = WriteLog;
        if (on && !was) {
            auto show = Find(*ws, "show_in");
            const bool chat = !show || show->text != "Dialog";
            s.chat = chat;
            s.copy = chat && Flag(*ws, "copy_to_clipboard", true);
            s.done = false;
            s.request = true;
            askedAt = GetTickCount64();
            if (!chat) {
                frame.ui.BeginSeedDialog();
            }
        }
        was = on;
        if (on) {
            useTick = true;
        }
        nickel::seed::Result r{};
        bool ended = false;
        if (s.done.exchange(false)) {
            r = s.result;
            ended = true;
        } else if (on && GetTickCount64() - askedAt > 1000) {
            game::Context c{};
            if (!game::Local(&c) && s.request.exchange(false)) {
                r.status = nickel::seed::Status::NoWorld;
                ended = true;
            }
        } // no level tick runs outside a world
        if (ended) {
            frame.ui.FinishSeed(r, s.chat, s.copy);
            if (ws && ws->enabled) {
                ws->enabled = false;
                frame.ui.Persist(*ws);
            }
            was = false;
        }
    }
    if (useTick) {
        game::InstallMapHooks(WriteLog);
        game::utilityTick = game::UtilityTick;
    }
}

static void SyncScaffold() {
    // Scaffold (game_actions.hpp): level tick + action queue; disabling it or an invalid player cancels pending sequences.
    {
        static Module* sc = ModuleById("scaffold");
        static Module* cl = ModuleById("clutch");
        static int was = 0;
        auto& s = game::Scaffold();
        const bool on = sc && sc->enabled, clutch = cl && cl->enabled;
        const int state = on ? 2 : clutch ? 1 : 0;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            s.enabled = on;
            s.clutch = clutch; // Clutch: Scaffold's placement, only while falling off (game_actions.hpp)
            if (clutch) {
                auto x = Find(*cl, "fall_distance");
                s.clutchDrop = x ? (int)x->number : 3;
                s.clutchGhost = Flag(*cl, "ghost_place", true);
            }
            if (on) {
                auto n = [&](const char* id, int d) {
                    auto x = Find(*sc, id);
                    return x ? (int)x->number : d;
                };
                s.extend = n("extend", 1);
                s.placements = n("placements", 1);
                s.range = n("range", 1);
                s.delay = n("delay", 0);
                s.switchDelay = n("switch_delay", 50);
                s.lockY = Flag(*sc, "lock_y", false);
                s.ghost = Flag(*sc, "ghost_place", true);
            }
        }
        if (state != was && was) {
            game::ActionCancelRequest(game::kScaffold);
            s.hasY = false;
            s.placed = false;
            s.hasPlaced = false;
            s.active = false;
        }
        was = state;
        if (state) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::screenUtility = game::ActionGameUpdate;
                game::actionReceive = game::ActionReceive;
            }
        }
    }
}

static void SyncReplenish() {
    // Replenish (game_inventory.hpp): runs from the screen render and the inventory scheduler.
    {
        static Module* rp = ModuleById("replenish");
        const bool on = rp && rp->enabled;
        game::Replenish().enabled = on;
        if (on && game::InstallScreenHook(WriteLog) == 1) {
            game::inventoryScreen = game::InventoryFrame;
            game::inventoryReceive = game::InventoryReceive;
        }
    }
}

static void SyncNuker() {
    // Nuker (game_actions.hpp): level-tick subscriber.
    {
        static Module* ma = ModuleById("mine_aura");
        auto& a = game::MineAura();
        const bool on = ma && ma->enabled;
        {
            std::lock_guard<std::mutex> lock(a.guard);
            a.enabled = on;
            if (on) {
                auto x = Find(*ma, "max_blocks");
                a.maxBlocks = x ? (int)x->number : 3;
                auto r = Find(*ma, "range");
                a.range = r ? (float)r->number : 5.f;
            }
        }
        if (on) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
        }
    }
    {
        static Module* nuk = ModuleById("nuker");
        auto& nk = game::Nuker();
        const bool on = nuk && nuk->enabled;
        {
            std::lock_guard<std::mutex> lock(nk.guard);
            nk.enabled = on;
            if (on) {
                auto n = [&](const char* id, int d) {
                    auto x = Find(*nuk, id);
                    return x ? (int)(int32_t)(int64_t)x->number : d;
                };
                nk.radius = n("radius", 3);
                nk.perTick = n("breaks_per_tick", 8);
                nk.height = n("height", 1);
                nk.yRadius = n("y_radius", nk.radius);
                nk.noSwing = Flag(*nuk, "no_swing", false);
                nk.white = Flag(*nuk, "block_whitelist", false);
                nk.black = Flag(*nuk, "block_blacklist", false);
                nk.horizontal = Flag(*nuk, "horizontal_only", false);
                nk.yLimit = Flag(*nuk, "y_limit", false);
                {
                    auto md = Find(*nuk, "mode");
                    nk.onBreak = md && md->text == "On Break";
                }
                static TextCache white, black;
                if (TextChanged(white, Find(*nuk, "whitelisted_blocks"))) {
                    nk.whiteList = SplitList(white.text);
                }
                if (TextChanged(black, Find(*nuk, "blacklisted_blocks"))) {
                    nk.blackList = SplitList(black.text);
                }
            }
        }
        if (on) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
        }
    }
}

static void SyncUtilities(const FrameOptions& frame) {
    SyncUtilityTicks(frame);
    SyncScaffold();
    SyncReplenish();
    SyncNuker();
}
