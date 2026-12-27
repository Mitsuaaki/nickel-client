// Languages of the menu (native/lang.hpp), without the game: the list, the drawing order of an Arabic line (right to
// left, Latin words and numbers kept left to right, brackets mirrored) and texts left alone when nothing applies.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "lang.hpp"

namespace {

using namespace overlay;

int failed = 0;

void Check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) {
        ++failed;
    }
}

std::string Utf8(std::initializer_list<char32_t> points) {
    std::string out;
    lang::Encode(std::vector<char32_t>(points), out);
    return out;
}

}  // namespace

int main() {
    Check(lang::kCount == 12 && std::strcmp(lang::kLanguages[0].code, "en") == 0, "twelve languages, English first");
    Check(lang::Find("fr") == 2 && lang::Find("ar") == 11 && lang::Find("xx") == 0, "codes are found, unknown is English");
    Check(std::strcmp(lang::Tr("Home"), "Home") == 0, "English: a text is returned as it is");

    const char* latin = "Kill Aura (2)";
    Check(lang::Visual(latin) == latin, "left-to-right language: nothing is reordered");

    lang::S().current = lang::Find("ar");
    Check(lang::RightToLeft(), "Arabic is right to left");
    Check(lang::Visual(latin) == latin, "Arabic: a line without Arabic letters is left alone");

    // "AB 12" (A, B Arabic letters) is drawn "12 BA": letters reversed, the number kept in its order
    const std::string mixed = Utf8({0x0628, 0x0639, ' ', '1', '2'});
    Check(lang::Visual(mixed.c_str()) == Utf8({'1', '2', ' ', 0x0639, 0x0628}), "Arabic letters are reversed, digits keep their order");

    // "A Kill Aura B" keeps "Kill Aura" readable between the two reversed letters
    const std::string name = Utf8({0x0628, ' ', 'K', 'i', 'l', 'l', ' ', 'A', 'u', 'r', 'a', ' ', 0x0639});
    Check(lang::Visual(name.c_str()) == Utf8({0x0639, ' ', 'K', 'i', 'l', 'l', ' ', 'A', 'u', 'r', 'a', ' ', 0x0628}), "a Latin name inside Arabic keeps its word order");

    // brackets around Arabic are mirrored so they still open and close the same words
    const std::string bracket = Utf8({'(', 0x0628, 0x0639, ')'});
    Check(lang::Visual(bracket.c_str()) == Utf8({'(', 0x0639, 0x0628, ')'}), "brackets are mirrored");

    // where a line may end: spaces, and between Chinese or Japanese characters (menu help was cut after one line)
    const auto pieces = [](const std::string& text) {
        std::vector<std::string> out;
        for (size_t at = 0; at < text.size();) {
            const size_t end = lang::PieceEnd(text, at);
            out.push_back(text.substr(at, end - at));
            at = end < text.size() && (text[end] == ' ' || text[end] == '\n') ? end + 1 : end;
        }
        return out;
    };
    Check(pieces("Hold the key, then click.") == std::vector<std::string>{"Hold", "the", "key,", "then", "click."}, "Latin text only breaks at spaces");
    Check(pieces(Utf8({0x0417, 0x0430, ' ', 0x00E9, 0x0142})).size() == 2, "Cyrillic and accented letters stay together");
    Check(pieces(Utf8({0x6309, 0x4F4F, 0x3002, 0x952E})) == std::vector<std::string>{Utf8({0x6309}), Utf8({0x4F4F, 0x3002}), Utf8({0x952E})}, "Chinese breaks between characters, never before a full stop");
    Check(pieces(Utf8({0x300C, 0x6309, 0x300D, 'H', 'o', 'l', 'd', 0x6A21})) == std::vector<std::string>{Utf8({0x300C, 0x6309, 0x300D}), "Hold", Utf8({0x6A21})}, "brackets hold their word and a Latin word stays whole");
    Check(pieces(Utf8({0x30AD, 0x30FC, 0x3063})).size() == 1, "a long vowel mark and a small kana never start a line");
    Check(lang::PieceEnd("\xE6\x8C", 0) == 2, "a text cut inside a character ends there");

    lang::S().current = 0;
    std::printf("%s\n", failed ? "lang checks FAILED" : "lang checks passed");
    return failed ? 1 : 0;
}
