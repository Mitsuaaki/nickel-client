// Full brightness, time, bob and hurt tint after hooks are ready.
#pragma once

static void EndCameraSettings(const FrameOptions& frame) {
    {
        static Module* bright = ModuleById("full_bright");
        static Module* clock = ModuleById("time_changer");
        static Module* bob = ModuleById("no_camera_bob");
        static Module* hurt = ModuleById("hurt_color");
        auto& camera = game::Camera();
        const bool lit = bright && bright->enabled;
        if (lit) {
            game::InstallLightHooks(WriteLog);
            float intensity = 100;
            for (auto& setting : bright->settings) {
                if (setting.kind == "number") {
                    intensity = (float)setting.number;
                }
            }
            camera.brightness = intensity / 100;
            // Keep the last known renderer across transient option read failures during world changes.
            static double next = 0;
            const double now = frame.time;
            if (!camera.fullBright || now >= next) {
                int mode = 0;
                if (game::OptionValue(0x2bf, &mode)) {
                    // Vibrant Visuals is only reachable through the effect hook; without it keep the light path.
                    const bool effect = mode == 2 && game::InstallEffectHook(WriteLog) == 1;
                    static bool warned = false;
                    if (mode == 2 && !effect && !warned) {
                        warned = true;
                        if (WriteLog) {
                            WriteLog("Full Bright: frame effects hook unavailable; using the light path, which may not "
                                     "show under Vibrant Visuals");
                        }
                    }
                    InterlockedExchange(&camera.vibrant, effect ? 1 : 0);
                    next = now + 2;
                } else {
                    next = now + .25;
                }
            }
        }
        InterlockedExchange(&camera.fullBright, lit ? 1 : 0);
        const bool timed = clock && clock->enabled;
        if (timed) {
            game::InstallTimeHook(WriteLog);
            camera.time = SettingNumber(*clock, "time", 0);
        }
        InterlockedExchange(&camera.timeChanger, timed ? 1 : 0);
        const bool still = bob && bob->enabled;
        if (still) {
            game::InstallBobHook(WriteLog);
        }
        InterlockedExchange(&camera.noBob, still ? 1 : 0);
        const bool tinted = hurt && hurt->enabled;
        if (tinted) {
            game::InstallHurtHooks(WriteLog);
            auto setting = Find(*hurt, "color");
            const ImVec4 color = setting && setting->kind == "color" && setting->text.size() == 9
                                         ? ParseColor(setting->text)
                                         : ImVec4(1, 0, 0, .6f);
            camera.hurt[0] = color.x;
            camera.hurt[1] = color.y;
            camera.hurt[2] = color.z;
            camera.hurt[3] = color.w;
        }
        InterlockedExchange(&camera.hurtColor, tinted ? 1 : 0);
        static bool told[8]{};
        auto once = [&](int i, bool when, const char* text) {
            if (when && !told[i]) {
                told[i] = true;
                if (WriteLog) {
                    WriteLog(text);
                }
            }
        };
        once(0,
             camera.fault != 0,
             "Zoom, Custom FOV: a fault was caught in the game hook; both are disabled until the game restarts");
        once(1, camera.fovSeen != 0, "Zoom: first field of view changed");
        once(7, camera.customSeen != 0, "Custom FOV: first field of view changed");
        once(2, camera.lightSeen != 0, "Full Bright: first light block changed");
        once(3, camera.timeSeen != 0, "Time Changer: first time value replaced");
        once(4, camera.hurtSeen != 0, "Hurt Color: first hurt colour replaced");
        once(5,
             camera.lightFault != 0,
             "Full Bright: a fault was caught in a game hook; Full Bright is disabled until the game restarts");
        once(6,
             camera.hurtFault != 0,
             "Hurt Color: a fault was caught in a game hook; Hurt Color is disabled until the game restarts");
    }
}
