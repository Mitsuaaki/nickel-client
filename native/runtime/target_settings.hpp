// Target selection, aim and placement settings.
#pragma once

static void SyncAimAssist(HookRequests& hooks) {
    // Aim Assist (game_aim_assist.hpp): GameUpdate hook #30, packet send (Bypass), rotation manager.
    {
        static Module* aa = ModuleById("aim_assist");
        auto& s = game::AimAssist();
        const bool on = ModuleEnabled(aa);
        {
            std::lock_guard<std::mutex> lock(s.guard);
            if (s.enabled != on) {
                if (on) {
                    game::AimAssistActivate(s);
                } else {
                    game::AimAssistReset(s);
                }
            }
            if (on) {
                auto& k = s.cfg;
                auto pick = [&](const char* id) {
                    auto st = Find(*aa, id);
                    return st ? st->text : std::string();
                };
                auto num = [&](const char* id, float d) {
                    auto st = Find(*aa, id);
                    return st ? (float)st->number : d;
                };
                const std::string mode = pick("mode");
                const bool natural = mode == "Silent Natural";
                k.mode = natural ? 3 : mode == "Lock On" ? 2 : mode == "Interpolate" ? 1 : 0;
                const std::string tm = pick("target_mode");
                k.targetMode = tm == "Switch" ? 1 : 0;
                const std::string sb = pick("sort_by");
                k.sortBy = sb == "Aim Angle" ? 2 : sb == "Hurt Time" ? 1 : 0;
                k.fov = num("fov", 40);
                k.distanceRange = Flag(*aa, "distance_range", true);
                k.distance = num("distance", 6);
                k.increasedFov = Flag(*aa, "increased_fov_while_locked", false);
                k.hSpeed = (int)std::lround(num("horizontal_speed", 50));
                k.vSpeed = (int)std::lround(num("vertical_speed", 50));
                k.smoothing = num("smoothing", 0.1f);
                k.multiPoint = Flag(*aa, "multi_point", false);
                k.mpH = (int)std::lround(num("multipoint_horizontal", 100));
                k.mpV = (int)std::lround(num("multipoint_vertical", 100));
                k.predict = (int)std::lround(num("predict", 0));
                k.stopAtHitbox = Flag(*aa, "stop_at_hitbox", false);
                k.holdClick = Flag(*aa, "hold_click", true);
                k.playersOnly = Flag(*aa, "players_only", true);
                k.vertical = Flag(*aa, "vertical", false);
                k.weaponsOnly = Flag(*aa, "weapons_only", false);
                k.throughWalls = Flag(*aa, "through_walls", true);
                k.silent = natural || Flag(*aa, "silent", false);
                s.bypass = !natural && Flag(*aa, "bypass", false);
                if (natural) {
                    k.responseMs = num("response", 120);
                    k.height = num("height", 70) * .01f;
                }
            }
            s.enabled = on;
        }
        game::Rotations().enabled[game::kRotAimAssist] = on;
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

static void SyncAutoAnchor() {
    // Auto Anchor (game_auto_anchor.hpp): placed respawn anchors charged with glowstone and detonated (action sequences)
    {
        static Module* aa = ModuleById("auto_anchor");
        auto& s = game::AutoAnchor();
        const bool on = aa && aa->enabled;
        s.ghost = Flag(*aa, "ghost_use", true);
        s.shield = Flag(*aa, "safe_anchor", false);
        if (auto d = Find(*aa, "switch_delay")) {
            s.switchDelay = (int)std::lround(d->number);
        }
        if (s.enabled != on) {
            s.enabled = on;
            s.resetPending = true;
        }
        if (on) {
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::screenUtility = game::ActionGameUpdate;
                game::actionCombatFrame = CombatActionFrames;
                game::actionReceive = game::ActionReceive;
            }
            if (game::InstallBlockActionHooks(WriteLog) == 1) {
                game::buildObserve = game::AutoAnchorBuildGuarded;
                game::buildCancel = BuildCancels;
            }
        }
    }
}

static void SyncCrouchReset() {
    // Auto Web (game_auto_web.hpp): a hotbar cobweb placed at the feet of nearby enemies (action sequences)
    // Auto Crouch Reset: our attack seen on packet send, sneak written on the input update
    {
        static Module* ac = ModuleById("auto_crouch_reset");
        auto& s = game::AutoCrouch();
        const bool on = ac && ac->enabled;
        if (ac) {
            if (auto d = Find(*ac, "delay")) {
                s.delay = (int)std::lround(d->number);
            }
            if (auto d = Find(*ac, "duration")) {
                s.duration = (int)std::lround(d->number);
            }
            if (auto d = Find(*ac, "chance")) {
                s.chance = (int)std::lround(d->number);
            }
        }
        if (on) {
            if (game::InstallSendHook(WriteLog) == 1) {
                game::sendCombat = game::CombatSend;
                game::sendCrouch = game::AutoCrouchSend;
            }
            if (game::InstallFreeCameraHooks(WriteLog) == 1) {
                game::sprintCrouch = game::AutoCrouchInput;
            }
        }
        if (s.enabled != on) {
            s.enabled = on;
            if (!on) {
                s.until = 0;
            }
        }
    }
}

static void SyncPlacementActions(const FrameOptions& frame) {
    // Zip Line: floor and roof placed from the action thread, jumps through the jump request
    {
        static Module* zl = ModuleById("zip_line");
        auto& s = game::ZipLine();
        const bool on = zl && zl->enabled;
        if (zl) {
            s.roof = Flag(*zl, "roof", true);
            s.autoJump = Flag(*zl, "auto_jump", true);
            s.ghost = Flag(*zl, "ghost_place", true);
            if (auto d = Find(*zl, "extend")) {
                s.extend = (int)std::lround(d->number);
            }
            if (auto d = Find(*zl, "placements")) {
                s.placements = (int)std::lround(d->number);
            }
            if (auto d = Find(*zl, "delay")) {
                s.delay = (int)std::lround(d->number);
            }
        }
        if (s.enabled != on) {
            s.enabled = on;
            s.resetPending = true;
        }
        if (on) {
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::screenUtility = game::ActionGameUpdate;
                game::actionCombatFrame = CombatActionFrames;
                game::actionReceive = game::ActionReceive;
            }
            if (game::InstallFreeCameraHooks(WriteLog) == 1) {
                game::sprintUtility = game::JumpInput;
            }
        }
    }
    {
        static Module* lava = ModuleById("auto_lava");
        auto& s = game::Lava();
        if (s.finished.exchange(false) && ModuleEnabled(lava)) {
            lava->enabled = false;
            frame.ui.Persist(*lava);
        }
        const bool wanted = ModuleEnabled(lava);
        if (wanted) {
            s.playersOnly = Flag(*lava, "players_only", true);
            s.trapFirst = Flag(*lava, "trap_first", false);
            if (auto r = Find(*lava, "range")) {
                s.range = std::clamp(int(r->number), 2, 5);
            }
            if (auto d = Find(*lava, "delay")) {
                s.delay = std::clamp(int(d->number), 0, 2000);
            }
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::screenUtility = game::ActionGameUpdate;
                game::actionCombatFrame = CombatActionFrames;
                game::actionReceive = game::ActionReceive;
            }
        }
        if (s.enabled.exchange(wanted) != wanted) {
            s.reset = true;
        }
    }
    {
        static Module* aw = ModuleById("auto_web");
        auto& s = game::AutoWeb();
        const bool on = aw && aw->enabled;
        if (aw) {
            s.ghost = Flag(*aw, "ghost_place", true);
            s.doubleWeb = Flag(*aw, "double_web", false);
            s.playersOnly = Flag(*aw, "players_only", true);
            if (auto r = Find(*aw, "range")) {
                s.range = (float)r->number;
            }
            if (auto d = Find(*aw, "delay")) {
                s.delay = (int)std::lround(d->number);
            }
        }
        if (s.enabled != on) {
            s.enabled = on;
            s.resetPending = true;
        }
        if (on) {
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::screenUtility = game::ActionGameUpdate;
                game::actionCombatFrame = CombatActionFrames;
                game::actionReceive = game::ActionReceive;
            }
        }
    }
}

static void SyncAutoCrossbow(const FrameOptions& frame) {
    // Auto Crossbow (game_auto_crossbow.hpp): charged hotbar crossbows fired once on enable, then off (action sequences)
    {
        static Module* ac = ModuleById("auto_crossbow");
        static bool was = false;
        auto& s = game::AutoCrossbow();
        const bool on = ac && ac->enabled;
        if (ac) {
            s.silent = Flag(*ac, "silent_use", true);
            if (auto d = Find(*ac, "delay")) {
                s.delay = (int)std::lround(d->number);
            }
            if (auto d = Find(*ac, "switch_delay")) {
                s.switchDelay = (int)std::lround(d->number);
            }
        }
        s.enabled = on;
        if (on && !was) {
            s.done = false;
            s.request = true;
        }
        if (!on && was) {
            s.cancel = true;
        }
        was = on;
        if (on) {
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::screenUtility = game::ActionGameUpdate;
                game::actionCombatFrame = CombatActionFrames;
                game::actionReceive = game::ActionReceive;
            }
        }
        if (s.done.exchange(false) && ac && ac->enabled) {
            ac->enabled = false;
            frame.ui.Persist(*ac);
            was = false;
            s.enabled = false;
            s.cancel = true;
        }
    }
}

static void SyncAutoCrystal(const FrameOptions& frame) {
    // Auto Crystal (game_auto_crystal.hpp): end crystals placed on / broken from bedrock and obsidian while right button held (action sequences)
    {
        static Module* ay = ModuleById("auto_crystal");
        auto& s = game::AutoCrystal();
        const bool on = ay && ay->enabled;
        if (ay) {
            if (auto d = Find(*ay, "place_delay")) {
                s.placeDelay = (int)std::lround(d->number);
            }
            if (auto d = Find(*ay, "break_delay")) {
                s.breakDelay = (int)std::lround(d->number);
            }
            s.requireCrystal = Flag(*ay, "require_crystal", false);
            s.ghost = Flag(*ay, "ghost_switch", true);
            if (auto d = Find(*ay, "switch_delay")) {
                s.switchDelay = (int)std::lround(d->number);
            }
        }
        if (s.enabled != on) {
            s.enabled = on;
            if (!on) {
                s.resetPending = true;
            }
        } // reset only on disable, as the original
        s.rightHeld = on && frame.ui.UseHeld();
        if (on) {
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::screenUtility = game::ActionGameUpdate;
                game::actionCombatFrame = CombatActionFrames;
                game::actionReceive = game::ActionReceive;
            }
            if (game::InstallBlockActionHooks(WriteLog) == 1) {
                game::buildCancel = BuildCancels;
            }
        }
    }
}

static void SyncAutoMace(HookRequests& hooks) {
    // Auto Mace (game_auto_mace.hpp): falling player switches to a mace and hits a nearby target
    {
        static Module* am = ModuleById("auto_mace");
        static bool was = false;
        auto& s = game::AutoMace();
        const bool on = am && am->enabled;
        if (am) {
            auto num = [&](const char* id, float d) {
                auto f = Find(*am, id);
                return f ? (float)f->number : d;
            };
            s.attackRange = num("attack_range", 3.0f);
            s.targetRange = num("target_range", 8.0f);
            s.minFall = num("minimum_fall_distance", 2.0f);
            s.cooldown = num("attack_cooldown", 1.0f);
            {
                auto m = Find(*am, "target_mode");
                s.targetMode = m && m->text == "Retarget" ? 1 : 0;
            }
            s.targetOnly = Flag(*am, "target_only", false);
            s.silent = Flag(*am, "silent_rotations", true);
            s.onlyHeld = Flag(*am, "only_held", false);
            s.swing = Flag(*am, "swing", true);
            s.playersOnly = Flag(*am, "players_only", true);
        }
        if (on && !was) {
            s.enablePending = true;
        }
        if (!on && was) {
            s.disablePending =
                    true; // enable: forget state; disable: put the original slot back (done on the next render)
        }
        was = on;
        s.enabled = on;
        game::Rotations().enabled[game::kRotAutoMace] = on;
        if (on) {
            if (game::InstallFreeLookHooks(WriteLog) == 1) {
                game::combatCamera = game::AutoMaceCamera;
            }
            if (game::InstallEvents(WriteLog) == 1) {
                game::combatCancel = CombatAttackCancel;
                if (game::InstallReceiveHooks(WriteLog) == 1) {
                    game::combatReceiveCancel = game::AutoMaceReceive;
                    game::receiveUtility = game::UtilityReceive;
                }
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

static void SyncProjectileAim(HookRequests& hooks) {
    // Bow Aimbot (game_bow_aimbot.hpp): GameUpdate hook #30 + ScreenViewRender, rotation manager (id 15), indicator drawn by DrawBowIndicator
    {
        static Module* ba = ModuleById("bow_aimbot");
        auto& s = game::BowAimbot();
        const bool on = ba && ba->enabled;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            if (on) {
                auto& k = s.cfg;
                auto pick = [&](const char* id) {
                    auto st = Find(*ba, id);
                    return st ? st->text : std::string();
                };
                auto num = [&](const char* id, float d) {
                    auto st = Find(*ba, id);
                    return st ? (float)st->number : d;
                };
                k.targetMode = pick("target_mode") == "Distance" ? 1 : 0;
                k.fov = num("fov", 40);
                k.distance = num("distance", 64);
                k.playersOnly = Flag(*ba, "players_only", true);
                k.silent = Flag(*ba, "silent", false);
                k.indicator = Flag(*ba, "target_indicator", true);
                k.predict = num("predict", 100) / 100.f;
            }
        }
        // Throw Aimbot: same engine and rotation id, its own settings
        static Module* ta = ModuleById("throw_aimbot");
        const bool thrown = ta && ta->enabled;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            if (thrown) {
                auto& k = s.throwCfg;
                auto pick = [&](const char* id) {
                    auto st = Find(*ta, id);
                    return st ? st->text : std::string();
                };
                auto num = [&](const char* id, float d) {
                    auto st = Find(*ta, id);
                    return st ? (float)st->number : d;
                };
                k.targetMode = pick("target_mode") == "Distance" ? 1 : 0;
                k.fov = num("fov", 30);
                k.distance = num("distance", 32);
                k.playersOnly = Flag(*ta, "players_only", true);
                k.silent = Flag(*ta, "silent", false);
                k.indicator = Flag(*ta, "target_indicator", true);
                k.predict = num("predict", 100) / 100.f;
                k.snowballs = Flag(*ta, "snowballs", true);
                k.eggs = Flag(*ta, "eggs", true);
                k.pearls = Flag(*ta, "ender_pearls", false);
                k.learned = Flag(*ta, "learned_items", false);
            }
        }
        if (s.enabled != on || s.throwEnabled != thrown) {
            s.enabled = on;
            s.throwEnabled = thrown;
            game::BowAimbotActivate();
        } // same handler for enable and disable: valid flag cleared, timer restarted, request released
        game::Rotations().enabled[game::kRotBowAimbot] = on || thrown;
        if (on || thrown) {
            if (game::InstallFreeLookHooks(WriteLog) == 1) {
                game::combatGameUpdate = CombatGameUpdates;
            }
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::combatScreen = CombatScreens;
            }
            hooks.wantRotations = true;
        }
    }
}

static void SyncPvpBot(HookRequests& hooks) {
    // PvP Bot (game_pvp_bot.hpp): LevelTick (UtilityTick), GameUpdate clicker, SprintIntent input, SetActorMotion (Jump Reset),
    // screen render (Refill Hotbar), action thread (item sequences), rotation manager (id 17).
    {
        static Module* pb = ModuleById("pvp_bot");
        static bool was = false;
        auto& s = game::PvpBot();
        const bool on = pb && pb->enabled;
        if (on) {
            game::PvpBotConfig k;
            auto pick = [&](const char* id) {
                auto st = Find(*pb, id);
                return st ? st->text : std::string();
            };
            auto num = [&](const char* id, float d) {
                auto st = Find(*pb, id);
                return st ? (float)st->number : d;
            };
            k.noDebuff = pick("mode") == "No Debuff";
            k.lastHit = pick("target_mode") == "Last Hit";
            k.range = num("target_range", 24);
            k.playersOnly = Flag(*pb, "players_only", true);
            k.chase = Flag(*pb, "chase", true);
            k.silent = pick("rotations") == "Silent";
            if (auto r = Find(*pb, "turn_speed")) {
                k.turnLow = (float)r->number;
                k.turnHigh = r->text.empty() ? k.turnLow : (float)atof(r->text.c_str());
            }
            if (auto r = Find(*pb, "cps")) {
                k.cpsLow = (float)r->number;
                k.cpsHigh = r->text.empty() ? k.cpsLow : (float)atof(r->text.c_str());
            }
            k.jumpReset = Flag(*pb, "jump_reset", true);
            k.edgeSafety = Flag(*pb, "edge_safety", true);
            k.comboJump = Flag(*pb, "combo_jump", true);
            k.healThreshold = num("heal_threshold", 10);
            k.potDown = pick("pot_mode") == "Down";
            k.potSpeed = std::max(0.1f, num("pot_speed", 2));
            k.potComboed = Flag(*pb, "pot_while_comboed", false);
            k.refill = Flag(*pb, "refill_hotbar", true);
            k.sidePearl = Flag(*pb, "side_pearl", true);
            k.pearlOut = Flag(*pb, "pearl_out", true);
            k.comboThreshold = (int)std::lround(num("combo_threshold", 1));
            k.pearlCooldownMs = (double)num("pearl_cooldown", 15) * 1000.0;
            {
                std::lock_guard<std::mutex> lock(s.guard);
                s.cfg = k;
            }
        }
        if (on && !was) {
            game::PvpBotActivate();
        }
        if (!on && was) {
            game::PvpBotDeactivate();
        }
        was = on;
        s.enabled = on;
        game::Rotations().enabled[game::kRotPvpBot] = on;
        if (on) {
            hooks.wantRotations = true;
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
            AttachRotations();
            if (game::InstallFreeLookHooks(WriteLog) == 1) {
                game::combatGameUpdate = CombatGameUpdates;
            }
            if (game::InstallFreeCameraHooks(WriteLog) == 1) {
                game::sprintPvpBot = game::PvpBotSprint;
                game::sprintUtility = game::JumpInput;
            }
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::combatScreen = CombatScreens;
                game::screenUtility = game::ActionGameUpdate;
                game::actionCombatFrame = CombatActionFrames;
                game::actionReceive = game::ActionReceive;
                game::inventoryScreen = game::InventoryFrame;
                game::inventoryReceive = game::InventoryReceive;
            }
            if (game::InstallEvents(WriteLog) == 1 && game::InstallReceiveHooks(WriteLog) == 1) {
                game::receiveCombat = game::CombatReceive;
                game::receiveUtility = game::UtilityReceive;
            }
        }
    }
}

static void SyncCrystalOptimizer() {
    // Crystal Optimizer (game_crystal.hpp): attacked end crystals removed client-side at the next screen render
    {
        static Module* co = ModuleById("crystal_optimizer");
        auto& s = game::CrystalOptimizer();
        const bool on = co && co->enabled;
        if (s.enabled != on) {
            s.enabled = on;
            game::CrystalClear();
        }
        if (on) {
            if (game::InstallSendHook(WriteLog) == 1) {
                game::sendCombat = game::CombatSend;
            }
            if (game::InstallReceiveHooks(WriteLog) == 1) {
                game::receiveCombat = game::CombatReceive;
            }
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::combatScreen = CombatScreens;
            }
        }
    }
}

static void SyncAnchorOptimizer() {
    // Anchor Optimizer (game_anchor_optimizer.hpp): detonated respawn anchors removed client-side at the next screen render
    {
        static Module* ao = ModuleById("anchor_optimizer");
        auto& s = game::AnchorOptimizer();
        const bool on = ao && ao->enabled;
        if (s.enabled != on) {
            s.enabled = on;
            game::AnchorOptimizerClear();
        }
        if (on) {
            if (game::InstallSendHook(WriteLog) == 1) {
                game::sendCombat = game::CombatSend;
                game::sendAnchorOptimizer = game::AnchorOptimizerSend;
            }
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::screenUtility = game::ActionGameUpdate;
                game::actionCombatFrame = CombatActionFrames;
                game::actionReceive = game::ActionReceive;
            }
        }
    }
}

static void SyncAntiCrystal() {
    // Anti Crystal (game_crystal.hpp): sent movement packets lowered by Offset
    {
        static Module* ac = ModuleById("anti_crystal");
        auto& s = game::AntiCrystal();
        const bool on = ac && ac->enabled;
        if (auto o = Find(*ac, "offset")) {
            s.offset = (float)o->number;
        }
        s.safe = Flag(*ac, "safe", false);
        s.enabled = on;
        if (on && game::InstallSendHook(WriteLog) == 1) {
            game::sendCombat = game::CombatSend;
        }
    }
}

static void SyncStickyAim() {
    // Sticky Aim (game_sticky_aim.hpp): GameUpdate slows the camera while the crosshair is on an entity
    {
        static Module* sa = ModuleById("sticky_aim");
        auto& s = game::StickyAim();
        const bool on = sa && sa->enabled;
        if (auto r = Find(*sa, "reduction")) {
            s.reduction = (int)std::lround(r->number);
        }
        s.targetOnly = Flag(*sa, "target_only", false);
        if (s.enabled != on) {
            s.enabled = on;
            s.resetPending = true;
        }
        if (on && game::InstallFreeLookHooks(WriteLog) == 1) {
            game::combatGameUpdate = CombatGameUpdates;
            game::InstallEvents(WriteLog);
        }
    }
}

static void SyncTargeting(const FrameOptions& frame, HookRequests& hooks) {
    SyncAimAssist(hooks);
    static Module* blockAim=ModuleById("block_aim_assist");
    const bool assist=ModuleEnabled(blockAim)&&game::InstallFreeLookHooks(WriteLog)==1;
    if(assist){
        auto& options=game::blockAim;
        options.fov=float(SettingNumber(*blockAim,"fov",4));
        options.strength=float(SettingNumber(*blockAim,"strength",45))*.01f;
        options.smooth=float(SettingNumber(*blockAim,"smoothing",60));
        options.useOnly=Flag(*blockAim,"use_only",true);
        options.blocksOnly=Flag(*blockAim,"blocks_only",true);
        game::combatGameUpdate=CombatGameUpdates;
        hooks.wantRotations=true;
    }
    if(game::Rotations().enabled[game::kRotBlockAim].exchange(assist)&&!assist)game::RotRelease(game::kRotBlockAim);
    SyncAutoAnchor();
    SyncCrouchReset();
    SyncPlacementActions(frame);
    SyncAutoCrossbow(frame);
    SyncAutoCrystal(frame);
    SyncAutoMace(hooks);
    SyncProjectileAim(hooks);
    SyncPvpBot(hooks);
    SyncCrystalOptimizer();
    SyncAnchorOptimizer();
    SyncAntiCrystal();
    SyncStickyAim();
}
