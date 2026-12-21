// Shared options for one render frame. Session metadata is only used for local file and presence sharing.
#pragma once

struct FrameOptions {
    FrameUi& ui;
    bool rakNetFallback, forceRakNet;
    double time;
    bool pauseLag, pauseDelays, pauseTiming;
    Module* users;
    nickel::trials::Session session;
};

static nickel::trials::Session ReadSession(Module* users) {
    static Module* simIds = ModuleById("spoofer");
    static Module* simEdition = ModuleById("edition_faker");
    auto& trial = nickel::trials::Current();
    const bool idsOn = ModuleEnabled(simIds), editionOn = ModuleEnabled(simEdition);
    if (!idsOn && !editionOn && !trial.active && !ModuleEnabled(users)) {
        return {};
    }
    game::Server endpoint{};
    const bool joined = game::ReadServer(&endpoint);
    const auto session = nickel::trials::Session::From(joined, endpoint.singleplayer, endpoint.address, endpoint.port);
    if (idsOn || editionOn || trial.active) {
        const auto platform = editionOn ? Find(*simEdition, "platform") : nullptr;
        const unsigned fields = idsOn ? ((Flag(*simIds, "device_id", true) ? 1u : 0u)
                                         | (Flag(*simIds, "self_signed_id", true) ? 2u : 0u)
                                         | (Flag(*simIds, "client_random_id", true) ? 4u : 0u)
                                         | (Flag(*simIds, "device_model", true) ? 8u : 0u)
                                         | (Flag(*simIds, "guest_preview", false) ? 16u : 0u))
                                      : 0u;
        static const std::wstring folder = NickelDataFolder();
        trial.Update(session, fields, platform ? platform->text : "", folder, GetTickCount64());
    }
    return session;
}

static FrameOptions ReadFrameOptions(double time, FrameUi& ui, bool rakNetFallback, bool forceRakNet) {
    static Module* disabler = ModuleById("disabler");
    static Module* users = ModuleById("nickel_users");
    static Module* mouseBuffer = ModuleById("raw_input_buffer");
    const auto window = ModuleEnabled(mouseBuffer) ? Find(*mouseBuffer, "window") : nullptr;
    nickel::practice::Input().Configure(window && ui.GameplayAllowed() ? std::clamp(int(window->number), 5, 80) : 0);
    const bool pauseLag = ModuleEnabled(disabler);
    const bool pauseDelays = pauseLag && Flag(*disabler, "pause_delays", true);
    const bool pauseTiming = pauseLag && Flag(*disabler, "pause_timing", true);
    return {ui, rakNetFallback, forceRakNet, time, pauseLag, pauseDelays, pauseTiming, users, ReadSession(users)};
}
