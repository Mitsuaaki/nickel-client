// Queued actions and rotation requests.
#pragma once

static void SyncQueuedActions(const FrameOptions& frame, HookRequests& hooks) {
    // Throw Pot, Spear Dash (game_actions.hpp): the sequence is queued on enable, runs on the game thread
    // and turns the module off when it finishes.
    {
        auto& am = game::ActionMods();
        // one-shot modules turn themselves off after their action: say why when they did nothing
        auto ended = [&](int id, const char* title, const char* missing, const char* ground, bool show) {
            const int why = am.why[id].exchange(0);
            if (show && why) {
                frame.ui.Notify(title, why == 2 ? missing : why == 3 ? ground : "Interrupted before it could act");
            }
        };
        auto range = [&](Module& m, const char* id, float* low, float* high) {
            if (auto r = Find(m, id)) {
                *low = (float)r->number;
                *high = r->kind == "range" ? (float)atof(r->text.c_str()) : *low;
            }
        };
        {
            static Module* pot = ModuleById("throw_pot");
            static bool was = false;
            const bool on = pot && pot->enabled;
            if (on && !was) {
                std::lock_guard<std::mutex> lock(am.guard);
                am.pot.request = true;
                am.pot.silent = Flag(*pot, "silent_use", false);
                am.pot.doublePot = Flag(*pot, "double_pot", false);
                auto n = [&](const char* id, int d) {
                    auto x = Find(*pot, id);
                    return x ? (int)x->number : d;
                };
                am.pot.switchDelay = n("switch_delay", 50);
                am.pot.switchBack = n("switch_back_delay", 0);
                am.pot.doubleHealth = n("double_pot_health", 4);
            }
            was = on;
            if (on) {
                hooks.wantActions = true;
            }
            if (am.potDone.exchange(false)) {
                const bool mine = pot && pot->enabled;
                ended(game::kThrowPot, "Throw Pot", "No splash potion in your hotbar", "", mine);
                if (mine) {
                    pot->enabled = false;
                    frame.ui.Persist(*pot);
                    was = false;
                }
            }
        }
        {
            static Module* spear = ModuleById("spear_dash");
            static bool was = false;
            const bool on = spear && spear->enabled;
            if (on && !was) {
                std::lock_guard<std::mutex> lock(am.guard);
                am.spear.request = true;
                am.spear.silent = Flag(*spear, "silent_use", false);
                range(*spear, "switch_back_delay", &am.spear.low, &am.spear.high);
            }
            was = on;
            if (on) {
                hooks.wantActions = true;
            }
            if (am.spearDone.exchange(false)) {
                const bool mine = spear && spear->enabled;
                ended(game::kSpearDash, "Spear Dash", "No spear in your hotbar", "", mine);
                if (mine) {
                    spear->enabled = false;
                    frame.ui.Persist(*spear);
                    was = false;
                }
            }
        }
        {
            static Module* wind = ModuleById("wind_charge");
            static bool was = false;
            const bool on = wind && wind->enabled;
            game::Rotations().enabled[game::kRotWindCharge] = on;
            if (on && !was) {
                std::lock_guard<std::mutex> lock(am.guard);
                am.wind.request = true;
                am.wind.silent = Flag(*wind, "silent_use", false);
                auto a = Find(*wind, "aim_speed");
                am.wind.aim = a ? (float)a->number / 100.f : 1.f;
                auto t = Find(*wind, "throw_delay");
                am.wind.throwDelay = t ? (int)t->number : 0;
                range(*wind, "switch_back_delay", &am.wind.low, &am.wind.high);
            }
            if (on) {
                std::lock_guard<std::mutex> lock(am.guard);
                auto a = Find(*wind, "aim_speed");
                am.wind.aim = a ? (float)a->number / 100.f : 1.f;
            }
            if (!on && was) {
                am.windAiming = false;
                game::ActionCancelRequest(game::kWindCharge);
            } // cancel the pending action on disable
            {
                static Module* abrm = ModuleById("auto_block_reset");
                static bool awas = false;
                const bool aon = abrm && abrm->enabled;
                game::Rotations().enabled[game::kRotAutoBlockReset] = aon;
                if (aon && !awas) {
                    std::lock_guard<std::mutex> lock(am.guard);
                    am.abr.request = true;
                    am.abr.silentRotate = Flag(*abrm, "silent_rotate", true);
                    am.abr.ghost = Flag(*abrm, "ghost_place", true);
                    auto sb = Find(*abrm, "switch_back_delay");
                    am.abr.switchBack = sb ? (int)sb->number : 50;
                    auto ms = Find(*abrm, "max_stack");
                    am.abr.maxStack = ms ? (int)ms->number : 1;
                }
                if (!aon && awas) {
                    game::ActionCancelRequest(game::kAutoBlockReset); // cancel the pending action on disable
                }
                awas = aon;
                if (aon) {
                    hooks.wantActions = true;
                    hooks.wantRotations = true;
                }
                if (am.abrDone.exchange(false)) {
                    const int why = am.abrWhy.exchange(0);
                    if (abrm && abrm->enabled) {
                        abrm->enabled = false;
                        frame.ui.Persist(*abrm);
                        awas = false;
                        game::ActionCancelRequest(game::kAutoBlockReset);
                        // one-shot module: say why it switched itself off when it placed nothing
                        if (why) {
                            frame.ui.Notify("Auto Block Reset",
                                            why == 2   ? "No spot under you: press the key, then jump"
                                            : why == 3 ? "No blocks in your hotbar"
                                            : why == 4 ? "Interrupted before it could place"
                                                       : "You cannot place blocks right now");
                        }
                    }
                }
            }
            {
                static Module* pearl = ModuleById("pearl_catch");
                static bool pwas = false;
                const bool pon = pearl && pearl->enabled;
                game::Rotations().enabled[game::kRotPearlCatch] = pon;
                if (pon) {
                    std::lock_guard<std::mutex> lock(am.guard);
                    if (!pwas) {
                        am.pearl.request = true;
                        auto md = Find(*pearl, "aim_mode");
                        am.pearl.upward = !md || md->text != "Current Aim";
                        am.pearl.silentUse = Flag(*pearl, "silent_use", false);
                        auto cd = Find(*pearl, "charge_delay");
                        am.pearl.chargeDelay = cd ? (int)cd->number : 0;
                    }
                    am.pearl.silentAim = Flag(*pearl, "silent_aim", true);
                    auto a = Find(*pearl, "aim_speed");
                    am.pearl.aim = a ? (float)a->number / 100.f : 1.f;
                }
                if (!pon && pwas) {
                    am.pearlActive = false;
                    game::ActionCancelRequest(game::kPearlCatch);
                }
                pwas = pon;
                if (pon) {
                    hooks.wantActions = true;
                    hooks.wantRotations = true;
                }
                if (am.pearlDone.exchange(false)) {
                    const bool mine = pearl && pearl->enabled;
                    ended(game::kPearlCatch,
                          "Pearl Catch",
                          "Needs an ender pearl and a wind charge in your hotbar",
                          "",
                          mine);
                    if (mine) {
                        pearl->enabled = false;
                        frame.ui.Persist(*pearl);
                        pwas = false;
                        am.pearlActive = false;
                        game::ActionCancelRequest(game::kPearlCatch);
                    }
                }
            }
            was = on;
            if (on) {
                hooks.wantActions = true;
                hooks.wantRotations = true;
            }
            if (am.windDone.exchange(false)) {
                const bool mine = wind && wind->enabled;
                ended(game::kWindCharge,
                      "Wind Charge",
                      "No wind charge in your hotbar",
                      "Use it while standing on the ground",
                      mine);
                if (mine) {
                    wind->enabled = false;
                    frame.ui.Persist(*wind);
                    was = false;
                    am.windAiming = false;
                    game::ActionCancelRequest(game::kWindCharge);
                }
            }
        }
    }
}

static void SyncDelayedPackets(const FrameOptions& frame) {
    // Blink, Fake Lag (game_lag.hpp): hold outgoing packets and release them later.
    {
        static Module* bl = ModuleById("blink");
        static bool was = false;
        auto& b = game::Blink();
        const bool on = bl && bl->enabled && !frame.pauseLag;
        if (on) {
            auto t = Find(*bl, "type");
            b.movementOnly = t && t->text == "Movement Only";
            {
                auto dir = Find(*bl, "direction");
                b.bothWays = dir && dir->text == "Bi-directional";
            }
            b.autoSend = Flag(*bl, "auto_send", false);
            auto th = Find(*bl, "send_threshold");
            b.threshold = th ? (int)th->number : 40;
        }
        if (on && !was) {
            b.hasReal = false;
        }
        b.enabled = on;
        if (!on && was) {
            game::LagRelease(1);
        }
        was = on;
    }
    {
        static Module* fl = ModuleById("fake_lag");
        static Module* teamsM = ModuleById("teams");
        static bool was = false;
        auto& f = game::FakeLag();
        const bool on = fl && fl->enabled && !frame.pauseLag;
        if (on) {
            auto md = Find(*fl, "mode");
            f.freezeMode = md && md->text == "Freeze";
            auto mx = Find(*fl, "max_freeze");
            f.maxFreeze = mx ? (int)mx->number : 400;
            auto cd = Find(*fl, "cooldown");
            f.cooldown = cd ? (int)cd->number : 100;
            f.onlyTarget = Flag(*fl, "only_when_target", false);
            auto tr = Find(*fl, "target_range");
            f.range = tr ? (float)tr->number : 6.f;
            nickel::visual::TeamRules rules = TeamRulesOf(teamsM);
            rules.names.clear();
            f.teams = rules;
        }
        f.enabled = on;
        if (!on && was) {
            game::LagRelease(0);
        }
        was = on;
    }
    if (game::LagAnyActive()) {
        static bool ready = false;
        if (!ready) {
            ready = game::InstallFreeLookHooks(WriteLog) == 1 && game::InstallLagHooks(WriteLog) == 1;
            if (ready) {
                game::Lag().active = game::LagAnyActive;
                game::lagBlinkEvent = game::BlinkEvent;
                game::lagFakeEvent = game::FakeLagEvent;
                game::lagFakePass = game::FakeLagPass;
                game::lagGameUpdate = game::LagGameUpdate;
            }
        }
        if (ready && (game::Blink().bothWays || game::FakeLag().freezeMode)
            && game::InstallEvents(WriteLog) == 1 && game::InstallReceiveHooks(WriteLog) == 1) {
            game::receiveLag = game::LagReceive;
        }
    } // incoming packets held too
}

static void SyncDerp(HookRequests& hooks) {
    // Derp (game_rotation.hpp): submits a rotation request every GameUpdate through the rotation manager.
    {
        static Module* derp = ModuleById("derp");
        const bool on = derp && derp->enabled;
        game::Rotations().enabled[game::kRotDerp] = on;
        if (on) {
            auto mode = Find(*derp, "mode");
            game::Derp().mode = !mode || mode->text == "Camera" ? 0 : (mode->text == "Entity" ? 1 : 2);
            auto sp = Find(*derp, "speed");
            game::Derp().speed = sp ? (float)sp->number / 100.f : 1.f;
            hooks.wantRotations = true;
        }
    }
}

static void SyncAutoRotation(HookRequests& hooks) {
    // Auto 360 (game_rotation.hpp): one eased full turn per activation through the rotation manager.
    {
        static Module* a3 = ModuleById("auto_360");
        const bool on = a3 && a3->enabled;
        auto& s = game::Auto360();
        static bool was = false;
        if (on) {
            auto mode = Find(*a3, "mode");
            s.mode = !mode || mode->text == "Camera" ? 0 : (mode->text == "Entity" ? 1 : 2);
            auto sp = Find(*a3, "speed");
            s.speed = sp ? (float)sp->number / 100.f : 0.7f;
            if (!was) {
                s.start = true;
            }
            hooks.wantRotations = true;
        }
        was = on;
        game::Rotations().enabled[game::kRotAuto360] = on;
    }
}

static void SyncActions(const FrameOptions& frame, HookRequests& hooks) {
    SyncQueuedActions(frame, hooks);
    SyncDelayedPackets(frame);
    SyncDerp(hooks);
    SyncAutoRotation(hooks);
}
