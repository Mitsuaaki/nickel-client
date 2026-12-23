// Rules of Player Log (game_player_log.hpp): which changes of the server's player list are told, and how they read in
// the chat and in the file. Plain data, no game access.
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace nickel::player_log {

inline constexpr uint64_t kSettleMs = 5000; // a new list can come in several parts: it is only learned during this time
inline constexpr uint64_t kListMs = 30000;  // time given to a server that has not sent any entry yet
inline constexpr uint64_t kRefillMs = 8000; // a server that moves the player empties the list and fills it again sooner
inline constexpr size_t kChatLines = 8;     // more changes than this in one comparison become one line
inline constexpr char kYellow[] = "\xc2\xa7\x65"; // colour codes of the game: yellow (e), grey (7), back to normal (r)
inline constexpr char kGrey[] = "\xc2\xa7\x37";
inline constexpr char kPlain[] = "\xc2\xa7\x72";

struct Player {
    uint64_t key = 0;
    std::string name;
};

using Players = std::vector<Player>; // sorted by key, one entry for each key

struct Changes {
    std::vector<std::string> joined, left;
};

struct Watch {
    Players known, last; // the players told so far, and the list of the previous comparison
    uint64_t started = 0, settled = 0, emptied = 0;
    bool ready = false;
};

// The unique id of a list entry. Entries without one (0 or -1) are told apart by their name.
inline uint64_t Key(uint64_t id, const std::string& name) {
    if (id != 0 && id != ~uint64_t{0}) {
        return id;
    }
    uint64_t hash = 14695981039346656037ull;
    for (const char c : name) {
        hash = (hash ^ static_cast<unsigned char>(c)) * 1099511628211ull;
    }
    return hash;
}

// A name without the spaces around it: empty for the blank entries some servers use to lay out their list.
inline std::string Trimmed(const std::string& name) {
    const size_t first = name.find_first_not_of(' ');
    return first == std::string::npos ? "" : name.substr(first, name.find_last_not_of(' ') - first + 1);
}

inline void Sort(Players& players) {
    const auto before = [](const Player& a, const Player& b) {
        return a.key != b.key ? a.key < b.key : a.name < b.name;
    };
    std::sort(players.begin(), players.end(), before);
    const auto same = [](const Player& a, const Player& b) {
        return a.key == b.key;
    };
    players.erase(std::unique(players.begin(), players.end(), same), players.end());
}

inline const Player* Find(const Players& players, uint64_t key) {
    const auto before = [](const Player& player, uint64_t wanted) {
        return player.key < wanted;
    };
    const auto at = std::lower_bound(players.begin(), players.end(), key, before);
    return at != players.end() && at->key == key ? &*at : nullptr;
}

// None of the players told so far is in the list any more. The name is compared too: two servers can use the same id.
inline bool AllGone(const Players& known, const Players& now) {
    return std::none_of(known.begin(), known.end(), [&](const Player& player) {
        const Player* here = Find(now, player.key);
        return here != nullptr && here->name == player.name;
    });
}

// Compares the list, without the local player, with the players told so far. `entries` counts the local player too, so
// 0 means that the server has not sent a list. Nothing is told while a list is new, nor when the player is moved to
// another server: the list then empties and fills again, or several players are replaced between two comparisons, or more
// than kChatLines of them are gone at once. With fewer players, or a single other one, this cannot be told from people
// leaving and joining, so those changes are told.
// A change counts once two comparisons in a row show it: an entry that is added and removed at once is not a player.
inline Changes Compare(Watch& watch, Players now, size_t entries, uint64_t ms) {
    Changes changes;
    const bool several = watch.known.size() > 1;
    const bool refilled = watch.emptied != 0 && !now.empty() && (several || now.size() > 1);
    const bool swapped = several && !now.empty() && ms >= watch.settled && AllGone(watch.known, now);
    if (!watch.ready || refilled || swapped) {
        watch = Watch{};
        watch.ready = true;
        watch.started = ms;
        watch.settled = ms + kSettleMs;
    }
    if (entries == 0 && ms - watch.started < kListMs) {
        watch.settled = ms + kSettleMs;
    }
    if (ms < watch.settled) {
        watch.known = now;
        watch.last = std::move(now);
        return changes;
    }
    if (now.empty() && !watch.known.empty()) {
        if (watch.emptied == 0) {
            watch.emptied = ms;
        }
        if (ms - watch.emptied < kRefillMs) {
            return changes;
        }
        if (watch.known.size() > kChatLines) { // so many at once: another server, where nobody else is
            watch = Watch{};
            return changes;
        }
        watch.last.clear();
    }
    watch.emptied = 0;
    Players known;
    for (const Player& player : watch.known) {
        const Player* here = Find(now, player.key);
        if (here != nullptr || Find(watch.last, player.key) != nullptr) {
            known.push_back(here != nullptr ? *here : player);
        } else {
            changes.left.push_back(player.name);
        }
    }
    for (const Player& player : now) {
        if (Find(watch.known, player.key) == nullptr && Find(watch.last, player.key) != nullptr) {
            known.push_back(player);
            changes.joined.push_back(player.name);
        }
    }
    Sort(known);
    watch.known = std::move(known);
    watch.last = std::move(now);
    return changes;
}

// One chat line with the numbers, when naming everyone would fill the chat.
inline std::string Summary(size_t joined, size_t left) {
    std::string line;
    if (joined != 0) {
        line = kYellow + std::to_string(joined) + (joined == 1 ? " player" : " players") + kPlain + " joined";
    }
    if (joined != 0 && left != 0) {
        line += " and " + (kYellow + std::to_string(left)) + kPlain + " left";
    } else if (left != 0) {
        line = kGrey + std::to_string(left) + " players left";
    }
    return line + " the server";
}

// Chat lines of one comparison, worded and coloured like those of Visual Range. Who left comes first: a player who
// reconnects quickly under a new id is then last seen joining.
inline std::vector<std::string> ChatLines(const Changes& changes, bool leaves) {
    const size_t joined = changes.joined.size(), left = leaves ? changes.left.size() : 0;
    if (joined + left > kChatLines) {
        return {Summary(joined, left)};
    }
    std::vector<std::string> lines;
    for (size_t i = 0; i < left; ++i) {
        lines.push_back(kGrey + changes.left[i] + " left the server");
    }
    for (const std::string& name : changes.joined) {
        lines.push_back(kYellow + name + kPlain + " joined the server");
    }
    return lines;
}

// One line of the file, such as "2026-12-23 20:15:04 + Name (play.example.net:19132)".
inline std::string FileLine(const std::string& time, char sign, const std::string& name, const std::string& place) {
    return time + ' ' + sign + ' ' + name + (place.empty() ? "" : " (" + place + ")") + "\r\n";
}

} // namespace nickel::player_log
