// Reload a temporary preferences file without a renderer or a game installation.
#include "catalog/editor_defaults.hpp"
#include "catalog/panel_help.hpp"
#include "catalog/setting_access.hpp"
#include "config/module_preferences.hpp"
#include <windows.h>
#include <filesystem>
#include <iostream>

#define CHECK(test)                                                                                                    \
    do {                                                                                                               \
        if (!(test)) {                                                                                                 \
            std::cerr << "Failed line " << __LINE__ << ": " #test "\n";                                                \
            return 1;                                                                                                  \
        }                                                                                                              \
    } while (false)

int main() {
    using namespace overlay;
    namespace fs = std::filesystem;
    auto defaults = modules;
    PrepareMenuCatalog(defaults);
    {
        const auto* view = ModuleById("view_model");
        CHECK(view);
        auto edited = *view;
        for (auto& setting : edited.settings)
            if (setting.id.find("main_hand_") == 0) setting.number = setting.maximum;
        int changed = 0;
        auto mark = [&](const Setting&) { ++changed; };
        panel::EditHand(edited, *view, true, true, mark);
        CHECK(changed == 3);
        panel::EditHand(edited, *view, true, false, mark);
        CHECK(changed == 6);
        for (const auto& setting : edited.settings)
            CHECK(setting.number == (setting.id.find("main_hand_") == 0 ? 0 : setting.maximum));
        panel::EditHand(edited, *view, false, true, mark);
        CHECK(changed == 9);
        panel::EditHand(edited, *view, false, true, mark);
        CHECK(changed == 9);
    }
    const auto path = fs::temp_directory_path() / ("nickel-settings-" + std::to_string(GetCurrentProcessId()) + ".ini");
    if (fs::exists(path)) {
        return 1;
    }

    struct Cleanup {
        fs::path file;

        ~Cleanup() {
            std::error_code ec;
            fs::remove(file, ec);
        }
    } cleanup{path};

    config::KeyNames names;
    config::KeyCodes codes;
    auto load = [&]() {
        config::LoadPreferences(path.wstring(), defaults, modules, names, codes);
    };
    auto put = [&](const wchar_t* section, const wchar_t* key, const wchar_t* value) {
        return WritePrivateProfileStringW(section, key, value, path.c_str()) != 0;
    };
    CHECK(put(L"packet_logger", L"receive_only", L"1"));
    CHECK(put(L"packet_logger", L"send_only", L"1"));
    load();
    CHECK(Flag(*ModuleById("packet_logger"), "receive_only", 1) == 0);
    CHECK(Flag(*ModuleById("packet_logger"), "send_only", 1) == 0);
    CHECK(put(L"packet_logger", L"send_only", L"0"));
    load();
    CHECK(Flag(*ModuleById("packet_logger"), "receive_only", 0) == 1);
    auto* cached = ModuleById("fast_bow");
    CHECK(cached);
    load();
    const auto* bright = ModuleById("full_bright");
    CHECK(bright && Find(*bright, "mode"));
    CHECK(put(L"full_bright", L"enabled", L"1"));
    CHECK(put(L"full_bright", L"intensity", L"73.000000"));
    load();
    CHECK(bright->enabled && SettingNumber(*bright, "intensity", 0) == 73);
    CHECK(Find(*bright, "mode")->text == "Combined");
    CHECK(put(L"full_bright", L"mode", L"Shadows only"));
    load();
    CHECK(Find(*bright, "mode")->text == "Shadows only" && SettingNumber(*bright, "intensity", 0) == 73);
    const auto* sight = ModuleById("true_sight");
    CHECK(sight && SettingNumber(*sight, "visibility", -1) == 100);
    CHECK(put(L"true_sight", L"visibility", L"37"));
    load();
    CHECK(SettingNumber(*sight, "visibility", -1) == 37);
    CHECK(put(L"true_sight", L"visibility", L"0"));
    load();
    CHECK(SettingNumber(*sight, "visibility", -1) == 0);
    CHECK(put(L"true_sight", L"visibility", L"101"));
    load();
    CHECK(SettingNumber(*sight, "visibility", -1) == 100);
    CHECK(ModuleById("discord_presence")->enabled && !cached->enabled);
    CHECK(SettingNumber(*cached, "speed", 0) == 3);
    CHECK(put(L"fast_bow", L"enabled", L"1"));
    CHECK(put(L"fast_bow", L"speed", L"5"));
    CHECK(put(L"fast_bow", L"keybind", L"F"));
    CHECK(put(L"fast_bow", L"keycode", L"70"));
    CHECK(put(L"discord_presence", L"enabled", L"0"));
    CHECK(put(L"custom_sky", L"mode", L"Galaxy"));
    CHECK(put(L"custom_crosshair", L"color", L"#11aa22ff"));
    CHECK(put(L"block_esp", L"block_styles", L"diamond_ore,g,#00ffff,#0000ff"));
    load();
    CHECK(cached == ModuleById("fast_bow") && cached->enabled);
    CHECK(!ModuleById("discord_presence")->enabled && SettingNumber(*cached, "speed", 0) == 5);
    CHECK(names.at("fast_bow") == "F" && codes.at("fast_bow") == 70);
    CHECK(Find(*ModuleById("custom_sky"), "mode")->text == "Galaxy");
    CHECK(Find(*ModuleById("custom_crosshair"), "color")->text == "#11aa22ff");
    CHECK(Find(*ModuleById("block_esp"), "block_styles")->text == "diamond_ore,g,#00ffff,#0000ff");

    CHECK(put(L"fast_bow", nullptr, nullptr));
    CHECK(put(L"fast_bow", L"speed", L"nan"));
    CHECK(put(L"custom_sky", L"mode", L"Unknown"));
    CHECK(put(L"custom_crosshair", L"color", L"#ZZZZZZZZ"));
    CHECK(put(L"reach", L"reach", L";4"));
    load();
    CHECK(cached == ModuleById("fast_bow") && !cached->enabled && SettingNumber(*cached, "speed", 0) == 3);
    CHECK(names.empty() && codes.empty());
    CHECK(Find(*ModuleById("custom_sky"), "mode")->text == "Aurora");
    CHECK(Find(*ModuleById("custom_crosshair"), "color")->text != "#ZZZZZZZZ");
    CHECK(Find(*ModuleById("reach"), "reach")->number > 0);
    std::cout << "Preferences reload and stable module references passed\n";
}
