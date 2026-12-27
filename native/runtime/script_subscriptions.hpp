// Script event subscriptions and the shared receive hook.
#pragma once

static void SyncScriptEvents(HookRequests& hooks) {
    // Luau scripts: game tick, outgoing commands and packets, incoming events (chat, packets, containers), attacks.
    if (ScriptsAnyRunning()) {
        using nickel::script::Bit;
        const ScriptEventMask want = ScriptsWantedEvents();
        game::InstallMapHooks(WriteLog);
        game::scriptTick = ScriptsTick;
        game::utilityTick = game::UtilityTick;
        if (game::InstallSendHook(WriteLog) == 1) {
            game::scriptSend = ScriptsSend;
            game::sendUtility = game::UtilitySend;
        }
        if (want
            & (Bit(ScriptEvent::Chat) | Bit(ScriptEvent::PacketReceive) | Bit(ScriptEvent::ContainerOpen)
               | Bit(ScriptEvent::ContainerClose) | Bit(ScriptEvent::Teleport))) {
            hooks.wantReceive = true;
            game::scriptReceive = ScriptsReceive;
        }
        if (want & (Bit(ScriptEvent::Jump) | Bit(ScriptEvent::Move))) {
            if (game::InstallFreeCameraHooks(WriteLog) == 1) {
                game::jumpPre = JumpPreAll;
                game::jumpPost = JumpPostAll;
                game::jumpCancel = ScriptsJumpCancel;
                game::sprintScript = ScriptsMoveGuarded;
            }
        }
        if (ScriptsWantRotations()) {
            hooks.wantRotations = true;
        }
        if (ScriptsWantActions() && game::InstallScreenHook(WriteLog) == 1) { // mod:useItem
            game::screenUtility = game::ActionGameUpdate;
            game::actionReceive = game::ActionReceive;
        }
        if ((want & Bit(ScriptEvent::Attack)) && game::InstallEvents(WriteLog) == 1) {
            game::scriptAttack = ScriptsAttack;
        }
    }
    if (game::Replenish().enabled) {
        hooks.wantReceive = true;
    }
    // The action queue must see the slot packets of the server (ActionReceive), whatever module uses it.
    if (game::actionReceive) {
        hooks.wantReceive = true;
    }
    if (hooks.wantReceive && game::InstallEvents(WriteLog) == 1 && game::InstallReceiveHooks(WriteLog) == 1) {
        game::receiveUtility = game::UtilityReceive;
    }
}
