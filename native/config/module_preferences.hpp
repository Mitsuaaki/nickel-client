// Local module values and key bindings. No renderer or gameplay dependencies.
#pragma once
#include "../catalog/module_catalog.hpp"
#include <map>

namespace overlay::config {
using KeyNames = std::map<std::string, std::string>;
using KeyCodes = std::map<std::string, int>;

// Restore defaults in place to preserve pointers held by frame callbacks.
void LoadPreferences(const std::wstring& configPath,
                     const std::vector<Module>& defaults,
                     std::vector<Module>& modules,
                     KeyNames& keybinds,
                     KeyCodes& keycodes);
} // namespace overlay::config
