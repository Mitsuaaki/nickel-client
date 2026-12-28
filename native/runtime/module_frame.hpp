// Apply module settings in dependency order on the render thread, before drawing world overlays.
// Included at the menu integration point so the existing single hook instances and UI callbacks are shared.
#pragma once

namespace runtime {
#include "frame_options.hpp"

struct HookRequests {
    bool wantActions = false, wantRotations = false, wantReceive = false;
};

#include "visual_settings.hpp"
#include "camera_settings.hpp"
#include "utility_settings.hpp"
#include "action_settings.hpp"
#include "inventory_settings.hpp"
#include "movement_settings.hpp"
#include "world_settings.hpp"
#include "packet_settings.hpp"
#include "combat_settings.hpp"
#include "session_settings.hpp"
#include "target_settings.hpp"
#include "interaction_settings.hpp"
#include "script_subscriptions.hpp"
#include "camera_effects.hpp"

static void ApplyModuleFrame(const FrameOptions& frame, const nickel::lighting::Plan& lighting) {
    HookRequests hooks;
    SyncVisualSettings(frame);
    BeginCameraSettings(frame);
    SyncUtilities(frame);
    SyncActions(frame, hooks);
    SyncInventory(frame, hooks);
    // The client level tick always runs UtilityTick: it also keeps the item registry used by item descriptors on servers
    // (game_actions.hpp, DescriptorBuild); every subscriber inside tests its own module flag.
    if (game::InstallMapHooks(WriteLog) == 1) {
        game::utilityTick = game::UtilityTick;
    }
    game::RakNetFallback(frame.rakNetFallback, WriteLog);
    game::ForceRakNet(frame.forceRakNet, WriteLog); // Settings > Connection
    game::GuestServers(frame.guestServers, WriteLog);
    game::InstallTransportDetection(WriteLog);
    game::PollTransport(WriteLog);
    game::screenNameLog = WriteLog;
    game::InstallScreenHook(WriteLog);
    frame.ui.PumpScreens();
    SyncMovement(frame, hooks);
    SyncWorldActions(frame, hooks);
    SyncPacketSettings(frame, hooks);
    SyncCombat(frame, hooks);
    SyncSession(frame);
    SyncTargeting(frame, hooks);
    SyncInteraction(frame, hooks);
    SyncScriptEvents(hooks);
    EndCameraSettings(frame, lighting);
}
} // namespace runtime
