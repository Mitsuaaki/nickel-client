// Resource packs and Discord presence.
#pragma once

static void SyncSession(const FrameOptions& frame) {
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
