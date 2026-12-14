// Network event subscriptions and packet filters.
#pragma once

static void SyncPacketToggle(const FrameOptions& frame) {
    // No Packet: subscriber of the shared packet-send hook.
    {
        static Module* block = ModuleById("no_packet");
        auto& n = game::NoPacket();
        const bool on = block && block->enabled && !frame.pauseTiming;
        AcquireSRWLockExclusive(&n.lock);
        n.enabled = on;
        if (on) {
            n.filter = Flag(*block, "filter", false);
            n.ids.clear();
            if (auto list = Find(*block, "blocked_ids")) {
                for (auto& e : SplitList(list->text)) {
                    char* end{};
                    const long v = strtol(e.c_str(), &end, 10);
                    if (end && !*end && !e.empty()) {
                        n.ids.push_back((int)v);
                    }
                }
            }
        }
        ReleaseSRWLockExclusive(&n.lock);
        if (on && game::InstallSendHook(WriteLog) == 1) {
            game::sendUtility = game::UtilitySend;
        }
    }
}

static void SyncPacketFilters(HookRequests& hooks) {
    // Packet Logger, Nick Hider, Auto Sign, Insta Break (game_utility_packets.hpp).
    auto ids = [&](Module& m, const char* id) {
        std::vector<int> out;
        if (auto list = Find(m, id)) {
            for (auto& e : SplitList(list->text)) {
                char* end{};
                const long v = strtol(e.c_str(), &end, 10);
                if (end && !*end && !e.empty()) {
                    out.push_back((int)v);
                }
            }
        }
        return out;
    };
    {
        static Module* logger = ModuleById("packet_logger");
        auto& l = game::PacketLogger();
        const bool on = logger && logger->enabled;
        {
            std::lock_guard<std::mutex> lock(l.guard);
            l.enabled = on;
            if (on) {
                l.receiveOnly = Flag(*logger, "receive_only", false);
                l.sendOnly = Flag(*logger, "send_only", false);
                l.white = Flag(*logger, "whitelist", false);
                l.black = Flag(*logger, "blacklist", false);
                l.whiteIds = ids(*logger, "whitelisted_ids");
                l.blackIds = ids(*logger, "blacklisted_ids");
            }
        }
        if (on) {
            hooks.wantReceive = true;
            if (game::InstallSendHook(WriteLog) == 1) {
                game::sendUtility = game::UtilitySend;
            }
        }
    }
    {
        static Module* nick = ModuleById("nick_hider");
        auto& n = game::NickHider();
        const bool on = nick && nick->enabled;
        {
            std::lock_guard<std::mutex> lock(n.guard);
            n.enabled = on;
            if (on) {
                auto name = Find(*nick, "name");
                n.name = name ? name->text : "";
                n.scoreboard = Flag(*nick, "scoreboard", true);
            }
        }
        if (on) {
            hooks.wantReceive = true;
            if (game::InstallActorHooks(WriteLog) == 1) {
                game::tagRename = game::NickHiderTag;
            }
        }
    }
    {
        static Module* sign = ModuleById("auto_sign");
        auto& a = game::AutoSign();
        const bool on = sign && sign->enabled;
        {
            std::lock_guard<std::mutex> lock(a.guard);
            a.enabled = on;
            if (on) {
                auto text = Find(*sign, "text");
                a.lines = text ? SplitList(text->text) : std::vector<std::string>{};
                if (a.lines.size() > 4) {
                    a.lines.resize(4);
                }
                auto side = Find(*sign, "side");
                a.both = side && side->text == "Both";
            } else {
                a.spots.clear();
            }
        }
        if (on) {
            hooks.wantReceive = true;
            game::InstallBlockActionHooks(WriteLog);
        }
    }
    {
        static Module* insta = ModuleById("insta_break");
        auto& ib = game::InstaBreak();
        const bool on = insta && insta->enabled;
        {
            std::lock_guard<std::mutex> lock(ib.guard);
            ib.enabled = on;
            if (on) {
                auto mode = Find(*insta, "mode");
                ib.client = !mode || mode->text != "Packet";
                {
                    auto pk = Find(*insta, "packets");
                    ib.packets = pk ? (int)pk->number : 10;
                }
                ib.haste = Flag(*insta, "haste", true);
                ib.white = Flag(*insta, "block_whitelist", false);
                auto list = Find(*insta, "whitelisted_blocks");
                ib.blocks = list ? SplitList(list->text) : std::vector<std::string>{};
            }
        }
        if (on) {
            hooks.wantReceive = true; // UpdateBlockPacket confirms each instant break (InstaConfirmWork)
            game::InstallBlockActionHooks(WriteLog);
            if (game::InstallSendHook(WriteLog) == 1) {
                game::sendUtility = game::UtilitySend;
            }
        }
    }
    if (hooks.wantActions) {
        hooks.wantReceive = true;
    }
}

static void SyncPacketSettings(const FrameOptions& frame, HookRequests& hooks) {
    SyncPacketToggle(frame);
    SyncPacketFilters(hooks);
}
