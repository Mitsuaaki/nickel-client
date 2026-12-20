// Player modules, inventory actions and item profiles.
#pragma once

static void SyncPlayerTick(const FrameOptions& frame, HookRequests& hooks) {
    // Player modules (game_player.hpp): Fast Use, Item Use Delay Fix, Auto Respawn, Fast Eat, Anti AFK,
    // No Server Rotation, Anti Debuff, Auto Tool.
    {
        auto& s = game::Players();
        static Module* fu = ModuleById("fast_use");
        static Module* iu = ModuleById("item_use_delay_fix");
        static Module* ar = ModuleById("auto_respawn");
        static Module* fe = ModuleById("fast_eat");
        static Module* afk = ModuleById("anti_afk");
        static Module* nr = ModuleById("no_server_rotation");
        static Module* ad = ModuleById("anti_debuff");
        static Module* at = ModuleById("auto_tool");
        bool tick = false;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            auto& use=game::fastUseOptions;
            if(ModuleEnabled(fu)){
                use.delay=std::clamp(int(SettingNumber(*fu,"use_interval",0)),0,500);
                use.rod=std::clamp(int(SettingNumber(*fu,"rod_interval",0)),0,500);
                use.food=Flag(*fu,"keep_food",false);
                use.draw=Flag(*fu,"keep_draw",false);
            }
            use.enabled=ModuleEnabled(fu);
            s.respawn = ModuleEnabled(ar);
            if (s.respawn) {
                if (auto v = Find(*ar, "delay")) {
                    s.respawnDelay = (float)v->number;
                }
                tick = true;
            }
            static Module* bow = ModuleById("fast_bow");
            s.bowSpeed = 0;
            if (ModuleEnabled(bow) && !frame.ui.MenuOpen() && frame.ui.GameplayAllowed()) {
                if (auto v = Find(*bow, "speed")) {
                    s.bowSpeed = std::clamp(int(v->number), 2, 10);
                }
                s.bowRapid = Flag(*bow, "rapid_fire", false);
                if (auto v = Find(*bow, "release_after")) {
                    s.bowRelease = std::clamp((float)v->number, 150.f, 1000.f);
                }
                tick = true;
            }
            s.fastEat = ModuleEnabled(fe);
            if (s.fastEat) {
                if (auto v = Find(*fe, "speed")) {
                    s.eatSpeed = (int)v->number;
                }
                tick = true;
            }
            s.afk = ModuleEnabled(afk);
            if (s.afk) {
                if (auto v = Find(*afk, "delay")) {
                    s.afkDelay = (float)v->number;
                }
                s.afkJump = Flag(*afk, "jump", true);
                s.afkSwing = Flag(*afk, "swing", true);
                s.afkRotate = Flag(*afk, "rotate", false);
                tick = true;
            }
            s.noRotation = ModuleEnabled(nr);
            s.debuff = ModuleEnabled(ad);
            if (s.debuff) {
                static const char* names[14] = {"Blindness",
                                                "Nausea",
                                                "Slowness",
                                                "Wither",
                                                "Mining Fatigue",
                                                "Instant Damage",
                                                "Darkness",
                                                "Poison",
                                                "Fatal Poison",
                                                "Weakness",
                                                "Hunger",
                                                "Levitation",
                                                "Slow Falling",
                                                "Bad Omen"};
                static const int ids[14] = {15, 9, 2, 20, 4, 7, 30, 19, 25, 18, 17, 24, 27, 28};
                static TextCache effects;
                if (TextChanged(effects, Find(*ad, "effects"))) {
                    const auto picked = SplitList(effects.text);
                    s.effects.clear();
                    for (int i = 0; i < 14; ++i) {
                        if (std::find(picked.begin(), picked.end(), names[i]) != picked.end()) {
                            s.effects.insert(ids[i]);
                        }
                    }
                }
            }
            s.tool = ModuleEnabled(at);
            if (s.tool) {
                if (auto v = Find(*at, "minimum_destroy_progress")) {
                    s.toolMin = (float)v->number / 100.f;
                }
                s.toolBack = Flag(*at, "switch_back", true);
                // Rebuilt only when the item profiles with a custom speed differ from the copy.
                size_t n = 0;
                bool same = true;
                for (auto& p : itemProfiles) {
                    if (p.customSpeed) {
                        same = same && n < s.profiles.size() && s.profiles[n].name == p.name
                               && s.profiles[n].items == p.items && s.profiles[n].blocks == p.blocks
                               && s.profiles[n].speed == p.speed;
                        ++n;
                    }
                }
                if (!same || n != s.profiles.size()) {
                    s.profiles.clear();
                    for (auto& p : itemProfiles) {
                        if (p.customSpeed) {
                            s.profiles.push_back({p.name, p.items, p.blocks, p.speed});
                        }
                    }
                }
                tick = true;
            } else if (s.wasTool) {
                tick = true;
            }
        }
        game::Rotations().enabled[game::kRotAntiAfk] = ModuleEnabled(afk);
        if (ModuleEnabled(afk) && Flag(*afk, "rotate", false)) {
            hooks.wantRotations = true;
        }
        if (ModuleEnabled(afk) && Flag(*afk, "jump", true)) {
            hooks.wantRotations = true;
        }
        if (ModuleEnabled(fu)) {
            game::InstallFastUseHook(WriteLog);
        }
        {
            static bool was = false;
            const bool want = ModuleEnabled(iu);
            if (want != was) {
                if (game::PatchUseDelay(want, WriteLog) == 1) {
                    was = want;
                }
            }
        }
        if (ModuleEnabled(nr) || ModuleEnabled(ad)) {
            game::playerReceive = PlayerReceives;
            if (game::InstallEvents(WriteLog) == 1 && game::InstallReceiveHooks(WriteLog) == 1) {
                game::receiveUtility = game::UtilityReceive;
            }
        }
        if (ModuleEnabled(at)) {
            game::InstallBlockActionHooks(WriteLog);
            game::autoToolDestroy = game::AutoToolDestroy;
        }
        if (tick || ModuleEnabled(at)) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
        }
    }
}

static void SyncInventoryEquipment(const FrameOptions& frame) {
    // Auto Totem / Auto Armor (game_player.hpp): per-frame work through the inventory scheduler.
    {
        auto& m = game::InvMods();
        static Module* tt = ModuleById("auto_totem");
        static Module* aa = ModuleById("auto_armor");
        const bool t = tt && tt->enabled, a = aa && aa->enabled;
        {
            std::lock_guard<std::mutex> lock(m.guard);
            m.totem = t;
            m.armor = a;
            if (t) {
                if (auto v = Find(*tt, "delay")) {
                    m.totemDelay = (int)v->number;
                }
                m.spoof = Flag(*tt, "spoof_inventory", true);
            }
            if (a) {
                if (auto v = Find(*aa, "delay")) {
                    m.armorLow = (float)v->number;
                    m.armorHigh = (float)atof(v->text.c_str());
                    if (m.armorHigh < m.armorLow) {
                        m.armorHigh = m.armorLow;
                    }
                }
                auto md = Find(*aa, "mode");
                m.armorMode = md && md->text == "Always" ? 1 : 0;
            }
        }
        static Module* quick = ModuleById("quick_totem");
        if (!ModuleEnabled(quick) || frame.ui.MenuOpen()) {
            game::quickTotemUntil = 0;
            auto& inventory = game::InvMods();
            std::lock_guard<std::mutex> guard(inventory.guard);
            inventory.quick = {};
        }
        if (t || a || ModuleEnabled(quick)) {
            game::inventoryModulesFrame = PlayerInventoryFrames;
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::inventoryScreen = game::InventoryFrame;
                game::screenUtility = game::ActionGameUpdate;
                game::actionReceive = game::ActionReceive;
            }
            game::inventoryReceive = game::InventoryReceive;
            if (game::InstallEvents(WriteLog) == 1 && game::InstallReceiveHooks(WriteLog) == 1) {
                game::receiveUtility = game::UtilityReceive;
            }
        }
    }
}

static void SyncContainerTransfers() {
    // Player group B (player/inventory_transfers.hpp): Chest Stealer, Chest Filler, Inventory Manager, Auto Refill.
    {
        auto& s = game::PlayerB();
        static Module* cs = ModuleById("chest_stealer");
        static Module* cf = ModuleById("chest_filler");
        static Module* im = ModuleById("inventory_manager");
        static Module* ar = ModuleById("auto_refill");
        auto range = [](Module* x, const char* id, float* lo, float* hi) {
            if (auto v = Find(*x, id)) {
                *lo = (float)v->number;
                *hi = v->kind == "range" ? (float)atof(v->text.c_str()) : *lo;
                if (*hi < *lo) {
                    *hi = *lo;
                }
            }
        };
        auto list = [](Module* x, const char* id, TextCache& cache, std::set<std::string>* out) {
            if (TextChanged(cache, Find(*x, id))) {
                const auto items = SplitList(cache.text);
                *out = std::set<std::string>(items.begin(), items.end());
            }
        };
        static TextCache ignoredText, keptText, dumpedText, dropText, refillText;
        auto num = [](Module* x, const char* id, int d) {
            auto v = Find(*x, id);
            return v ? (int)v->number : d;
        };
        auto text = [](Module* x, const char* id) {
            auto v = Find(*x, id);
            return v ? v->text : std::string();
        };
        {
            std::lock_guard<std::recursive_mutex> lock(s.guard);
            if (ModuleEnabled(cs)) {
                auto& k = s.stealCfg;
                range(cs, "delay", &k.delayLo, &k.delayHi);
                range(cs, "start_delay", &k.startLo, &k.startHi);
                k.order = text(cs, "order") == "Slot" ? 1 : 0;
                k.autoClose = Flag(*cs, "auto_close", true);
                k.skipMenus = Flag(*cs, "skip_menus", true);
                k.onlyUseful = Flag(*cs, "only_useful", false);
                list(cs, "ignored_items", ignoredText, &k.ignored);
                k.utility = Flag(*cs, "utility_containers", false);
                k.mount = Flag(*cs, "mount_inventories", false);
            }
            if (ModuleEnabled(cf)) {
                auto& k = s.fillCfg;
                range(cf, "delay", &k.delayLo, &k.delayHi);
                range(cf, "start_delay", &k.startLo, &k.startHi);
                k.order = text(cf, "order") == "Slot" ? 1 : 0;
                k.autoClose = Flag(*cf, "auto_close", true);
                k.skipMenus = Flag(*cf, "skip_menus", true);
                k.keepHotbar = Flag(*cf, "keep_hotbar", true);
                const std::string md = text(cf, "mode");
                k.mode = md == "Except Kept" ? 1 : (md == "Only Dumped" ? 2 : 0);
                list(cf, "kept_items", keptText, &k.kept);
                list(cf, "dumped_items", dumpedText, &k.dumped);
                k.utility = Flag(*cf, "utility_containers", false);
            }
            if (ModuleEnabled(im)) {
                auto& k = s.managerCfg;
                k.mode = text(im, "mode") == "Always" ? 1 : 0;
                k.delay = num(im, "delay", 100);
                k.sword = num(im, "preferred_sword_slot", 1);
                k.pick = num(im, "preferred_pickaxe_slot", 2);
                k.axe = num(im, "preferred_axe_slot", 3);
                range(im, "preferred_block_slots", &k.blockLo, &k.blockHi);
                list(im, "droppable_items", dropText, &k.drop);
                k.food = Flag(*im, "drop_food", false);
                k.useless = Flag(*im, "drop_useless_items", false);
            }
            if (ModuleEnabled(ar)) {
                auto& k = s.refillCfg;
                list(ar, "items", refillText, &k.items);
                k.mode = text(ar, "mode") == "Always" ? 1 : 0;
                k.close = Flag(*ar, "close_inventory", false);
                range(ar, "delay", &k.delayLo, &k.delayHi);
                range(ar, "slots", &k.slotsLo, &k.slotsHi);
            }
        }
        game::PlayerBEnable(ModuleEnabled(cs), ModuleEnabled(cf), ModuleEnabled(im), ModuleEnabled(ar));
        if (ModuleEnabled(cs) || ModuleEnabled(cf) || ModuleEnabled(im) || ModuleEnabled(ar)) {
            game::inventoryModulesFrame = PlayerInventoryFrames;
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::inventoryScreen = game::InventoryFrame;
            }
            game::inventoryReceive = game::InventoryReceive;
            game::playerReceive = PlayerReceives;
            if (game::InstallEvents(WriteLog) == 1 && game::InstallReceiveHooks(WriteLog) == 1) {
                game::receiveUtility = game::UtilityReceive;
            }
        }
        if ((ModuleEnabled(cs) || ModuleEnabled(cf)) && game::InstallSendHook(WriteLog) == 1) {
            game::sendPlayer = PlayerInventorySend;
        }
    }
}

static void SyncInventoryTweaks() {
    static Module* tweaks = ModuleById("inventory_tweaks");
    const bool enabled = ModuleEnabled(tweaks);
    namespace iv = nickel::tweaks;
    inventoryui::saveLocks();
    static iv::Config keys;
    static unsigned revision = 0;
    if (enabled && revision != settingsRevision) {
        revision = settingsRevision;
        keys.sweep = Flag(*tweaks, "sweep", true);
        keys.merge = Flag(*tweaks, "merge_stacks", true);
        keys.match = Flag(*tweaks, "matching", true);
        keys.drop = Flag(*tweaks, "drop_matching", true);
        keys.protectHotbar = Flag(*tweaks, "protect_hotbar", false);
        keys.delay = std::clamp(int(SettingNumber(*tweaks, "delay", 40)), 0, 250);
        keys.hold = std::clamp(int(SettingNumber(*tweaks, "drop_hold", 300)), 0, 1000);
        keys.adaptive = Flag(*tweaks, "adaptive", true);
        keys.highlight = Flag(*tweaks, "highlight", true);
        keys.feedback = Flag(*tweaks, "feedback", true);
        keys.locks = Flag(*tweaks, "locks", true);
        keys.bindings = iv::defaults;
        for (const auto& setting : tweaks->settings) {
            const auto index = iv::bindingIndex(setting.id);
            if (index < keys.bindings.size()) keys.bindings[index] = inventoryui::code(setting);
        }
        if (!keys.sweep) keys.bindings[size_t(iv::Gesture::Sweep)] = 0;
        if (!keys.match) keys.bindings[size_t(iv::Gesture::Matching)] = 0;
        if (!keys.drop) keys.bindings[size_t(iv::Gesture::Drop)] = 0;
        if (!keys.locks) keys.bindings[size_t(iv::Gesture::Lock)] = 0;
    }
    const bool ready = enabled && game::InstallScreenHook(WriteLog) == 1 && game::InstallControlHook(WriteLog) == 1
        && game::InstallEvents(WriteLog) == 1 && game::InstallReceiveHooks(WriteLog) == 1
        && game::InstallSendHook(WriteLog) == 1;
    if (!ready && game::InvTweaks().enabled) game::IvResetWindow();
    game::SetInvTweaks(ready, keys);
    game::observeInventoryCell.store(ready ? game::IvCaptureCell : nullptr, std::memory_order_release);
    if (ready) {
        game::playerReceive = PlayerReceives;
        game::receiveUtility = game::UtilityReceive;
        game::sendPlayer = PlayerInventorySend;
        game::inventoryModulesFrame = PlayerInventoryFrames;
        game::inventoryScreen = game::InventoryFrame;
    }
}

static void SyncInventory(const FrameOptions& frame, HookRequests& hooks) {
    SyncInventoryTweaks();
    SyncPlayerTick(frame, hooks);
    SyncInventoryEquipment(frame);
    SyncContainerTransfers();
}
