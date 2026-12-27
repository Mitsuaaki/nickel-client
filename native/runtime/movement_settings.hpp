// Movement options, key state and path finding.
#pragma once

static void SyncJumpAndFall() {
    // Movement (movement/jump_and_fall.hpp): No Jump Delay, High Jump (jump hook #16), Anti Immobile (tick), No Fall (send).
    {
        auto& m = game::Move2();
        static Module* nj = ModuleById("no_jump_delay");
        static Module* hj = ModuleById("high_jump");
        static Module* ai = ModuleById("anti_immobile");
        static Module* nf = ModuleById("no_fall");
        m.noJumpDelay = ModuleEnabled(nj);
        m.highJump = ModuleEnabled(hj);
        if (m.highJump) {
            if (auto v = Find(*hj, "strength")) {
                m.strength = (float)v->number;
            }
        }
        m.antiImmobile = ModuleEnabled(ai);
        m.noFall = ModuleEnabled(nf);
        if (m.noFall) {
            m.fallingOnly = Flag(*nf, "falling_only", false);
            auto md = Find(*nf, "mode");
            m.noFallMode = md && md->text == "Packet" ? 1 : 0;
        }
        if (ModuleEnabled(nj) || ModuleEnabled(hj)) {
            if (game::InstallFreeCameraHooks(WriteLog) == 1) {
                game::jumpPre = JumpPreAll;
                game::jumpPost = JumpPostAll;
            }
        }
        if (ModuleEnabled(ai) || (ModuleEnabled(nf) && m.noFallMode == 0)) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
        }
        if (ModuleEnabled(nf) && game::InstallSendHook(WriteLog) == 1) {
            game::sendMovement = game::MoveASendAll;
        }
    }
}

static void SyncStepAndFlight(HookRequests& hooks) {
    // Movement (movement/step_flight_velocity.hpp): Step, Spider, Flight, Bunny Hop (tick), Velocity (receive / send).
    {
        auto& m = game::Move3();
        static Module* st = ModuleById("step");
        static Module* sp = ModuleById("spider");
        static Module* fl = ModuleById("flight");
        static Module* bh = ModuleById("bunny_hop");
        static Module* ve = ModuleById("velocity");
        auto num2 = [](Module* x, const char* id, float d) {
            auto v = Find(*x, id);
            return v ? (float)v->number : d;
        };
        bool tick = false;
        {
            std::lock_guard<std::mutex> lock(m.guard);
            m.step = ModuleEnabled(st);
            if (m.step) {
                m.stepHeight = num2(st, "height", 1);
                tick = true;
            }
            if (m.wasStep) {
                tick = true;
            }
            m.spider = ModuleEnabled(sp);
            if (m.spider) {
                m.spiderSpeed = num2(sp, "speed", .2f);
                tick = true;
            }
            m.flight = ModuleEnabled(fl);
            if (m.flight || m.wasFlight) {
                tick = true;
            }
            if (m.flight) {
                auto md = Find(*fl, "mode");
                m.flightMode = md && md->text == "Motion" ? 1 : 0;
                m.flightV = num2(fl, "vertical_speed", .2f);
                m.flightH = num2(fl, "horizontal_speed", .05f);
            }
            m.bunny = ModuleEnabled(bh);
            if (m.bunny) {
                m.bunnyModify = Flag(*bh, "modify_velocity", true);
                m.bunnySpeed = num2(bh, "speed", .28f);
                m.bunnyHold = Flag(*bh, "hold_jump", false);
                m.bunnyMoving = Flag(*bh, "moving_only", false);
                tick = true;
            }
            m.velocity = ModuleEnabled(ve);
            if (m.velocity) {
                auto md = Find(*ve, "mode");
                m.velMode = md && md->text == "Drop" ? 2 : (md && md->text == "Anchor" ? 1 : 0);
                m.anchorDelay = (int)num2(ve, "anchor_delay_ticks", 5);
                m.anchorAmount = num2(ve, "anchor_amount", .1f);
                m.velH = num2(ve, "horizontal_multiplier", 100);
                m.velV = num2(ve, "vertical_multiplier", 100);
                m.chance = Flag(*ve, "chance", false);
                m.chanceAmount = num2(ve, "chance_amount", 100);
                tick = true;
            }
        }
        if (ModuleEnabled(bh)) {
            hooks.wantRotations = true;
        }
        if (tick) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
        }
        if (ModuleEnabled(ve)) {
            game::velocityReceive = game::Move3Receive;
            if (game::InstallEvents(WriteLog) == 1 && game::InstallReceiveHooks(WriteLog) == 1) {
                game::receiveUtility = game::UtilityReceive;
            }
            if (game::InstallSendHook(WriteLog) == 1) {
                game::sendMovement = game::MoveASendAll;
            }
        }
    }
}

static void SyncGroundMovement() {
    // Movement group A (movement/speed_and_sprint.hpp): Speed, Auto Sprint, Fast Stop, No Slow Down, Inventory Move.
    {
        static Module* sp = ModuleById("speed");
        static Module* as = ModuleById("auto_sprint");
        static Module* fs = ModuleById("fast_stop");
        static Module* ns = ModuleById("no_slow_down");
        static Module* im = ModuleById("inventory_move");
        auto& s = game::MoveA();
        s.speed = ModuleEnabled(sp);
        if (s.speed) {
            auto md = Find(*sp, "mode");
            s.speedMode = md && md->text == "Air" ? 1 : (md && md->text == "Ground" ? 2 : 0);
            if (auto v = Find(*sp, "speed")) {
                s.speedValue = (float)v->number;
            }
        }
        game::MoveASetAutoSprint(ModuleEnabled(as));
        if (ModuleEnabled(as)) {
            auto md = Find(*as, "mode");
            s.sprintMode = md && md->text == "Omni" ? 1 : 0;
            s.fwd = Flag(*as, "forward", true);
            s.back = Flag(*as, "backwards", true);
            s.left = Flag(*as, "left", true);
            s.right = Flag(*as, "right", true);
        }
        s.fastStop = ModuleEnabled(fs);
        s.noSlow = ModuleEnabled(ns);
        if (s.noSlow) {
            s.blocks = Flag(*ns, "blocks", true);
            s.all = Flag(*ns, "all", false);
            s.food = Flag(*ns, "food", false);
            s.charge = Flag(*ns, "chargeables", false);
        }
        game::MoveASetInventory(ModuleEnabled(im));
        if (ModuleEnabled(sp)) {
            game::InstallSpeedHooks(WriteLog);
        }
        if (ModuleEnabled(ns) && game::InstallItemUseSlowdownHook(WriteLog) != 1) {
            WriteLog("No Slow Down: item use hook unavailable, only Blocks is active");
        }
        if (ModuleEnabled(ns) || ModuleEnabled(fs)) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
        }
        if (ModuleEnabled(as) || ModuleEnabled(im)) {
            if (game::InstallFreeCameraHooks(WriteLog) == 1) {
                game::sprintAutoSprint = game::MoveAAutoSprint;
                game::sprintAutoRestore = game::MoveAAutoSprintRestore;
                game::sprintInventory = game::InventorySprint;
            }
        }
        if (ModuleEnabled(im) && game::InstallSendHook(WriteLog) == 1) {
            game::sendMovement = game::MoveASendAll;
        }
    }
}

static void SyncAirMovement() {
    // Movement group B (movement/air_jump_and_parkour.hpp): Air Jump, Long Jump (tick + jump hook), Reverse Step (SprintIntent), Safe Walk, Jesus.
    {
        auto& m = game::MoveB();
        static Module* aj = ModuleById("air_jump");
        static Module* lj = ModuleById("long_jump");
        static Module* rs = ModuleById("reverse_step");
        static Module* sw = ModuleById("safe_walk");
        static Module* je = ModuleById("jesus");
        static Module* pk = ModuleById("parkour");
        auto num2 = [](Module* x, const char* id, float d) {
            auto v = Find(*x, id);
            return v ? (float)v->number : d;
        };
        m.log = WriteLog;
        m.airJump = ModuleEnabled(aj);
        m.longJump = ModuleEnabled(lj);
        m.safeWalk = ModuleEnabled(sw);
        m.jesus = ModuleEnabled(je);
        {
            std::lock_guard<std::mutex> lock(m.guard);
            if (ModuleEnabled(lj)) {
                m.ljSpeed = num2(lj, "speed", .6f);
                m.ljHeight = num2(lj, "height", 0);
                m.ljRetention = num2(lj, "retention", 98);
                m.ljAirTicks = (int)num2(lj, "air_ticks", 10);
                m.ljAutoJump = Flag(*lj, "auto_jump", false);
            }
            if (ModuleEnabled(rs)) {
                m.rsHeight = num2(rs, "height", 1);
                auto md = Find(*rs, "mode");
                m.rsPosition = md && md->text == "Position";
            }
        }
        {
            static bool wasReverse = false;
            const bool now = ModuleEnabled(rs);
            m.reverseStep = now;
            if (wasReverse && !now) {
                game::ReverseStepRelease();
            }
            wasReverse = now;
        }
        // Level tick (Air Jump, Long Jump, client thread for Jesus). MoveBNeedsTick keeps it while a Long Jump state must still be cleared.
        if (game::MoveBNeedsTick()) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
        }
        // Jump hook #16 (Long Jump), same wiring as No Jump Delay / High Jump. Auto Jump uses the jump request consumed on SprintIntent.
        if (ModuleEnabled(lj)) {
            if (game::InstallFreeCameraHooks(WriteLog) == 1) {
                game::jumpPre = JumpPreAll;
                game::jumpPost = JumpPostAll;
                game::sprintUtility = game::JumpInput;
            }
        }
        // SprintIntent (Reverse Step).
        if (ModuleEnabled(rs)) {
            if (game::InstallFreeCameraHooks(WriteLog) == 1) {
                game::sprintMovement = game::MovementSprintB;
            }
        }
        // Parkour (SprintIntent + jump request consumed by JumpInput on the next SprintIntent).
        {
            static bool wasParkour = false;
            const bool now = ModuleEnabled(pk);
            if (now) {
                m.pkMinimumDrop = Flag(*pk, "minimum_drop", true);
                m.pkSprintOnly = Flag(*pk, "sprint_only", false);
            }
            m.parkour = now;
            if (wasParkour && !now) {
                game::ParkourRelease();
            }
            wasParkour = now;
            if (now && game::InstallFreeCameraHooks(WriteLog) == 1) {
                game::sprintMovement = game::MovementSprintB;
                game::sprintUtility = game::JumpInput;
            }
        }
        // New game hooks (installed once, refused on unexpected prologue bytes).
        if (ModuleEnabled(sw)) {
            game::InstallSafeWalkHook(WriteLog);
        }
        if (ModuleEnabled(je)) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
            game::InstallJesusHook(WriteLog);
        }
    }
}

static void SyncVehicleMovement(const FrameOptions& frame) {
    // Movement group C (movement/glide_and_vehicles.hpp): Glide, Jetpack, Boat Fly, Elytra Fly, Phase, Null Movement.
    {
        auto& m = game::MoveC();
        static Module* gl = ModuleById("glide");
        static Module* jp = ModuleById("jetpack");
        static Module* bf = ModuleById("boat_fly");
        static Module* ef = ModuleById("elytra_fly");
        static Module* ph = ModuleById("phase");
        static Module* nm = ModuleById("null_movement");
        auto num3 = [](Module* x, const char* id, float d) {
            auto v = Find(*x, id);
            return v ? (float)v->number : d;
        };
        auto text3 = [](Module* x, const char* id) {
            auto v = Find(*x, id);
            return v ? v->text : std::string();
        };
        // Glide
        m.glide = ModuleEnabled(gl);
        if (ModuleEnabled(gl)) {
            m.glideFall = num3(gl, "fall_speed", 0.1f);
        }
        // Jetpack: held key (or enabled when no key is bound), as Zoom
        {
            bool held = false;
            if (jp) {
                held = frame.ui.BoundActionHeld(*jp);
            }
            m.jetpack = held;
            if (jp) {
                m.jetSpeed = num3(jp, "speed", 0.5f);
            }
            static Module* lift[9] = {ModuleById("flight"),
                                      ModuleById("air_jump"),
                                      ModuleById("high_jump"),
                                      ModuleById("long_jump"),
                                      ModuleById("spider"),
                                      ModuleById("glide"),
                                      ModuleById("elytra_fly"),
                                      ModuleById("boat_fly"),
                                      ModuleById("look_tp")};
            bool flying = held;
            for (Module* x : lift) {
                flying |= x && x->enabled;
            }
            game::Move2().flyAssist = flying;
        } // No Fall glides any descent near the ground while a module lifts the player
        // Boat Fly
        m.boat = ModuleEnabled(bf);
        if (ModuleEnabled(bf)) {
            m.boatGlide = text3(bf, "mode") == "Glide";
            m.boatH = num3(bf, "horizontal_speed", 0.5f);
            m.boatV = num3(bf, "vertical_speed", 0.3f);
            m.boatGlideSpeed = num3(bf, "glide_speed", 0.03f);
            m.boatAll = Flag(*bf, "all_rideables", false);
        }
        // Elytra Fly (Mode Control / Boost / Bounce, Firework None / Auto)
        game::MoveCElytraEdge(ModuleEnabled(ef));
        m.elytra = ModuleEnabled(ef);
        if (ModuleEnabled(ef)) {
            const std::string md = text3(ef, "mode");
            m.elytraMode = md == "Boost" ? 1 : (md == "Bounce" ? 2 : 0);
            m.elytraH = num3(ef, "horizontal_speed", 1.f);
            m.elytraV = num3(ef, "vertical_speed", 0.5f);
            m.elytraFall = num3(ef, "fall_speed", 0.f);
            m.pitchControl = Flag(*ef, "pitch_control", false);
            m.antiKick = Flag(*ef, "anti_kick", true);
            m.boost = num3(ef, "boost_acceleration", 0.05f);
            m.maxSpeed = num3(ef, "max_speed", 2.5f);
            m.fireworkAuto = text3(ef, "firework") == "Auto";
            m.fireworkSpeed = num3(ef, "firework_speed", 1.f);
            m.fireworkDelay = (int)num3(ef, "firework_delay", 1000);
            m.fromInventory = Flag(*ef, "from_inventory", false);
            m.silent = Flag(*ef, "silent", true);
            m.takeoff = Flag(*ef, "auto_takeoff", true);
            m.redeploy = Flag(*ef, "auto_redeploy", true);
            m.redeployDelay = (int)num3(ef, "redeploy_delay", 2);
        }
        // Phase (Mode All / Horizontal / Vertical)
        m.phase = ModuleEnabled(ph);
        if (ModuleEnabled(ph)) {
            const std::string md = text3(ph, "mode");
            m.phaseMode = md == "Horizontal" ? 1 : (md == "Vertical" ? 2 : 0);
        }
        // Null Movement (Mode Last Input / First Input)
        game::MoveCNullEdge(ModuleEnabled(nm));
        m.nullOn = ModuleEnabled(nm);
        if (ModuleEnabled(nm)) {
            m.nullMode = text3(nm, "mode") == "First Input" ? 1 : 0;
            m.nullForward = Flag(*nm, "forward", true);
            m.nullStrafe = Flag(*nm, "strafe", true);
        }
        // Hooks (each install function attempts once and verifies the game bytes first)
        if (ModuleEnabled(gl) || ModuleEnabled(nm)) {
            if (game::InstallFreeLookHooks(WriteLog) == 1) {
                game::combatGameUpdate = CombatGameUpdates;
            }
        }
        if (m.jetpack || ModuleEnabled(bf) || ModuleEnabled(ef) || ModuleEnabled(gl)) {
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
        } // (Glide does not need the tick; harmless)
        if (ModuleEnabled(bf)) {
            game::InstallBoatDismountHook(WriteLog);
        }
        if (ModuleEnabled(ph)) {
            game::InstallPhaseHook(WriteLog);
        }
        if (ModuleEnabled(ef) || ModuleEnabled(nm)) {
            if (game::InstallFreeCameraHooks(WriteLog) == 1) {
                game::sprintMoveC = game::MoveCSprint;
            }
            if (game::InstallSendHook(WriteLog) == 1) {
                game::moveSendC = game::MoveCSend;
                game::sendMovement = game::MoveASendAll;
            }
        }
        if (ModuleEnabled(ef) && game::InstallScreenHook(WriteLog) == 1) {
            game::combatScreen = CombatScreens;
            game::screenUtility = game::ActionGameUpdate; // Firework: runs the rocket sequence
            game::actionReceive = game::ActionReceive;
            game::inventoryScreen = game::InventoryFrame; // From Inventory: runs the queued move
            game::inventoryReceive = game::InventoryReceive;
        }
        if (ModuleEnabled(ef) && game::InstallEvents(WriteLog) == 1 && game::InstallReceiveHooks(WriteLog) == 1) {
            game::receiveUtility = game::UtilityReceive;
        }
    } // inventory scheduler needs the ContainerOpen answer (as Replenish)
}

static void SyncNavigation(HookRequests& hooks) {
    // Path Finder and Pearl Chaser (movement/path_finder_and_pearl_chaser.hpp).
    {
        static Module* pf = ModuleById("path_finder");
        auto& s = game::PathFinder();
        const bool on = pf && pf->enabled;
        s.enabled = on;
        if (on) {
            auto num = [&](const char* id, float d) {
                auto st = Find(*pf, id);
                return st ? (float)st->number : d;
            };
            auto list = [&](const char* id, TextCache& cache, std::vector<std::string>* out) {
                if (TextChanged(cache, Find(*pf, id))) {
                    *out = SplitList(cache.text);
                }
            };
            static TextCache throwawayText, protectedText, mineText, junkText, waypointText;
            auto col = [&](const char* id, float* out, ImVec4 d) {
                ImVec4 v = d;
                auto st = Find(*pf, id);
                if (st && st->kind == "color" && st->text.size() == 9) {
                    v = ParseColor(st->text);
                }
                out[0] = v.x;
                out[1] = v.y;
                out[2] = v.z;
                out[3] = v.w;
            };
            std::lock_guard<std::mutex> lock(s.guard);
            auto& c = s.cfg;
            c.allowBreak = Flag(*pf, "allow_break", true);
            c.allowPlace = Flag(*pf, "allow_place", true);
            c.allowParkour = Flag(*pf, "allow_parkour", true);
            c.allowSprint = Flag(*pf, "allow_sprint", true);
            c.avoidMobs = Flag(*pf, "avoid_mobs", true);
            c.pauseOnInput = Flag(*pf, "pause_on_input", true);
            c.maxFall = (int)num("max_fall", 3);
            c.bucketClutch = Flag(*pf, "bucket_clutch", true);
            c.maxClutchFall = (int)num("max_clutch_fall", 40);
            list("throwaway_blocks", throwawayText, &c.throwaway);
            list("protected_blocks", protectedText, &c.protectedBlocks);
            {
                auto r = Find(*pf, "rotations");
                c.silentRotations = r && r->text == "Silent";
            }
            c.smoothing = num("smoothing", 50);
            c.turnSpeed = num("turn_speed", 45);
            c.searchTime = (int)num("search_time", 2000);
            c.searchGreed = num("search_greed", 1.25f);
            c.cacheRadius = (int)num("cache_radius", 8);
            list("mine_blocks", mineText, &c.mineBlocks);
            c.visibleOnly = Flag(*pf, "visible_only", true);
            c.smartMining = Flag(*pf, "smart_mining", true);
            c.smoothMovement = Flag(*pf, "smooth_movement", true);
            c.autoResume = Flag(*pf, "auto_resume", true);
            c.pathHud = Flag(*pf, "path_hud", true);
            c.mineStats = Flag(*pf, "mine_stats", true);
            c.fastMine = Flag(*pf, "fast_mine", false);
            list("junk_items", junkText, &c.junkItems);
            {
                auto r = Find(*pf, "junk_mode");
                c.junkMode = r && r->text == "Always" ? 1 : (r && r->text == "Off" ? 2 : 0);
            }
            c.stopWhenFull = Flag(*pf, "stop_when_full", true);
            c.saveTools = Flag(*pf, "save_tools", true);
            static Module* eat = ModuleById("auto_eat");
            c.autoEat = Flag(*pf, "auto_eat", true) && !(eat && eat->enabled);
            c.wanderRadius = (int)num("wander_radius", 96);
            c.followDistance = num("follow_distance", 3);
            c.renderPath = Flag(*pf, "render_path", true);
            c.showThinking = Flag(*pf, "show_thinking", true);
            c.throughWalls = Flag(*pf, "through_walls", true);
            {
                static Module* wpm = ModuleById("waypoints");
                if (TextChanged(waypointText, wpm ? Find(*wpm, "entries") : nullptr)) {
                    c.waypoints.clear();
                    {
                        const std::string& all = waypointText.text;
                        size_t from = 0;
                        while (from < all.size()) {
                            size_t to = all.find(',', from);
                            if (to == std::string::npos) {
                                to = all.size();
                            }
                            if (to > from) {
                                c.waypoints.push_back(all.substr(from, to - from));
                            }
                            from = to + 1;
                        }
                    }
                }
            }
            col("path_color", c.pathColor, ImVec4(.4f, .8f, 1, 1));
            col("thinking_color", c.thinkingColor, ImVec4(1, .8f, .3f, .6f));
            col("goal_color", c.goalColor, ImVec4(.4f, 1, .502f, 1));
        }
        // Set even while the module is off: a typed command then answers that it must be turned on.
        game::pfSay = [](const std::string& t) { game::ScSay(t); };
        static bool was = false;
        if (on) {
            was = true;
            hooks.wantActions = true;
            hooks.wantRotations = true;
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
            if (game::InstallFreeCameraHooks(WriteLog) == 1) {
                game::sprintPathFinder = game::PfSprint;
                game::sprintUtility = game::JumpInput;
            }
            if (game::InstallScreenHook(WriteLog) == 1) {
                game::inventoryScreen = game::InventoryFrame; // .build takes blocks from the inventory
                game::inventoryReceive = game::InventoryReceive;
            }
            game::InstallWorldHook(WriteLog);
        } else if (was) {
            was = false;
        }
    }
    {
        static Module* pc = ModuleById("pearl_chaser");
        auto& s = game::PearlChaser();
        const bool on = pc && pc->enabled;
        s.enabled = on;
        if (on) {
            auto num = [&](const char* id, float d) {
                auto st = Find(*pc, id);
                return st ? (float)st->number : d;
            };
            std::lock_guard<std::mutex> lock(s.guard);
            s.maxDistance = num("max_distance", 16);
            s.tolerance = num("tolerance", 1.5f);
            s.reactionDelay = (int)num("reaction_delay", 0);
            s.silentAim = Flag(*pc, "silent_aim", true);
            s.silentSwitch = Flag(*pc, "silent_switch", false);
            s.teammates = Flag(*pc, "teammates", false);
        }
        if (on) {
            hooks.wantActions = true;
            hooks.wantRotations = true;
            game::InstallMapHooks(WriteLog);
            game::utilityTick = game::UtilityTick;
            if (game::InstallEvents(WriteLog) == 1 && game::InstallReceiveHooks(WriteLog) == 1) {
                game::receiveUtility = game::UtilityReceive;
                game::pearlChaserReceive = game::PearlChaserReceive;
            }
        }
    }
}

static void SyncMovement(const FrameOptions& frame, HookRequests& hooks) {
    SyncJumpAndFall();
    SyncStepAndFlight(hooks);
    SyncGroundMovement();
    SyncAirMovement();
    SyncVehicleMovement(frame);
    SyncNavigation(hooks);
}
