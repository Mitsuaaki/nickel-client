// Input settings, team filters and combat callbacks.
#pragma once

static void SyncAutoClicker(const FrameOptions& frame, HookRequests& hooks) {
    // Auto Clicker (game_combat.hpp): settings are read here, clicks happen in the screen render (ScreenViewRenderEvent).
    {
        static Module* ac = ModuleById("auto_clicker");
        auto& s = game::AutoClicker();
        const bool on = ac && ac->enabled;
        bool changed = false;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            changed = s.enabled != on;
            s.enabled = on;
            if (on) {
                auto pick = [&](const char* id) {
                    auto st = Find(*ac, id);
                    return st ? st->text : std::string();
                };
                s.hold = Flag(*ac, "hold", true);
                s.pauseUse = Flag(*ac, "pause_use", false);
                s.breakBlocks = Flag(*ac, "break_blocks", true);
                s.weaponsOnly = Flag(*ac, "weapons_only", false);
                s.inventory = Flag(*ac, "inventory", false);
                s.jitter = Flag(*ac, "jitter", false);
                if (auto r = Find(*ac, "clicks_per_second")) {
                    s.low = (float)r->number;
                    s.high = r->text.empty() ? s.low : (float)atof(r->text.c_str());
                }
                if (auto j = Find(*ac, "jitter_strength")) {
                    s.jitterStrength = (float)j->number;
                }
                s.mode = pick("mode") == "Packet-Based" ? 1 : 0;
                const std::string rz = pick("randomization");
                s.randomization = rz == "Extra+" ? 2 : rz == "Extra" ? 1 : 0;
            }
            if (changed) {
                game::AutoClickerReset(s);
            }
        }
        // Weapons of the item profiles, for the Weapons Only option of every module. A profile without items stands
        // for the items whose identifier contains its name.
        static double nextProfiles = 0;
        if (frame.time >= nextProfiles) {
            nextProfiles = frame.time + 1;
            std::vector<std::string> weapons, names;
            for (auto& prof : itemProfiles) {
                if (prof.weapon) {
                    if (prof.items.empty()) {
                        names.push_back(game::BareItemName(prof.name));
                    }
                    for (auto& it : prof.items) {
                        weapons.push_back(it);
                    }
                }
            }
            auto& cs = game::Combat();
            std::lock_guard<std::mutex> lock(cs.guard);
            cs.weaponItems = std::move(weapons);
            cs.weaponNames = std::move(names);
        }
        if (on) {
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::combatScreen = CombatScreens;
                hooks.wantRotations = true;
            }
        }
    }
}

static void SyncRightClicker() {
    // Right Clicker (game_combat.hpp): GameUpdate hook #30 plus the item-use delay reader (game function at RVA 0x65c0c40).
    {
        static Module* rc = ModuleById("right_clicker");
        auto& s = game::RightClicker();
        const bool on = rc && rc->enabled;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            if (s.enabled != on) {
                game::RightClickerReset(s);
            }
            s.enabled = on;
            if (on) {
                auto pick = [&](const char* id) {
                    auto st = Find(*rc, id);
                    return st ? st->text : std::string();
                };
                if (auto d = Find(*rc, "delay")) {
                    s.delayMs = (int)d->number;
                }
                if (auto d = Find(*rc, "start_delay")) {
                    s.startDelay = (int)d->number;
                }
                const std::string rz = pick("randomization");
                s.randomization = rz == "Extra+" ? 2 : rz == "Extra" ? 1 : 0;
                s.onlyHolding = Flag(*rc, "only_when_holding", true);
                s.blocksOnly = Flag(*rc, "blocks_only", true);
                s.preserve = Flag(*rc, "keep_held", false);
                s.useWhite = Flag(*rc, "item_whitelist", false);
                s.useBlack = Flag(*rc, "item_blacklist", false);
                s.white = SplitList(pick("whitelist"));
                s.black = SplitList(pick("blacklist"));
            }
        }
        if (on) {
            if (game::InstallFreeLookHooks(WriteLog) == 1) {
                game::combatGameUpdate = CombatGameUpdates;
            }
            if (game::InstallFastUseHook(WriteLog) == 1) {
                game::useDelayHook = game::RightClickerUseDelay;
            }
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::combatScreen = CombatScreens;
            }
        }
    }
}

static void SyncAutoEat() {
    // Auto Eat (movement/path_finder_and_pearl_chaser.hpp): GameUpdate hook #30; the screen hook tells it when an interface is open.
    {
        static Module* ae = ModuleById("auto_eat");
        auto& s = game::AutoEat();
        const bool on = ae && ae->enabled;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            s.enabled = on;
            if (on) {
                s.onHunger = Flag(*ae, "on_hunger", true);
                s.onHealth = Flag(*ae, "on_health", false);
                if (auto v = Find(*ae, "hunger")) {
                    s.hunger = (float)v->number;
                }
                if (auto v = Find(*ae, "health")) {
                    s.health = (float)v->number;
                }
            }
        }
        if (on) {
            if (game::InstallFreeLookHooks(WriteLog) == 1) {
                game::combatGameUpdate = CombatGameUpdates;
            }
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::combatScreen = CombatScreens;
            }
        }
    }
}

static void SyncClickAssist() {
    // Click Assist (game_combat.hpp): GameUpdate hook #30.
    {
        static Module* ca = ModuleById("click_assist");
        auto& s = game::ClickAssist();
        const bool on = ca && ca->enabled;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            if (s.enabled != on) {
                game::ClickAssistReset(s);
            }
            s.enabled = on;
            if (on) {
                if (auto v = Find(*ca, "chance")) {
                    s.chance = (int)v->number;
                }
                if (auto v = Find(*ca, "extra_clicks")) {
                    s.extra = (int)v->number;
                }
                if (auto r = Find(*ca, "delay")) {
                    s.low = (float)r->number;
                    s.high = r->text.empty() ? s.low : (float)atof(r->text.c_str());
                }
                s.blocks = Flag(*ca, "blocks", false);
            }
        }
        if (on) {
            if (game::InstallFreeLookHooks(WriteLog) == 1) {
                game::combatGameUpdate = CombatGameUpdates;
            }
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::combatScreen = CombatScreens;
            }
        }
    }
}

static void SyncTeams() {
    // Teams: the rules shared by every combat target filter (Kill Aura, Trigger Bot, Aim Assist, Hitbox, Piercing...).
    {
        static Module* teamsM = ModuleById("teams");
        nickel::visual::TeamRules rules = TeamRulesOf(teamsM);
        auto& t = game::CombatTargetRules();
        std::lock_guard<std::mutex> lock(t.guard);
        t.teams = std::move(rules);
    }
}

static void SyncTriggerBot() {
    // Trigger Bot (game_combat.hpp): screen render (ScreenViewRenderEvent); Teams rules filter the target.
    {
        static Module* tb = ModuleById("trigger_bot");
        auto& s = game::TriggerBot();
        const bool on = tb && tb->enabled;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            if (s.enabled != on) {
                s.scheduled = false;
            }
            s.enabled = on;
            if (on) {
                s.hold = Flag(*tb, "hold_click", false);
                s.weaponsOnly = Flag(*tb, "weapons_only", false);
                s.playersOnly = Flag(*tb, "players_only", true);
                if (auto r = Find(*tb, "attacks_per_second")) {
                    s.low = (float)r->number;
                    s.high = r->text.empty() ? s.low : (float)atof(r->text.c_str());
                }
            }
        }
        if (on && game::InstallScreenHook(WriteLog) == 1) {
            game::combatScreen = CombatScreens;
        }
    }
}

static void SyncKillAura(HookRequests& hooks) {
    // Kill Aura (game_combat.hpp): GameUpdate hook #30, packet send (Teleport mode), rotation manager (Silent mode).
    {
        static Module* ka = ModuleById("kill_aura");
        auto& s = game::KillAura();
        const bool on = ka && ka->enabled;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            if (s.enabled != on) {
                if (on) {
                    game::KillAuraActivate(s);
                } else {
                    game::RotRelease(game::kRotKillAura);
                }
            }
            if (on) {
                auto& k = s.cfg;
                auto pick = [&](const char* id) {
                    auto st = Find(*ka, id);
                    return st ? st->text : std::string();
                };
                auto num = [&](const char* id, float d) {
                    auto st = Find(*ka, id);
                    return st ? (float)st->number : d;
                };
                const std::string mode = pick("mode");
                k.mode = mode == "Teleport" ? 2 : mode == "Silent" ? 1 : 0;
                if (auto r = Find(*ka, "attacks_per_second")) {
                    k.low = (float)r->number;
                    k.high = r->text.empty() ? k.low : (float)atof(r->text.c_str());
                }
                k.distance = num("distance", 3);
                k.aimRange = num("aim_range", 3);
                k.tpRange = num("teleport_range", 8);
                k.boxSize = num("box_size", 1);
                k.maxAngle = num("max_angle", 90);
                k.multi = Flag(*ka, "multi_targets", false);
                k.mouseDown = Flag(*ka, "require_mouse_down", false);
                k.weaponsOnly = Flag(*ka, "weapons_only", false);
                k.playersOnly = Flag(*ka, "players_only", false);
            }
            s.enabled = on;
        }
        game::Rotations().enabled[game::kRotKillAura] = on;
        if (on) {
            if (game::InstallFreeLookHooks(WriteLog) == 1) {
                game::combatGameUpdate = CombatGameUpdates;
            }
            if (game::InstallSendHook(WriteLog) == 1) {
                game::sendCombat = game::CombatSend;
            }
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::combatScreen = CombatScreens;
            }
            hooks.wantRotations = true;
        }
    }
}

static void SyncCritHelper() {
    static Module* helper = ModuleById("crit_helper");
    static Module* aura = ModuleById("kill_aura");
    static Module* bot = ModuleById("pvp_bot");
    static Module* mace = ModuleById("auto_mace");
    const bool active = helper && helper->enabled && !aura->enabled && !bot->enabled && !mace->enabled;
    const bool ready = active && game::InstallEvents(WriteLog) == 1 && game::InstallScreenHook(WriteLog) == 1 &&
                       game::InstallSendHook(WriteLog) == 1 && game::InstallFreeCameraHooks(WriteLog) == 1;
    if (ready) {
        game::combatCancel = CombatAttackCancel;
        game::critClick = game::CritArm;
        game::combatScreen = CombatScreens;
        game::screenUtility = game::ActionGameUpdate;
        game::actionCombatFrame = CombatActionFrames;
        game::observeCritMotion = game::CritMotion;
        game::sprintCritHelper = game::CritSprint;
    }
    game::ConfigureCritHelper(ready, ready && Flag(*helper, "players_only", true),
        ready ? unsigned(std::clamp(SettingNumber(*helper, "crit_wait", 200.f), 0.f, 250.f)) : 200u);
}

static void SyncCombat(const FrameOptions& frame, HookRequests& hooks) {
    static Module* sword=ModuleById("auto_sword");
    const bool chooseSword=ModuleEnabled(sword)&&!ModuleEnabled(ModuleById("auto_mace"))&&
                           !ModuleEnabled(ModuleById("pvp_bot"))&&game::InstallEvents(WriteLog)==1;
    game::selectSword.store(chooseSword?game::SelectHotbarSword:nullptr);
    SyncCritHelper();
    SyncAutoClicker(frame, hooks);
    SyncRightClicker();
    SyncAutoEat();
    SyncClickAssist();
    SyncTeams();
    SyncTriggerBot();
    SyncKillAura(hooks);
}
