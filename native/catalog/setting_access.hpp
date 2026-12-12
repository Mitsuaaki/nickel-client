// Render-thread lookup helpers. No renderer, scripting engine or Windows dependencies.
#pragma once
#include "module_catalog.hpp"

namespace overlay {
inline const Setting* Find(const Module& item, const char* id) {
    for (auto& setting : item.settings) {
        if (setting.id == id) {
            return &setting;
        }
    }
    return nullptr;
}

inline Module* ModuleById(const char* id) {
    for (auto& item : modules) {
        if (item.id == id) {
            return &item;
        }
    }
    return nullptr;
}

inline bool Flag(const Module& item, const char* id, bool fallback) {
    auto setting = Find(item, id);
    return setting && setting->kind == "bool" ? setting->number != 0 : fallback;
}

inline bool ModuleEnabled(const Module* item) {
    return item && item->enabled;
}

inline float SettingNumber(const Module& item, const char* id, float fallback) {
    auto setting = Find(item, id);
    return setting && setting->kind == "number" ? (float)setting->number : fallback;
}

} // namespace overlay
