// Player Log (Utility): level tick subscriber that tells in the chat who joins or leaves the server, near or far.
// - Source: the game's own player list (PlayerContainer, also read by Player List and Anti Bot), once a second on the
//   client level tick, the thread that changes it. A list that does not end where it started is skipped.
// - Which changes are told: game_player_log_rules.hpp. Another world or server starts again from its own list.
// - Save to File adds every change to player-log.txt, also the ones the chat only counts.
#pragma once
#include "game_packets.hpp"
#include "game_fault.hpp"
#include "game_items.hpp"
#include "game_player_log_rules.hpp"
#include "game_timer.hpp"
#include <atomic>
#include <cstdio>
#include <string>

namespace game {

inline constexpr size_t kPlayerLogBytes = 5000000;

struct PlayerLogShared {
    std::atomic<bool> enabled{false}, leaves{true}, save{false}; // written by the render thread
    std::atomic<bool> fresh{true};                               // the next list is a new start
    std::wstring file;                                           // set before the module is first enabled
    nickel::player_log::Watch watch;                             // from here on: game thread only
    uint64_t level = 0, next = 0;
    long world = 0;
    std::string pending; // lines the file has not taken yet
};

inline PlayerLogShared& PlayerLog() {
    static auto* shared = new PlayerLogShared;
    return *shared;
}

// The other players of the list, up to 4096 entries. Returns the number of entries, the local player included, or -1
// when the list cannot be read. Same nodes as ReadPlayerNames (game_events.hpp).
inline int ReadPlayerLogList(const Context& context, nickel::player_log::Players* out) {
    uint64_t container{}, head{}, size{}, node{}, mine{};
    uintptr_t element{};
    if (!PlayerContainer(context, &container) || !Read(container + 8, &head) || !head || !Read(container + 0x10, &size)
        || size > 4096 || !Read(head, &node)) {
        return -1;
    }
    const bool known =
            Element(context.registry, context.entity, "ActorUniqueIDComponent", 8, &element) && Read(element, &mine);
    const auto name = [](uint64_t at) {
        char text[256]{};
        return nickel::player_log::Trimmed(RawText(at, text, sizeof(text)) ? StripFormatting(text) : "");
    };
    const std::string self = name(context.actor + F_ACTOR(0xbe8));
    for (uint64_t i = 0; i < size; ++i) {
        uint64_t id{};
        if (!node || node == head || !Read(node + 0x20, &id)) {
            return -1;
        }
        const std::string player = name(node + 0x38);
        if (!player.empty() && player != self && !(known && id == mine)) {
            out->push_back({nickel::player_log::Key(id, player), player});
        }
        if (!Read(node, &node)) {
            return -1;
        }
    }
    if (node != head) {
        return -1;
    }
    nickel::player_log::Sort(*out);
    return static_cast<int>(size);
}

// Adds lines to the file. A file that would grow past 5 MB first keeps only its newest half.
inline bool AppendPlayerLog(const std::wstring& path, const std::string& lines) {
    const HANDLE file = CreateFileW(path.c_str(),
                                    GENERIC_READ | GENERIC_WRITE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE,
                                    nullptr,
                                    OPEN_ALWAYS,
                                    FILE_ATTRIBUTE_NORMAL,
                                    nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    LARGE_INTEGER at{};
    bool done = GetFileSizeEx(file, &at) != 0;
    std::string text = lines;
    if (done && at.QuadPart + lines.size() > kPlayerLogBytes) {
        std::string newest(kPlayerLogBytes / 2, '\0');
        DWORD count = 0;
        at.QuadPart = at.QuadPart > static_cast<LONGLONG>(newest.size()) ? at.QuadPart - newest.size() : 0;
        done = SetFilePointerEx(file, at, nullptr, FILE_BEGIN)
               && ReadFile(file, newest.data(), static_cast<DWORD>(newest.size()), &count, nullptr);
        newest.resize(count);
        const size_t cut = newest.find('\n'); // the first line is usually incomplete
        text = (cut == std::string::npos ? "" : newest.substr(cut + 1)) + lines;
        at.QuadPart = 0;
    }
    DWORD written = 0;
    done = done && SetFilePointerEx(file, at, nullptr, FILE_BEGIN)
           && WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) && written == text.size()
           && SetEndOfFile(file);
    CloseHandle(file);
    return done;
}

// The server for the file: its address, or that the world runs on this PC. Empty when the game does not tell.
inline std::string PlayerLogPlace() {
    Server server{};
    if (!ReadServer(&server)) {
        return "";
    }
    if (server.singleplayer) {
        return "local world";
    }
    return server.address[0] && server.port ? server.address + (":" + std::to_string(server.port)) : server.address;
}

// Saves every change. While another program locks the file, the lines wait for the next comparison.
inline void SavePlayerLog(const nickel::player_log::Changes& changes) {
    auto& log = PlayerLog();
    if (!log.save) {
        log.pending.clear();
        return;
    }
    if (!changes.joined.empty() || !changes.left.empty()) {
        SYSTEMTIME now{};
        GetLocalTime(&now);
        char time[32]{};
        snprintf(time,
                 sizeof(time),
                 "%04u-%02u-%02u %02u:%02u:%02u",
                 now.wYear,
                 now.wMonth,
                 now.wDay,
                 now.wHour,
                 now.wMinute,
                 now.wSecond);
        const std::string place = PlayerLogPlace();
        for (const std::string& name : changes.left) {
            log.pending += nickel::player_log::FileLine(time, '-', name, place);
        }
        for (const std::string& name : changes.joined) {
            log.pending += nickel::player_log::FileLine(time, '+', name, place);
        }
    }
    if (log.pending.empty()) {
        return;
    }
    if (AppendPlayerLog(log.file, log.pending)) {
        log.pending.clear();
        return;
    }
    static bool told = false;
    if (!told && utilityLog) {
        told = true;
        utilityLog("Player Log: player-log.txt cannot be written at the moment");
    }
    if (log.pending.size() > 65536) {
        log.pending.clear();
    }
}

inline void PlayerLogWork() {
    auto& log = PlayerLog();
    if (!log.enabled) {
        log.fresh = true;
        return;
    }
    const uint64_t now = GetTickCount64();
    if (now < log.next) {
        return;
    }
    Context context{};
    uint64_t level{};
    if (!Local(&context) || !Read(context.actor + F_ACTOR(0x200), &level) || !level) {
        log.fresh = true;
        return;
    }
    log.next = now + 1000;
    const long world = faultWorld;
    if (log.fresh.exchange(false) || log.level != level || log.world != world) {
        log.watch = {};
        log.level = level;
        log.world = world;
    }
    nickel::player_log::Players players;
    const int entries = ReadPlayerLogList(context, &players);
    if (entries < 0) {
        return;
    }
    const auto changes = nickel::player_log::Compare(log.watch, std::move(players), static_cast<size_t>(entries), now);
    for (const std::string& line : nickel::player_log::ChatLines(changes, log.leaves)) {
        ClientMessage(context, line);
    }
    SavePlayerLog(changes);
}

inline void PlayerLogTick() {
    static volatile long stopped = 0;
    GuardVoid("Player Log", &stopped, PlayerLogWork);
}

} // namespace game
