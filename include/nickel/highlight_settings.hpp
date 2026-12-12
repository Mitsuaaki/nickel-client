// Menu-owned highlight settings published to render callbacks as immutable snapshots.
#pragma once
#include "visual_highlight.hpp"
#include <algorithm>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

namespace nickel::visual {
struct HighlightSettings { // filled by the menu from each module's Select / Style settings
    bool walls = false, chams = false, outline = false;
    bool wallsP = true, wallsM = true, wallsI = true, wallsPr = true; // Walls: players / mobs / items / projectiles
    bool chamsP = true, chamsM = true, chamsI = false, chamsPr = false;
    int chamsMode = 0;
    float chamsColor[4]{140 / 255.f, 89 / 255.f, 1, 76 / 255.f}, chamsIntensity = 1.2f, chamsSpeed = 1;
    bool outlinePlayersOnly = true, outlineSelf = false, outlineGlow = false, outlineVisibleOnly = false;
    float outlineColor[4]{1, 1, 1, 1}, outlineWidth = 2, outlineGlowRadius = 8, outlineGlowIntensity = 1.5f;
    // Hand Chams: slot 1 = main hand, slot 2 = off hand, unless both styles are equal (then everything uses slot 1).
    bool hand = false, handMainOn = false, handOffOn = false, handArm = false, handMerged = false;
    HighlightStyle handMain{}, handOff{};
    // Block ESP: default style in slot 8.
    // Item ESP, Outline option: ground items filtered by name -> bit 4.
    bool item = false, itemWhite = false, itemBlack = false;
    std::vector<std::string> itemWhiteList, itemBlackList;
    bool block = false;
    HighlightStyle blockStyle{};
    HighlightStyle blockOwn[8]{};
    uint8_t blockUsed = 1; // styles 1..7 use slots 9..15

    bool Enabled() const { return walls || chams || outline || hand || block || item; }

    // The style has a packed wire layout, including flags stored in float slots.
    // Compare only that layout as bytes. Vectors and scalar controls use value equality.
    bool SameAs(const HighlightSettings& other) const {
        if (!Enabled() && !other.Enabled()) {
            return true;
        }
        auto values = [](const HighlightSettings& m) {
            return std::tie(m.walls,
                            m.chams,
                            m.outline,
                            m.wallsP,
                            m.wallsM,
                            m.wallsI,
                            m.wallsPr,
                            m.chamsP,
                            m.chamsM,
                            m.chamsI,
                            m.chamsPr,
                            m.chamsMode,
                            m.chamsIntensity,
                            m.chamsSpeed,
                            m.outlinePlayersOnly,
                            m.outlineSelf,
                            m.outlineGlow,
                            m.outlineVisibleOnly,
                            m.outlineWidth,
                            m.outlineGlowRadius,
                            m.outlineGlowIntensity,
                            m.hand,
                            m.handMainOn,
                            m.handOffOn,
                            m.handArm,
                            m.handMerged,
                            m.item,
                            m.itemWhite,
                            m.itemBlack,
                            m.block,
                            m.blockUsed);
        };
        return values(*this) == values(other) && std::equal(chamsColor, chamsColor + 4, other.chamsColor)
               && std::equal(outlineColor, outlineColor + 4, other.outlineColor)
               && std::memcmp(&handMain, &other.handMain, sizeof(handMain)) == 0
               && std::memcmp(&handOff, &other.handOff, sizeof(handOff)) == 0
               && std::memcmp(&blockStyle, &other.blockStyle, sizeof(blockStyle)) == 0
               && std::memcmp(blockOwn, other.blockOwn, sizeof(blockOwn)) == 0 && itemWhiteList == other.itemWhiteList
               && itemBlackList == other.itemBlackList;
    }
};

// The writer runs under the scene mutex. Hooks retain an immutable snapshot for their entire read.
class HighlightPublication {
    std::shared_ptr<const HighlightSettings> current = std::make_shared<const HighlightSettings>();

public:
    bool Update(const HighlightSettings& next) {
        if (current->SameAs(next)) {
            return false;
        }
        std::atomic_store(&current, std::make_shared<const HighlightSettings>(next));
        return true;
    }

    std::shared_ptr<const HighlightSettings> Read() const { return std::atomic_load(&current); }

    // Only while holding the same mutex as Update.
    const HighlightSettings& Locked() const { return *current; }
};
} // namespace nickel::visual
