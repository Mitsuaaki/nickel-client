// The sign that starts a Nickel command in the chat and the switch that turns typed commands off
// (Settings > Chat: "Command prefix" and "Chat commands").
//
// Only the player sees that sign. Inside Nickel a command always reads ".name args": the parsers, the scripts and the
// saved command binds use that form, so a new prefix never breaks a bind. FromChat brings a typed line into it and
// Shown turns a text that names commands into what the player has to type.
//
// The settings page writes both values on the render thread; the chat hook reads them on the game thread.
#pragma once
#include <atomic>
#include <string>
#include <string_view>

namespace nickel::command {
inline std::atomic<char> prefix{'.'};
inline std::atomic<bool> inChat{true};

constexpr bool WordSign(char sign) {
    return (sign >= 'a' && sign <= 'z') || (sign >= 'A' && sign <= 'Z') || (sign >= '0' && sign <= '9');
}

// One printable ASCII sign that no word starts with. "/" is left to the commands of the game and "|" to the lists
// Nickel saves.
constexpr bool Allowed(int sign) {
    return sign > ' ' && sign < 127 && sign != '/' && sign != '|' && !WordSign(static_cast<char>(sign));
}

inline void SetPrefix(int sign) {
    prefix.store(Allowed(sign) ? static_cast<char>(sign) : '.');
}

// True for the dot of ".help", and for a dot that stands alone in "use . for ...": not for the end of a sentence, a
// number or "log.txt".
constexpr bool NamesCommand(std::string_view text, size_t at) {
    const char before = at ? text[at - 1] : ' ';
    const char after = at + 1 < text.size() ? text[at + 1] : '\0';
    const bool alone = at && before == ' ' && after == ' ';
    const bool letter = WordSign(after) && !(after >= '0' && after <= '9');
    return text[at] == '.' && !WordSign(before) && (letter || alone);
}

// The typed line in Nickel's own form; empty when it is chat for the game.
inline std::string FromChat(std::string line) {
    if (!inChat.load() || line.empty() || line.front() != prefix.load()) {
        return {};
    }
    line.front() = '.';
    return line;
}

// For the fixed part of a text only: a player or file name can start with a dot too (".Steve", ".nbt").
inline std::string Shown(std::string text) {
    const char sign = prefix.load();
    for (size_t i = 0; i < text.size(); ++i) {
        if (NamesCommand(text, i)) {
            text[i] = sign;
        }
    }
    return text;
}
} // namespace nickel::command
