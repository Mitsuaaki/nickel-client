// Shared options for one render frame. Session metadata is only used for local file and presence sharing.
#pragma once

struct FrameOptions {
    FrameUi& ui;
    bool rakNetFallback, forceRakNet, guestServers;
    double time;
    bool pauseLag, pauseDelays, pauseTiming;
    Module* users;
    nickel::trials::Session session;
};

static nickel::trials::Session ReadSession(Module* users) {
    static Module* simEdition = ModuleById("edition_faker");
    auto& trial = nickel::trials::Current();
    const bool editionOn = ModuleEnabled(simEdition);
    if (!editionOn && !trial.active && !ModuleEnabled(users)) {
        return {};
    }
    game::Server endpoint{};
    const bool joined = game::ReadServer(&endpoint);
    const auto session = nickel::trials::Session::From(joined, endpoint.singleplayer, endpoint.address, endpoint.port);
    if (editionOn || trial.active) {
        const auto platform = editionOn ? Find(*simEdition, "platform") : nullptr;
        static const std::wstring folder = NickelDataFolder();
        trial.Update(session, 0, platform ? platform->text : "", folder, GetTickCount64());
    }
    return session;
}

static FrameOptions ReadFrameOptions(double time, FrameUi& ui, bool rakNetFallback, bool forceRakNet, bool guestServers = false) {
    static Module* disabler = ModuleById("disabler");
    static Module* users = ModuleById("nickel_users");
    static Module* mouseBuffer = ModuleById("raw_input_buffer");
    const auto window = ModuleEnabled(mouseBuffer) ? Find(*mouseBuffer, "window") : nullptr;
    nickel::practice::Input().Configure(window && ui.GameplayAllowed() ? std::clamp(int(window->number), 5, 80) : 0);
    const bool pauseLag = ModuleEnabled(disabler);
    const bool pauseDelays = pauseLag && Flag(*disabler, "pause_delays", true);
    const bool pauseTiming = pauseLag && Flag(*disabler, "pause_timing", true);
    return {ui, rakNetFallback, forceRakNet, guestServers, time, pauseLag, pauseDelays, pauseTiming, users, ReadSession(users)};
}
