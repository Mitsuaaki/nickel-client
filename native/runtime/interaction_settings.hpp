// Movement events, reach and block interaction.
#pragma once

static void SyncMovementEvents(const FrameOptions& frame, HookRequests& hooks) {
    // Movement group D (movement/knockback_and_landing.hpp): Knockback Desync, Auto Jump Reset, Look TP, Auto MLG.
    {
        static Module* kd = ModuleById("knockback_desync");
        static Module* aj = ModuleById("auto_jump_reset");
        static Module* lt = ModuleById("look_tp");
        static Module* ml = ModuleById("auto_mlg");
        auto num = [](Module* x, const char* id, float d) {
            auto v = Find(*x, id);
            return v ? (float)v->number : d;
        };
        bool wantUpdate = false, wantPackets = false, wantTick = false;
        // Knockback Desync: packets held in lots, released on GameUpdate (turning it off releases everything)
        {
            auto& s = game::KnockbackDesync();
            const bool e = ModuleEnabled(kd) && !frame.pauseDelays;
            if (e) {
                s.delay = (int)std::lround(num(kd, "delay", 500));
                s.safe = Flag(*kd, "safe_mode", false);
                s.chance = Flag(*kd, "chance", false);
                s.amount = (int)std::lround(num(kd, "chance_amount", 100));
                wantPackets = true;
                wantUpdate = true;
            }
            if (s.enabled != e) {
                s.enabled = e;
                if (e) {
                    s.resetPending = true;
                } else {
                    s.releasePending = true;
                }
            }
        }
        // Auto Jump Reset: Delay is a range (min in number, max in text, like Auto Armor / Wind Charge)
        {
            auto& s = game::AutoJumpReset();
            const bool e = ModuleEnabled(aj);
            if (e) {
                if (auto d = Find(*aj, "delay")) {
                    s.delayLow = (float)d->number;
                    s.delayHigh = d->kind == "range" ? (float)atof(d->text.c_str()) : s.delayLow.load();
                    if (s.delayHigh < s.delayLow) {
                        s.delayHigh = s.delayLow.load();
                    }
                }
                s.chance = (int)std::lround(num(aj, "chance", 100));
                s.requireTarget = Flag(*aj, "require_target", false);
                s.secondHit = Flag(*aj, "second_hit_only", false);
                s.face = Flag(*aj, "face_knockback", false);
                wantPackets = true;
                wantUpdate = true;
                if (game::InstallFreeCameraHooks(WriteLog) == 1) {
                    game::sprintUtility = game::JumpInput; // the jump goes in with the next movement input
                }
            }
            if (s.enabled != e) {
                s.enabled = e;
                s.resetPending = true;
            }
        }
        // Look TP: one-shot action, runs on the next GameUpdate then turns the module off
        {
            auto& s = game::LookTp();
            static bool was = false;
            const bool e = ModuleEnabled(lt);
            if (e) {
                s.range = num(lt, "range", 128);
            }
            if (e && !was) {
                s.request = true;
            }
            was = e;
            if (e) {
                wantUpdate = true;
            }
            if (s.done.exchange(false) && lt && lt->enabled) {
                lt->enabled = false;
                frame.ui.Persist(*lt);
                was = false;
            }
        }
        // Auto MLG: tick on LevelTick, sequences in the screen render (action planner), aim through the rotation manager
        {
            auto& s = game::AutoMlg();
            const bool e = ModuleEnabled(ml);
            if (e) {
                auto t = Find(*ml, "trigger");
                s.trigger = t && (t->text == "MinDamage" || t->text == "Min Damage") ? 1 : 0;
                s.minDamage = num(ml, "min_damage", 6);
                s.water = Flag(*ml, "water_bucket", true);
                s.cobweb = Flag(*ml, "cobweb", true);
                s.pickUp = Flag(*ml, "pick_up_water", false);
                s.pull = Flag(*ml, "pull_from_inventory", false);
                s.silent = Flag(*ml, "silent", true);
                s.aim = num(ml, "aim_speed", 100);
                s.highlight = Flag(*ml, "highlight", true);
                {
                    static Module* nf = ModuleById("no_fall");
                    s.noFall = nf && nf->enabled;
                }
                auto col = Find(*ml, "highlight_color");
                const ImVec4 c = col && col->kind == "color" && col->text.size() == 9 ? ParseColor(col->text)
                                                                                      : ImVec4(.3f, .75f, 1.f, .3f);
                {
                    std::lock_guard<std::mutex> lock(s.guard);
                    s.color[0] = c.x;
                    s.color[1] = c.y;
                    s.color[2] = c.z;
                    s.color[3] = c.w;
                }
                wantTick = true;
                hooks.wantRotations = true;
                if (game::InstallScreenHook(WriteLog) == 1) {
                    game::screenUtility = game::ActionGameUpdate;
                    game::actionReceive = game::ActionReceive;
                    if (s.pull) {
                        game::inventoryScreen = game::InventoryFrame;
                        game::inventoryReceive = game::InventoryReceive;
                    }
                }
                hooks.wantReceive = true;
            }
            if (s.enabled != e) {
                s.enabled = e;
                s.resetPending = true;
            }
        }
        game::Rotations().enabled[game::kRotMovementD] = ModuleEnabled(aj) || ModuleEnabled(ml);
        if (ModuleEnabled(aj) && Flag(*aj, "face_knockback", false)) {
            hooks.wantRotations = true;
        }
        if (wantTick) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
        }
        if (wantUpdate && game::InstallFreeLookHooks(WriteLog) == 1) {
            game::combatGameUpdate = CombatGameUpdates;
        }
        if (wantPackets && game::InstallEvents(WriteLog) == 1 && game::InstallReceiveHooks(WriteLog) == 1) {
            game::receiveMovementD = game::MovementDReceive;
        }
    }
}

static void SyncBacktrack(const FrameOptions& frame) {
    // Backtrack (game_backtrack.hpp): incoming movement of the attacked entity delayed (receive hook + replay), indicator box
    {
        static Module* bt = ModuleById("backtrack");
        auto& s = game::Backtrack();
        const bool on = bt && bt->enabled && !frame.pauseDelays;
        if (on) {
            auto md = Find(*bt, "mode");
            s.mode = md && md->text == "Freeze" ? 1 : 0;
            if (auto d = Find(*bt, "delay")) {
                s.delay = (int)std::lround(d->number);
            }
            s.playersOnly = Flag(*bt, "players_only", true);
            s.targetRequired = Flag(*bt, "target_required", true);
            s.positionsOnly = Flag(*bt, "positions_only", false);
            if (auto d = Find(*bt, "cooldown")) {
                s.cooldown = (float)d->number;
            }
            s.indicator = Flag(*bt, "real_position_indicator", true);
            auto col = Find(*bt, "indicator_color");
            const ImVec4 c = col && col->kind == "color" && col->text.size() == 9 ? ParseColor(col->text)
                                                                                  : ImVec4(1, .35f, .35f, .25f);
            {
                std::lock_guard<std::recursive_mutex> lock(s.guard);
                s.color[0] = c.x;
                s.color[1] = c.y;
                s.color[2] = c.z;
                s.color[3] = c.w;
            }
        }
        if (s.enabled != on) {
            s.enabled = on;
            s.resetPending = true;
        } // enable / disable: records and held packets cleared (held packets released on disable)
        if (on) {
            if (game::InstallFreeLookHooks(WriteLog) == 1) {
                game::combatGameUpdate = CombatGameUpdates;
            }
            if (game::InstallSendHook(WriteLog) == 1) {
                game::sendBacktrack = game::BacktrackSend; // edit 3 (outgoing)
            }
            if (game::InstallEvents(WriteLog) == 1 && game::InstallReceiveHooks(WriteLog) == 1) {
                game::receiveBacktrack = game::BacktrackReceive;
            }
        }
    } // edit 2 (incoming)
}

static void SyncHitboxes(const FrameOptions& frame) {
    // Hitbox and Piercing (game_hitbox.hpp): entity pick hook (RVA 0x3d281b0); Teams rules filter the targets like Trigger Bot.
    {
        static Module* hb = ModuleById("hitbox");
        static Module* pr = ModuleById("piercing");
        auto& s = game::Hitbox();
        const bool on = hb && hb->enabled;
        const bool pierce = pr && pr->enabled;
        game::Piercing().playersOnly = pr ? Flag(*pr, "players_only", true) : true;
        game::Piercing().enabled = pierce;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            auto& k = s.cfg;
            k.enabled = on;
            if (on) {
                auto num = [&](const char* id, float d) {
                    auto st = Find(*hb, id);
                    return st ? (float)st->number : d;
                };
                k.width = num("width", .4f);
                k.height = num("height", .4f);
                k.playersOnly = Flag(*hb, "players_only", true);
                k.projectiles = Flag(*hb, "projectiles", false);
                k.render = Flag(*hb, "render", false);
                auto color = Find(*hb, "color");
                const ImVec4 c = color && color->kind == "color" && color->text.size() == 9 ? ParseColor(color->text)
                                                                                            : ImVec4(1, 1, 1, 1);
                k.color[0] = c.x;
                k.color[1] = c.y;
                k.color[2] = c.z;
                k.color[3] = c.w;
            }
        }
        // The enlarged boxes are still drawn when the pick hook was refused (the game function does not look as expected:
        // another client changed it, or the game file is modified), so say once per activation that hits will not use them.
        {
            static bool told = false;
            if (!on && !pierce) {
                told = false;
            } else if (game::InstallHitboxHook(WriteLog) == -1 && !told) {
                told = frame.ui.Notify(
                        on ? "Hitbox" : "Piercing",
                        "Not available in this game: another client or a modified game changed the function "
                        "it needs");
            }
        }
        {
            static bool told = false;
            if (!on) {
                told = false;
            } else if (s.fault && !told) {
                told = frame.ui.Notify("Hitbox", "Stopped after an error. Restart the game to use it again");
            }
        }
        game::PiercingPatch(pierce, WriteLog);
    } // through blocks: the game's block/entity choice is bypassed while Piercing is on
}

static void SyncCriticals() {
    // Criticals (game_criticals.hpp): packet send listener (crafted or edited PlayerAuthInputPackets).
    {
        static Module* cr = ModuleById("criticals");
        auto& s = game::Criticals();
        const bool on = cr && cr->enabled && !game::CritHelper().enabled;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            if (s.enabled != on) {
                if (on) {
                    game::CriticalsActivate(s);
                } else {
                    game::CriticalsReset(s);
                }
            }
            if (on) {
                auto& k = s.cfg;
                auto st = Find(*cr, "mode");
                const std::string mode = st ? st->text : std::string();
                k.mode = mode == "Jump" ? 3 : mode == "Sprint" ? 2 : mode == "Levitate" ? 1 : 0;
                k.weaponsOnly = Flag(*cr, "weapons_only", false);
                k.targetRequired = Flag(*cr, "target_required", false);
            }
            s.enabled = on;
        }
        if (on && game::InstallSendHook(WriteLog) == 1) {
            game::sendCombat = game::CombatSend;
        }
        if (on && s.cfg.mode == 3) {
            if (game::InstallFreeLookHooks(WriteLog) == 1) {
                game::combatGameUpdate = CombatGameUpdates;
            }
            if (game::InstallFreeCameraHooks(WriteLog) == 1) {
                game::sprintUtility = game::JumpInput;
            }
        }
    }
}

static void SyncReach() {
    // Reach (Combat): attack reach drawn from the range on enable, after each attack and when the range changes; block reach
    {
        static Module* rm = ModuleById("reach");
        auto& s = game::Reach();
        const bool on = rm && rm->enabled;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            float low = s.low, high = s.high;
            if (auto r = Find(*rm, "reach")) {
                low = (float)r->number;
                high = r->text.empty() ? low : (float)atof(r->text.c_str());
            }
            s.blockReach = Flag(*rm, "block_reach", false);
            if (auto d = Find(*rm, "block_reach_distance")) {
                s.blockDistance = (float)d->number;
            }
            const bool changed = low != s.low || high != s.high;
            s.low = low;
            s.high = high;
            if (on && (!s.enabled || changed || s.reroll.exchange(false))) {
                game::ReachDraw(s);
            }
            s.enabled = on;
            game::ReachData().enabled = on ? 1 : 0;
        }
        if (on) {
            game::InstallReachHook(WriteLog);
            game::InstallPickRangeHook(WriteLog);
            if (game::InstallEvents(WriteLog) == 1) {
                game::combatAttack = game::ReachAfterAttack;
            }
        }
    }
}

static void SyncHitSelection() {
    // Hit Select (Combat): attack hook, skips hits while the target is immune
    {
        static Module* hs = ModuleById("hit_select");
        auto& s = game::HitSelect();
        const bool on = hs && hs->enabled;
        s.enabled = on;
        if (auto d = Find(*hs, "tick_delay")) {
            s.delay = (int)d->number;
        }
        if (on && game::InstallEvents(WriteLog) == 1) {
            game::combatCancel = CombatAttackCancel;
        }
    }
}

static void SyncMisplace(HookRequests& hooks) {
    // Misplace (Combat): incoming movement packets pulled towards the player
    {
        static Module* mp = ModuleById("misplace");
        auto& s = game::Misplace();
        const bool on = mp && mp->enabled;
        s.enabled = on;
        s.playersOnly = Flag(*mp, "players_only", true);
        if (auto o = Find(*mp, "offset_factor")) {
            s.offset = (float)o->number;
        }
        {
            auto col = Find(*mp, "indicator_color");
            const ImVec4 c = col && col->kind == "color" && col->text.size() == 9 ? ParseColor(col->text)
                                                                                  : ImVec4(1, .35f, .35f, .25f);
            std::lock_guard<std::mutex> lock(s.guard);
            s.color[0] = c.x;
            s.color[1] = c.y;
            s.color[2] = c.z;
            s.color[3] = c.w;
            if (!on) {
                s.real.clear();
            }
        }
        if (on && game::InstallReceiveHooks(WriteLog) == 1) {
            game::receiveCombat = game::CombatReceive;
        }
    }
    if (hooks.wantRotations) {
        AttachRotations(); // Combat modules below this point ask for it too
    }
}

static void SyncAirPlace(const FrameOptions& frame) {
    // Air Place (game_air_place.hpp): level tick; right click is read here on the render thread.
    {
        static Module* ap = ModuleById("air_place");
        auto& s = game::AirPlace();
        const bool on = ap && ap->enabled;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            s.enabled = on;
            if (on) {
                if (auto r = Find(*ap, "range")) {
                    s.range = (float)r->number;
                }
                if (auto dl = Find(*ap, "delay")) {
                    s.delay = (int)dl->number;
                }
                s.support = Flag(*ap, "prefer_support", true);
                s.preview = Flag(*ap, "preview", true);
            }
        }
        s.rightHeld = on && frame.ui.UseHeld();
        if (on) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
        }
    }
}

static void SyncAutoBlock(const FrameOptions& frame) {
    // Auto Block (game_auto_block.hpp): level tick; right click is read here on the render thread.
    {
        static Module* ab = ModuleById("auto_block");
        auto& s = game::AutoBlock();
        const bool on = ab && ab->enabled;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            s.enabled = on;
            if (on) {
                if (auto dl = Find(*ab, "delay")) {
                    s.delay = (int)dl->number;
                }
                s.switchBack = Flag(*ab, "switch_back", true);
                auto bl = Find(*ab, "blocks");
                s.blocks = bl ? SplitList(bl->text) : std::vector<std::string>{};
            }
        }
        s.rightHeld = on && frame.ui.UseHeld();
        if (on) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
        }
    }
}

static void SyncItemPhysics() {
    // Item Physics (game_item_physics.hpp): uses the shared actor-render detour (hook #0).
    {
        static Module* ip = ModuleById("item_physics");
        auto& s = game::Physics();
        const bool on = ip && ip->enabled;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            if (!on && s.enabled) {
                s.items.clear();
            }
            s.enabled = on;
            if (on) {
                if (auto v = Find(*ip, "spin_speed")) {
                    s.spin = (float)v->number;
                }
                if (auto v = Find(*ip, "settle_speed")) {
                    s.settle = (float)v->number;
                }
                s.randomYaw = Flag(*ip, "random_yaw", true);
                s.blockItems = Flag(*ip, "block_items", true);
            }
        }
        if (on && game::InstallActorHooks(WriteLog) == 1) {
            game::actorPhysicsPre = game::PhysicsPre;
            game::actorPhysicsPost = game::PhysicsPost;
        }
    }
}

static void SyncStrafe(HookRequests& hooks) {
    // Strafe (game_movement.hpp): SprintIntent hook plus incoming SetActorMotion.
    {
        static Module* st = ModuleById("strafe");
        auto& s = game::Strafe();
        const bool on = st && st->enabled;
        {
            std::lock_guard<std::mutex> lock(s.guard);
            if (!on && s.enabled) {
                s.knocked = false;
            }
            s.enabled = on;
            if (on) {
                auto mode = Find(*st, "mode"), sm = Find(*st, "speed_mode");
                s.always = mode && mode->text == "Always";
                s.fixed = sm && sm->text == "Fixed";
                s.stop = Flag(*st, "stop_without_input", false);
                if (auto a = Find(*st, "acceleration")) {
                    s.acceleration = (float)a->number;
                }
                if (auto sp = Find(*st, "speed")) {
                    s.speed = (float)sp->number;
                }
                if (auto kp = Find(*st, "knockback_pause")) {
                    s.pause = (int)kp->number;
                }
            }
        }
        if (on && game::InstallFreeCameraHooks(WriteLog) == 1) {
            game::sprintMovement = game::MovementSprintB;
            game::movementReceive = game::MovementReceive;
            hooks.wantReceive = true;
        }
    }
}

static void SyncInteraction(const FrameOptions& frame, HookRequests& hooks) {
    SyncMovementEvents(frame, hooks);
    SyncBacktrack(frame);
    SyncHitboxes(frame);
    SyncCriticals();
    SyncReach();
    SyncHitSelection();
    SyncMisplace(hooks);
    SyncAirPlace(frame);
    SyncAutoBlock(frame);
    SyncItemPhysics();
    SyncStrafe(hooks);
}
