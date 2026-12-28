// Resource packs and Discord presence.
#pragma once

static void SyncSession(const FrameOptions& frame) {
    {
        static Module* ids = ModuleById("spoofer");
        using namespace nickel::login_ids;
        const unsigned fields = ids ? (Flag(*ids,"device_id",true)?kDevice:0u)
            | (Flag(*ids,"self_signed_id",true)?kSelfSigned:0u)
            | (Flag(*ids,"client_random_id",true)?kClientRandom:0u)
            | (Flag(*ids,"device_model",true)?kModel:0u)
            | (Flag(*ids,"uuid",true)?kUuid:0u) : 0u;
        game::ConfigureLoginIds(ModuleEnabled(ids),fields,WriteLog);
    }
    {
        static Module* ef = ModuleById("edition_faker");
        auto& s = game::EditionFaker();
        const bool on = ModuleEnabled(ef);
        const auto* setting = ef ? Find(*ef,"platform") : nullptr;
        const auto* selected = setting ? &nickel::edition::PlatformFor(setting->text) : &nickel::edition::kDefaultPlatform;
        if (s.selected.load() != selected) s.selected = selected;
        if (!on && s.enabled) s.reported = nullptr;
        const auto* interaction = ef ? Find(*ef,"interaction_mode") : nullptr;
        const auto mode = interaction ? nickel::edition::InteractionFor(interaction->text) : nickel::edition::Interaction::Crosshair;
        s.interaction.store(mode, std::memory_order_relaxed);
        s.touch = ef && Flag(*ef,"touch_input",true);
        if (on) game::InstallEditionFaker(WriteLog);
        s.sendReady = on && s.state == 1 && game::InstallSendHook(WriteLog) == 1;
        game::sendEditionInput = s.sendReady ? game::EditionInput : nullptr;
        const bool touch = on && s.state == 1 && s.touch.load(std::memory_order_relaxed);
        const unsigned controls = touch
            ? (Flag(*ef,"smooth_stick",false) ? nickel::edition::kSmoothStick : 0u) |
              (Flag(*ef,"tap_crouch",false) ? nickel::edition::kTapCrouch : 0u)
            : 0u;
        s.playing = touch && frame.ui.GameplayAllowed();
        if (touch) game::InstallEditionSwing(WriteLog);
        if ((controls & nickel::edition::kSmoothStick) && game::InstallFreeCameraHooks(WriteLog) == 1)
            game::sprintTouchControls.store(game::EditionLocalInput, std::memory_order_release);
        if ((controls & nickel::edition::kTapCrouch) && game::InstallFreeLookHooks(WriteLog) == 1)
            game::updateEditionCrouch.store(game::EditionCrouchUpdate, std::memory_order_release);
        s.localControls.store(controls, std::memory_order_release);
        game::UpdateEditionControls(controls);
        game::receiveEditionTrace = on && s.state == 1 && game::InstallReceiveHooks(WriteLog) == 1
            ? game::EditionConnectionTrace : nullptr;
        s.enabled = on;
        static unsigned logged = 0;
        const unsigned generated = s.logins.load();
        if (generated != logged) {
            logged = generated;
            const auto* reported = s.reported.load();
            if (WriteLog && reported) {
                char message[96]{};
                snprintf(message,sizeof(message),"Edition Faker: platform %s (DeviceOS=%d)",reported->name,reported->deviceOs);
                WriteLog(message);
            }
        }
    }
    // Pack Switcher (game_pack_switcher.hpp, menu_packs.hpp): GameUpdate hook #30; turning it on from the menu opens the pack window.
    {
        static Module* ps = ModuleById("pack_switcher");
        static bool was = false;
        auto& s = game::PackSwitcher();
        const bool on = ps && ps->enabled;
        s.log = WriteLog;
        if (on && game::InstallFreeLookHooks(WriteLog) == 1) {
            if (!was && !s.busy) {
                s.pathTried = false;
            }
            game::InstallPackHook(WriteLog);
            game::packGameUpdate = game::PackSwitcherGameUpdate;
        } else if (on) {
            s.status = 5;
            s.pathTried = true;
        }
        s.enabled = on;
        if (on && !was) {
            frame.ui.OpenPacks();
        }
        was = on;
    }
    // Discord Presence (game_discord.hpp): a background thread talks to Discord; text is refreshed on GameUpdate #30.
    {
        static Module* dp = ModuleById("discord_presence");
        const bool on = dp && dp->enabled;
        game::DiscordSetEnabled(on, WriteLog);
        if (on && game::InstallFreeLookHooks(WriteLog) == 1) {
            game::discordGameUpdate = game::DiscordGameUpdate;
        }
    }
}
