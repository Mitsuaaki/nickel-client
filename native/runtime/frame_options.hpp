// Snapshot shared session options once before HUD and gameplay work.
#pragma once

struct FrameOptions {
    FrameUi& ui;
    bool rakNetFallback, forceRakNet;
    double time;
    bool practice, silentPractice, pauseLag, pauseDelays, pauseTiming;
    Module *bow, *lava, *users, *oreMap;
    nickel::trials::Scope localScope;
    unsigned port;
};

static FrameOptions ReadFrameOptions(double time, FrameUi& ui, bool rakNetFallback, bool forceRakNet) {
    static Module* localMode = ModuleById("disabler");
    static Module* simIds = ModuleById("spoofer");
    static Module* simEdition = ModuleById("edition_faker");
    auto& trial = nickel::trials::Current();
    const bool localOn = localMode && localMode->enabled, idsOn = simIds && simIds->enabled,
               editionOn = simEdition && simEdition->enabled;
    static Module* bow = ModuleById("fast_bow");
    static Module* lava = ModuleById("auto_lava");
    static Module* users = ModuleById("nickel_users");
    static Module* oreMap = ModuleById("seed_ore_esp");
    static Module* mouseBuffer = ModuleById("raw_input_buffer");
    static Module* assist = ModuleById("aim_assist");
    const auto* mode = ModuleEnabled(assist) ? Find(*assist, "mode") : nullptr;
    const bool silentPractice = mode && mode->text == "Silent Natural";
    game::Server endpoint{};
    auto localScope = nickel::trials::Scope::Other;
    if (localOn || idsOn || editionOn || trial.active || silentPractice || ModuleEnabled(bow) || ModuleEnabled(lava)
        || ModuleEnabled(users) || ModuleEnabled(oreMap) || ModuleEnabled(mouseBuffer)) {
        const bool known = game::ReadServer(&endpoint);
        const auto scope = nickel::trials::ScopeOf(known, endpoint.singleplayer, endpoint.address);
        localScope = scope;
        trial.paused = nickel::trials::Pause(scope, localOn, localOn && Flag(*localMode, "include_loopback", false));
        const auto platform = editionOn ? Find(*simEdition, "platform") : nullptr;
        const unsigned fields = idsOn ? ((Flag(*simIds, "device_id", true) ? 1u : 0u)
                                         | (Flag(*simIds, "self_signed_id", true) ? 2u : 0u)
                                         | (Flag(*simIds, "client_random_id", true) ? 4u : 0u)
                                         | (Flag(*simIds, "device_model", true) ? 8u : 0u))
                                      : 0u;
        static const std::wstring folder = NickelDataFolder();
        trial.Update(scope, endpoint.port, fields, platform ? platform->text : "", folder, GetTickCount64());
    } else {
        trial.paused = false;
    }
    const bool practice = localScope != nickel::trials::Scope::Other;
    const auto window = ModuleEnabled(mouseBuffer) ? Find(*mouseBuffer, "window") : nullptr;
    nickel::practice::Input().Configure(
            window && practice && ui.GameplayAllowed() ? std::clamp(int(window->number), 5, 80) : 0);
    const bool pauseLag = trial.paused;
    const bool pauseDelays = pauseLag && Flag(*localMode, "pause_delays", true);
    const bool pauseTiming = pauseLag && Flag(*localMode, "pause_timing", true);
    return {ui,
            rakNetFallback,
            forceRakNet,
            time,
            practice,
            silentPractice,
            pauseLag,
            pauseDelays,
            pauseTiming,
            bow,
            lava,
            users,
            oreMap,
            localScope,
            endpoint.port};
}
