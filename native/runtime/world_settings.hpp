// Schematics, waypoints, block interaction and player actions.
#pragma once

static void SyncSchematics(const FrameOptions& frame, HookRequests& hooks) {
    // Schematics (game_schematic.hpp): the .schem command is always available in a world; settings come from the
    // SCHEMATICS section; placement uses the held right click.
    {
        game::actionLog = WriteLog;
        auto& sc = game::Schematics();
        {
            std::lock_guard<std::recursive_mutex> lock(sc.guard);
            sc.hidePlaced = schematicOptions[0].value;
            sc.outline = schematicOptions[1].value;
            sc.info = schematicOptions[2].value;
            sc.autoPlace = schematicOptions[3].value;
            sc.ghost = schematicOptions[4].value;
            sc.restock = sc.autoPlace && !sc.ghost && schematicOptions[5].value;
            sc.range = schematicRange;
            sc.delay = schematicDelay;
            sc.perTick = schematicPerTick;
            if (sc.autoPlace && sc.ghost && !sc.list.empty()) {
                hooks.wantActions = true; // Ghost place: every block is an action sequence
            }
        }
        sc.rightHeld = frame.ui.UseHeld();
        if (sc.restock && (game::InstallScreenHook(WriteLog)!=1 || game::InstallEvents(WriteLog)!=1 ||
            game::InstallReceiveHooks(WriteLog)!=1 || game::InstallSendHook(WriteLog)!=1)) sc.restock=false;
        if (sc.restock) {
            game::inventoryScreen=game::InventoryFrame;
            game::receiveUtility=game::UtilityReceive;
            game::inventoryReceive=game::InventoryReceive;
        }
        {
            game::Context k{};
            if (game::Local(&k)) {
                static bool wired = false;
                if (!wired && game::InstallSendHook(WriteLog) == 1 && game::InstallMapHooks(WriteLog) == 1) {
                    wired = true;
                    game::scriptSend = ScriptsSend;
                    game::chatCommand = ScriptsChatCommand;
                    game::sendUtility = game::UtilitySend;
                    game::utilityTick = game::UtilityTick;
                    game::schematicSetBlock = game::SchematicSetBlock;
                    game::schematicPrep = game::ScRenderGuarded;
                    if (game::InstallBlockActionHooks(WriteLog) == 1) {
                        game::buildCancel = BuildCancels;
                    }
                    game::InstallWorldHook(WriteLog);
                }
            }
        }
    }
}

static void SyncBaseFinder(const FrameOptions& frame) {
    // Base Finder (game_base_finder.hpp): level tick and changed sub-chunks.
    {
        static Module* bf = ModuleById("base_finder");
        auto& s = game::BaseFinder();
        const bool on = bf && bf->enabled;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            auto& c = s.cfg;
            c.enabled = on;
            if (on) {
                static const char* names[12] = {"Storage",
                                                "Amethyst",
                                                "Light Sources",
                                                "Utility Blocks",
                                                "Building Blocks",
                                                "Farms And Redstone",
                                                "Valuables",
                                                "Decoration",
                                                "Portals And Obsidian",
                                                "Underground",
                                                "Out Of Place",
                                                "Custom"};
                auto sig = Find(*bf, "signals");
                const auto picked = SplitList(sig ? sig->text : std::string());
                for (int i = 0; i < 12; ++i) {
                    c.signals[i] = std::find(picked.begin(), picked.end(), names[i]) != picked.end();
                }
                {
                    auto list = Find(*bf, "custom_blocks");
                    c.custom.clear();
                    if (list) {
                        for (auto& e : SplitList(list->text)) {
                            if (!e.empty()) {
                                c.custom.push_back(e.find(':') == std::string::npos ? "minecraft:" + e : e);
                            }
                        }
                    }
                }
                if (auto v = Find(*bf, "base_score")) {
                    c.baseScore = (int)v->number;
                }
                if (auto v = Find(*bf, "stash_storage")) {
                    c.stash = (int)v->number;
                }
                c.skipNatural = Flag(*bf, "skip_natural_structures", true);
                c.notify = Flag(*bf, "notify", true);
                c.autoWaypoint = Flag(*bf, "auto_waypoint", false);
                c.chunkAges = Flag(*bf, "chunk_ages", false);
                c.trails = Flag(*bf, "trails", true);
                if (auto v = Find(*bf, "trail_length")) {
                    c.trailLength = (int)v->number;
                }
            }
        }
        static bool waypointsShown = false; // Auto Waypoint has switched Waypoints on since it was activated
        if (!on || !Flag(*bf, "auto_waypoint", false)) {
            waypointsShown = false;
        }
        if (on) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
            game::baseSetBlock = game::BaseFinderSetBlock;
            // Auto Waypoint: appends a "Name x y z dimension" entry to the Waypoints module.
            std::vector<std::array<int, 4>> req;
            std::vector<std::string> names;
            {
                std::lock_guard<std::mutex> lock(s.guard);
                req.swap(s.waypointRequests);
                names.swap(s.waypointNames);
            }
            if (!req.empty()) {
                static Module* wp = ModuleById("waypoints");
                if (wp) {
                    for (auto& entrySetting : wp->settings) {
                        if (entrySetting.id == "entries") {
                            auto* entries = &entrySetting;
                            static const char* dims[3] = {"overworld", "nether", "end"};
                            for (size_t i = 0; i < req.size() && i < names.size(); ++i) {
                                std::string line = names[i];
                                for (auto& ch : line) {
                                    if (ch == ',') {
                                        ch = ' ';
                                    }
                                }
                                line += " " + std::to_string(req[i][0]) + " " + std::to_string(req[i][1]) + " "
                                        + std::to_string(req[i][2]) + " " + dims[std::clamp(req[i][3], 0, 2)];
                                if (!entries->text.empty()) {
                                    entries->text += ",";
                                }
                                entries->text += line;
                            }
                            if (!waypointsShown) { // the marks are only drawn while Waypoints is on, as in Death Pos
                                waypointsShown = true;
                                wp->enabled = true;
                            }
                            frame.ui.Persist(*wp, entries);
                            frame.ui.Persist(*wp);
                        }
                    }
                }
            }
        }
    }
}

static void SyncDeathPosition(const FrameOptions& frame) {
    // Death Pos: when the local player's health drops to 0, a "Death dd/mm hh:mm x y z dimension" entry is added to the
    // Waypoints module (managed in its waypoint manager; Waypoints is turned on so the marker shows). Only the last
    // "Keep Last" death entries are kept.
    {
        static Module* dp = ModuleById("death_pos");
        static bool wasDead = true;
        game::Context c{};
        float h = 1;
        const bool dead = dp && dp->enabled && game::Local(&c) && game::PlayerHealth(c, &h) && h <= 0;
        if (dead && !wasDead) {
            float f[3];
            int dim = 0;
            static Module* wp = ModuleById("waypoints");
            if (wp && game::ReadVisualFeet(c, f)) {
                game::ReadDimension(&dim);
                static const char* dims[3] = {"overworld", "nether", "end"};
                SYSTEMTIME t{};
                GetLocalTime(&t);
                char name[32];
                wsprintfA(name, "Death %02d/%02d %02d:%02d", t.wDay, t.wMonth, t.wHour, t.wMinute);
                const int x = (int)std::floor(f[0]), y = (int)std::floor(f[1]), z = (int)std::floor(f[2]);
                Setting* entries = nullptr;
                for (auto& st : wp->settings) {
                    if (st.id == "entries") {
                        entries = &st;
                    }
                }
                if (entries) {
                    std::vector<std::string> kept, deaths;
                    for (auto& item : SplitList(entries->text)) {
                        (item.rfind("Death ", 0) == 0 ? deaths : kept).push_back(item);
                    }
                    deaths.push_back(std::string(name) + " " + std::to_string(x) + " " + std::to_string(y) + " "
                                     + std::to_string(z) + " " + dims[std::clamp(dim, 0, 2)] + " #ff4d4d");
                    auto keep = Find(*dp, "keep_last");
                    const size_t limit = (size_t)std::max(1.0, keep ? keep->number : 3.0);
                    if (deaths.size() > limit) {
                        deaths.erase(deaths.begin(), deaths.end() - (ptrdiff_t)limit);
                    }
                    std::string all;
                    for (auto& item : kept) {
                        if (!all.empty()) {
                            all += ",";
                        }
                        all += item;
                    }
                    for (auto& item : deaths) {
                        if (!all.empty()) {
                            all += ",";
                        }
                        all += item;
                    }
                    entries->text = all;
                    if (!wp->enabled) {
                        wp->enabled = true;
                    }
                    frame.ui.Persist(*wp, entries);
                    frame.ui.Persist(*wp);
                    if (Flag(*dp, "notify", true)) {
                        // The death screen hides a card: the chat keeps the line.
                        frame.ui.Notify("Death Pos",
                                        std::to_string(x) + " " + std::to_string(y) + " " + std::to_string(z), true);
                    }
                }
            }
        }
        wasDead = dead || !dp || !dp->enabled;
    }
}

static void SyncBedBreaker(HookRequests& hooks) {
    // Bed Breaker (game_bed_breaker.hpp): level tick, changed sub-chunks, action queue and rotations.
    {
        static Module* bb = ModuleById("bed_breaker");
        auto& s = game::BedBreaker();
        const bool on = bb && bb->enabled;
        game::Rotations().enabled[game::kRotBedBreaker] = on;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            auto& c = s.cfg;
            c.enabled = on;
            if (on) {
                if (auto v = Find(*bb, "range")) {
                    c.range = (float)v->number;
                }
                c.beds = Flag(*bb, "beds", true);
                c.cakes = Flag(*bb, "cakes", false);
                c.eggs = Flag(*bb, "dragon_eggs", false);
                c.custom = Flag(*bb, "custom", false);
                {
                    auto list = Find(*bb, "custom_blocks");
                    c.blocks.clear();
                    if (list) {
                        for (auto& e : SplitList(list->text)) {
                            if (!e.empty()) {
                                c.blocks.push_back(e);
                            }
                        }
                    }
                }
                c.through = Flag(*bb, "break_through", true);
                if (auto v = Find(*bb, "max_layers")) {
                    c.maxLayers = (int)v->number;
                }
                {
                    auto o = Find(*bb, "own_bed");
                    const std::string t = o ? o->text : "Both";
                    c.ownBed = t == "Color" ? 1 : t == "Spawn" ? 2 : t == "Off" ? 3 : 0;
                }
                if (auto v = Find(*bb, "spawn_radius")) {
                    c.spawnRadius = (int)v->number;
                }
                c.rotate = Flag(*bb, "rotate", true);
                c.silent = Flag(*bb, "silent_rotations", true);
                c.throughWalls = Flag(*bb, "through_walls", false);
                c.ghost = Flag(*bb, "ghost_switch", true);
                c.swing = Flag(*bb, "swing", true);
                c.outline = Flag(*bb, "outline", true);
                static Module* sc = ModuleById("scaffold");
                static Module* nk = ModuleById("nuker");
                static Module* rg = ModuleById("regen");
                c.othersOn = (sc && sc->enabled) || (nk && nk->enabled) || (rg && rg->enabled);
            }
        }
        if (on) {
            hooks.wantActions = true;
            hooks.wantRotations = true;
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
            game::bedSetBlock = game::BedBreakerSetBlock;
        }
    }
}

static void SyncPlayerActions(HookRequests& hooks) {
    // Player batch C (player/pearls_fishing_and_regen.hpp): Pearl Aimbot, Faster Inventory, Auto Fish, Regen.
    {
        static Module* pa = ModuleById("pearl_aimbot");
        static Module* fi = ModuleById("faster_inventory");
        static Module* af = ModuleById("auto_fish");
        static Module* rg = ModuleById("regen");
        static bool paWas = false, fiWas = false, afWas = false;
        bool tick = false, update = false, send = false, receive = false;
        game::playerCLog = WriteLog;
        // Pearl Aimbot: send + receive + level tick (Snap) + GameUpdate (Track); rotation module 25.
        {
            auto& s = game::PearlAim();
            const bool o = ModuleEnabled(pa);
            game::Rotations().enabled[game::kRotPearlAimbot] = o;
            if (o) {
                std::lock_guard<std::mutex> lock(s.guard);
                auto& k = s.cfg;
                auto md = Find(*pa, "mode");
                k.mode = md && md->text == "Track" ? 1 : 0;
                if (auto v = Find(*pa, "tracking_duration")) {
                    k.duration = (int)v->number;
                }
                if (auto v = Find(*pa, "smoothing")) {
                    k.smoothing = (float)v->number;
                }
                k.vertical = Flag(*pa, "vertical", true);
                k.closest = Flag(*pa, "closest_point", true);
                if (auto v = Find(*pa, "multipoint_horizontal")) {
                    k.mpH = (int)v->number;
                }
                if (auto v = Find(*pa, "multipoint_vertical")) {
                    k.mpV = (int)v->number;
                }
                k.silent = Flag(*pa, "silent", false);
                if (auto v = Find(*pa, "max_distance")) {
                    k.maxDistance = (float)v->number;
                }
            }
            if (o != paWas) {
                game::PearlAimReset();
            }
            paWas = o;
            s.enabled = o;
            if (o) {
                tick = update = send = receive = true;
                hooks.wantRotations = true;
            }
        }
        // Faster Inventory: send + receive + GameUpdate (the GameUpdate part keeps running after it is turned off).
        {
            auto& s = game::FasterInv();
            const bool o = ModuleEnabled(fi);
            if (o && !fiWas) {
                game::FasterInvActivate();
            }
            fiWas = o;
            s.enabled = o;
            static bool used = false;
            if (o) {
                used = true;
            }
            if (o) {
                send = receive = true;
            }
            if (used) {
                update = true;
            }
        }
        // Auto Fish: receive (ActorEvent) + level tick + GameUpdate; action module 25; suffix = catches.
        {
            auto& s = game::AutoFish();
            const bool o = ModuleEnabled(af);
            if (o) {
                std::lock_guard<std::mutex> lock(s.guard);
                auto& k = s.cfg;
                auto range = [&](const char* id, float* low, float* high) {
                    if (auto r = Find(*af, id)) {
                        *low = (float)r->number;
                        *high = r->kind == "range" ? (float)atof(r->text.c_str()) : *low;
                    }
                };
                range("reel_delay", &k.reelLow, &k.reelHigh);
                k.recast = Flag(*af, "recast", true);
                range("recast_delay", &k.recastLow, &k.recastHigh);
                k.motion = Flag(*af, "motion_detection", true);
                k.onGround = Flag(*af, "recast_on_ground", false);
                if (auto v = Find(*af, "ground_time")) {
                    k.groundTime = (int)v->number;
                }
                k.onEntity = Flag(*af, "recast_on_entity", false);
                k.swap = Flag(*af, "swap_to_rod", false);
            }
            if (o && !afWas) {
                game::AutoFishReset(false);
            }
            if (!o && afWas) {
                game::AutoFishReset(true);
            }
            afWas = o;
            s.enabled = o;
            if (o) {
                tick = update = receive = true;
                hooks.wantActions = true;
            }
        }
        // Regen: level tick (keeps running after it is turned off for the cleanup) + SubChunkSetBlock + receive (Steal)
        // + action queue (module 26) + rotations (module 26).
        {
            auto& s = game::Regen();
            const bool o = ModuleEnabled(rg);
            game::Rotations().enabled[game::kRotRegen] = o;
            static bool used = false;
            if (o) {
                used = true;
            }
            {
                std::lock_guard<std::mutex> lock(s.guard);
                auto& k = s.cfg;
                k.enabled = o;
                if (o) {
                    if (auto v = Find(*rg, "range")) {
                        k.range = (float)v->number;
                    }
                    auto tm = Find(*rg, "target_mode");
                    k.targetMode = tm && tm->text == "Switch" ? 1 : 0;
                    k.uncover = Flag(*rg, "uncover", true);
                    if (auto v = Find(*rg, "uncover_range")) {
                        k.uncoverRange = (int)v->number;
                    }
                    auto am = Find(*rg, "absorption_mode");
                    k.absorptionMode = !am || am->text == "Stop" ? 0 : (am->text == "Queue" ? 1 : 2);
                    if (auto v = Find(*rg, "queue_threshold")) {
                        k.queueThreshold = (float)v->number / 100.f;
                    }
                    if (auto v = Find(*rg, "absorption_cap")) {
                        k.absorptionCap = (int)v->number;
                    }
                    k.rotate = Flag(*rg, "rotate", true);
                    k.silent = Flag(*rg, "silent_rotations", true);
                    k.ghost = Flag(*rg, "ghost_switch", true);
                    k.swing = Flag(*rg, "swing", true);
                    k.outline = Flag(*rg, "outline", true);
                    k.steal = Flag(*rg, "steal", false);
                    static Module* sc = ModuleById("scaffold");
                    static Module* nk = ModuleById("nuker");
                    k.othersOn = (sc && sc->enabled) || (nk && nk->enabled);
                    k.profiles.clear();
                    for (auto& p : itemProfiles) {
                        if (p.customSpeed) {
                            k.profiles.push_back({p.name, p.items, p.blocks, p.speed});
                        }
                    }
                }
            }
            if (o) {
                receive = true;
                hooks.wantActions = true;
                hooks.wantRotations = true;
            }
            if (used) {
                tick = true;
                game::InstallMapHooks(WriteLog);
                game::regenSetBlock = game::RegenSetBlock;
            }
        }
        if (tick) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
            game::playerTickC = game::PlayerCTick;
        }
        if (update && game::InstallFreeLookHooks(WriteLog) == 1) {
            game::combatGameUpdate = CombatGameUpdates;
        }
        if (send && game::InstallSendHook(WriteLog) == 1) {
            game::playerSendC = game::PlayerCSend;
            game::sendUtility = game::UtilitySend;
        }
        if (receive) {
            game::playerReceiveC = game::PlayerCReceive;
            if (game::InstallEvents(WriteLog) == 1 && game::InstallReceiveHooks(WriteLog) == 1) {
                game::receiveUtility = game::UtilityReceive;
            }
        }
    }
}

static void SyncActionHooks(HookRequests& hooks) {
    if (hooks.wantRotations || ScriptsWantRotations() || (game::AutoClicker().enabled && game::AutoClicker().jitter)) {
        AttachRotations();
    }
    if (hooks.wantActions && game::InstallScreenHook(WriteLog) == 1) {
        game::screenUtility = game::ActionGameUpdate;
        game::actionReceive = game::ActionReceive;
    }
}

static void SyncWorldActions(const FrameOptions& frame, HookRequests& hooks) {
    SyncSchematics(frame, hooks);
    SyncBaseFinder(frame);
    SyncDeathPosition(frame);
    SyncBedBreaker(hooks);
    SyncPlayerActions(hooks);
    SyncActionHooks(hooks);
}
