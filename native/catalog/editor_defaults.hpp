#pragma once
// Settings that the menu adds to the module catalogue (no game access: tests/menu_catalog_checks.cpp).
#include "module_catalog.hpp"
#include <cctype>
#include <cstring>

namespace overlay {

// Adds the hidden text setting `id` to `item`: a copy of its first setting with every field cleared. Nothing is added
// when the module already has it: InitializeMenu runs again each time the renderer is recreated, and a second copy
// (empty) would sit next to the one holding the user's value.
inline void AddHiddenSetting(Module& item, const char* id, const char* name) {
    if (item.settings.empty()) {
        return;
    }
    for (const auto& existing : item.settings) {
        if (existing.id == id) {
            return;
        }
    }
    Setting st = item.settings.front();
    st.id = id;
    st.name = name;
    st.description = "";
    st.kind = "hidden";
    st.text = "";
    st.options.clear();
    st.dependsOn = -1;
    st.unit = "";
    item.settings.push_back(st);
}

// Hidden settings written by the HUD layout editor and the Block ESP list:
// - Keystrokes "custom_keys": "forward,left,back,right,jump,attack,use" (0 = the game's binding);
// - Block ESP "block_styles": per-block styles, "name,mode,#colour1,#colour2" entries separated by ";" (mode g / r / s).
inline void AddEditorSettings(std::vector<Module>& list) {
    for (auto& item : list) {
        if (item.id == "keystrokes") {
            AddHiddenSetting(item, "custom_keys", "Custom Keys");
        }
    }
    for (auto& item : list) {
        if (item.id == "block_esp") {
            AddHiddenSetting(item, "block_styles", "Block Styles");
        }
    }
}

// Only editor metadata and presentation defaults belong here. Public settings live in the catalogue.
inline void PrepareMenuCatalog(std::vector<Module>& list) {
    // The catalogue derives names from identifiers ("Chest Esp", "Fov"); acronyms are written in capitals.
    auto acronyms = [](std::string& name) {
        for (const char* word : {"Esp", "Fov", "Fps", "Ip", "Hud", "Tps", "Xp"}) {
            size_t n = strlen(word), at = 0;
            while ((at = name.find(word, at)) != std::string::npos) {
                bool start = at == 0 || name[at - 1] == ' ', end = at + n == name.size() || name[at + n] == ' ';
                if (start && end) {
                    for (size_t i = 0; i < n; ++i) {
                        name[at + i] = (char)std::toupper((unsigned char)name[at + i]);
                    }
                }
                at += n;
            }
        }
    };
    for (auto& item : list) {
        acronyms(item.name);
        for (auto& setting : item.settings) {
            acronyms(setting.name);
        }
    }
    AddEditorSettings(list);
    for (auto& item : list) {
        if (item.id == "no_particle") {
            for (auto& setting : item.settings) {
                if (setting.id == "particles") {
                    setting.text = "Critical Hit,Sharpness";
                }
            }
        }
        if (item.id == "discord_presence" || item.id == "minimized_fps") {
            item.enabled = true;
        }
        if (item.id == "notifications") {
            for (auto& setting : item.settings) {
                if (setting.id != "module_toggles") {
                    setting.kind = "hidden";
                }
            }
        }
    }
}

} // namespace overlay
