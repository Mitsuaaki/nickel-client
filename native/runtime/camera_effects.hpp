// Full brightness, time, bob and hurt tint after hooks are ready.
#pragma once

// Profiles without the mode setting use both paths.
static nickel::lighting::Plan BrightnessPlan() {
    static Module* item = ModuleById("full_bright");
    if (!item) return {};
    const auto* mode = Find(*item, "mode");
    return nickel::lighting::plan(item->enabled, mode ? std::string_view(mode->text) : std::string_view{},
                                  SettingNumber(*item, "intensity", 100));
}

static void EndCameraSettings(const FrameOptions& frame, const nickel::lighting::Plan& lighting) {
    {
        static Module* clock = ModuleById("time_changer");
        static Module* bob = ModuleById("no_camera_bob");
        static Module* hurt = ModuleById("hurt_color");
        auto& camera = game::Camera();
        if (lighting.game > 0) {
            game::InstallLightHooks(WriteLog);
            // Option reads can fail briefly during world changes. The base light stays active either way.
            static double next = 0;
            const double now = frame.time;
            if (camera.brightness.load(std::memory_order_relaxed) <= 0 || now >= next || next > now + 2) {
                int mode = 0;
                if (game::OptionValue(0x2bf, &mode)) {
                    const bool effect = mode == 2 && game::InstallEffectHook(WriteLog) == 1;
                    camera.vibrant.store(effect, std::memory_order_relaxed);
                    next = now + 2;
                } else {
                    next = now + .25;
                }
            }
        }
        camera.brightness.store(lighting.game, std::memory_order_relaxed);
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
        static bool told[10]{};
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
        once(9, camera.customSeen != 0, "Custom FOV: first field of view changed");
        once(2, camera.lightSeen != 0, "Full Bright: first light block changed");
        once(3, camera.timeSeen != 0, "Time Changer: first time value replaced");
        once(4, camera.hurtSeen != 0, "Hurt Color: first hurt colour replaced");
        once(5,
             camera.lightFault != 0,
             "Full Bright: light texture path disabled after a fault");
        once(7, camera.visionSeen != 0, "Full Bright: first Vibrant Visuals effect changed");
        once(8, camera.visionFault != 0, "Full Bright: frame effect path disabled after a fault");
        once(6,
             camera.hurtFault != 0,
             "Hurt Color: a fault was caught in a game hook; Hurt Color is disabled until the game restarts");
    }
}
