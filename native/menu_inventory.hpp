// Inventory chord editor and slot-lock persistence live on the menu thread.
#pragma once

namespace inventoryui {
namespace keys = nickel::tweaks;
static bool shortcuts = false;
static uint64_t errorUntil = 0;
static const char* errorMessage = nullptr;

static unsigned code(const Setting& setting) {
    const auto index = keys::bindingIndex(setting.id);
    if (index >= keys::gestureCount) {
        return 0;
    }
    if (setting.text.empty()) {
        return keys::defaults[index];
    }
    const auto split = setting.text.find('|');
    if (split == std::string::npos) {
        return 0;
    }
    const auto value = unsigned(std::atoi(setting.text.c_str() + split + 1));
    return keys::validChord(keys::Gesture(index), value) ? value : 0;
}

static std::string label(unsigned chord) {
    if (!chord) {
        return lang::Tr("None");
    }
    std::string result;
    if (chord & keys::Ctrl) {
        result += "Ctrl+";
    }
    if (chord & keys::Alt) {
        result += "Alt+";
    }
    if (chord & keys::Shift) {
        result += "Shift+";
    }
    auto key = chord & 255;
    if (key == VK_LBUTTON) {
        return result + lang::Tr("LMB");
    }
    if (key == VK_RBUTTON) {
        return result + lang::Tr("RMB");
    }
    if (key == VK_MBUTTON) {
        return result + lang::Tr("MMB");
    }
    if (key == keys::Wheel) {
        return result + lang::Tr("Wheel");
    }
    if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9')) {
        return result + char(key);
    }
    wchar_t buffer[64]{};
    if (GetKeyNameTextW(LONG(MapVirtualKeyW(key, MAPVK_VK_TO_VSC) << 16), buffer, 64)) {
        return result + Utf8(buffer);
    }
    return result + std::to_string(key);
}

static bool record(unsigned vk) {
    if (!listeningSetting || !listeningModule || listeningModule->id != "inventory_tweaks") {
        return false;
    }
    auto& setting = *listeningSetting;
    const auto i = keys::bindingIndex(setting.id);
    if (i == keys::gestureCount) {
        return false;
    }
    if (vk == VK_ESCAPE) {
        listeningSetting = nullptr;
        listeningModule = nullptr;
        return true;
    }
    const unsigned chord = (vk == VK_DELETE || vk == VK_BACK) ? 0 : vk | keys::Capture::mods();
    auto reject = [](const char* reason) {
        errorMessage = reason;
        errorUntil = GetTickCount64() + 1700;
        return true;
    };
    if (chord && !keys::validChord(keys::Gesture(i), chord)) {
        return reject("Use a compatible shortcut");
    }
    if (chord) {
        for (const auto& other : listeningModule->settings) {
            if (&other != &setting && code(other) == chord) {
                return reject("Shortcut already used");
            }
        }
    }
    setting.text = label(chord) + "|" + std::to_string(chord);
    Save(*listeningModule, &setting);
    listeningSetting = nullptr;
    listeningModule = nullptr;
    errorUntil = 0;
    return true;
}

static void loadLocks() {
    wchar_t digits[32]{};
    GetPrivateProfileStringW(L"inventory_tweaks", L"pinned_slots", L"0", digits, 32, configPath.c_str());
    auto& state = game::InvTweaks();
    state.packLocks = std::wcstoull(digits, nullptr, 10) & ((uint64_t{1} << 36) - 1);
    state.saveLocks = false;
}

static void saveLocks() {
    auto& state = game::InvTweaks();
    if (state.saveLocks.exchange(false)) {
        pendingSaves.Put(
                configPath, L"inventory_tweaks", L"pinned_slots", std::to_wstring(state.packLocks.load()).c_str());
        settingsDirty = true;
        settingsChangedAt = ImGui::GetTime();
    }
}
} // namespace inventoryui
