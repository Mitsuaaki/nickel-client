// Settings the menu adds to the module catalogue (native/catalog/editor_defaults.hpp). InitializeMenu runs again each time the
// renderer is recreated, so applying the additions twice must leave the catalogue as after the first time.
#include <cstdio>
#include <string>
#include "catalog/editor_defaults.hpp"
#include "crosshair_pattern.hpp"
#include "edition_faker_rules.hpp"

namespace {
int failures = 0;

void Check(bool ok, const char* what) {
    if (!ok) {
        ++failures;
        std::printf("FAILED: %s\n", what);
    }
}

int Count(const overlay::Module& m, const char* id) {
    int n = 0;
    for (auto& s : m.settings) {
        if (s.id == id) {
            ++n;
        }
    }
    return n;
}

const overlay::Module* Find(const std::vector<overlay::Module>& list, const char* id) {
    for (auto& m : list) {
        if (m.id == id) {
            return &m;
        }
    }
    return nullptr;
}

overlay::Setting* Get(std::vector<overlay::Module>& list, const char* module, const char* id) {
    for (auto& m : list) {
        if (m.id == module) {
            for (auto& s : m.settings) {
                if (s.id == id) {
                    return &s;
                }
            }
        }
    }
    return nullptr;
}
} // namespace

int main() {
    std::vector<overlay::Module> list = overlay::modules; // the real catalogue
    const auto* platform = Get(list, "edition_faker", "platform");
    const int deviceOs[] = {1, 2, 8, 13, 11, 12};
    Check(platform && platform->text == "Android" && platform->options.size() == std::size(deviceOs),
          "Edition Faker preserves the old default and offers all six platforms");
    const auto* interaction = Get(list, "edition_faker", "interaction_mode");
    const auto* faker = Find(list, "edition_faker");
    Check(interaction && faker && interaction->kind == "enum" && interaction->text == "Crosshair" &&
          interaction->options == std::vector<std::string>{"Crosshair","Touch"} &&
          interaction->dependsOn == 1 && interaction->dependsEqual && interaction->dependsValue == 1 &&
          faker->settings[1].id == "touch_input", "Interaction mode follows Touch Input and defaults to Crosshair");
    using nickel::edition::Interaction;
    for (const char* id : {"smooth_stick", "tap_crouch"}) {
        const auto* control = Get(list,"edition_faker",id);
        Check(control && control->kind == "bool" && control->number == 0 && control->dependsOn == 1 &&
              control->dependsEqual && control->dependsValue == 1, "Local touch controls are optional and follow Touch Input");
    }
    using nickel::edition::InteractionFor;
    Check(InteractionFor("") == Interaction::Crosshair && InteractionFor("Crosshair") == Interaction::Crosshair &&
          InteractionFor("Touch") == Interaction::Touch && InteractionFor("unknown") == Interaction::Crosshair,
          "Existing and unknown interaction settings use the default");
    if (platform && platform->options.size() == std::size(deviceOs)) {
        for (size_t i = 0; i < platform->options.size(); ++i) {
            const auto& choice = nickel::edition::PlatformFor(platform->options[i]);
            Check(platform->options[i] == choice.name && choice.deviceOs == deviceOs[i],
                  "Every platform menu entry maps to its Bedrock device OS");
        }
    }
    Check(Get(list, "block_hit", "animation")->options.size() == 3, "Block Hit animation ships with choices");
    Check(Get(list, "custom_sky", "mode")->text == "Aurora", "Custom Sky mode ships with a valid default");
    Check(Get(list, "custom_crosshair", "shape")->dependsOn == -1, "crosshair shape never depends on itself");
    Check(Get(list, "custom_crosshair", "pattern")->text == crosshairDefault, "crosshair editor and catalogue agree");
    Check(Get(list, "custom_crosshair", "outline_color")->dependsOn == 8, "crosshair color follows outline");
    Check(Get(list, "nuker", "whitelisted_blocks")->dependsOn == 4,
          "block list follows whitelist after mode insertion");
    Check(Get(list, "item_esp", "render")->text == "Box,Name Tag",
          "item render choices are ready before menu initialization");
    Check(Get(list, "anti_debuff", "effects")->options.size() == 14, "effect choices are in the shared catalogue");
    Check(Get(list, "base_finder", "signals")->options.size() == 12, "signal choices are in the shared catalogue");
    Check(Get(list, "item_name", "format")->text == "{name}", "held item template is present at startup");
    const auto* keys = Find(list, "keystrokes");
    const auto* esp = Find(list, "block_esp");
    Check(keys && esp, "the catalogue has Keystrokes and Block ESP");
    if (!keys || !esp) {
        return 1;
    }
    const size_t keysBefore = keys->settings.size(), espBefore = esp->settings.size();
    overlay::AddEditorSettings(list);
    Check(Count(*Find(list, "keystrokes"), "custom_keys") == 1 && Count(*Find(list, "block_esp"), "block_styles") == 1,
          "the first run adds each hidden setting once");
    const auto* added = Get(list, "keystrokes", "custom_keys");
    Check(added && added->kind == "hidden" && added->text.empty() && added->options.empty() && added->dependsOn == -1,
          "the added setting is a hidden, empty text setting");
    // the user's values are read into the settings, then the renderer is recreated and InitializeMenu runs again
    Get(list, "keystrokes", "custom_keys")->text = "87,65,83,68,32,1,2";
    Get(list, "block_esp", "block_styles")->text = "diamond_ore,g,#00ffff,#0000ff";
    overlay::AddEditorSettings(list);
    Check(Count(*Find(list, "keystrokes"), "custom_keys") == 1, "a second run does not add Custom Keys again");
    Check(Count(*Find(list, "block_esp"), "block_styles") == 1, "a second run does not add Block Styles again");
    Check(Find(list, "keystrokes")->settings.size() == keysBefore + 1
                  && Find(list, "block_esp")->settings.size() == espBefore + 1,
          "the setting lists keep their size");
    Check(Get(list, "keystrokes", "custom_keys")->text == "87,65,83,68,32,1,2"
                  && Get(list, "block_esp", "block_styles")->text == "diamond_ore,g,#00ffff,#0000ff",
          "the stored values are kept");
    // Fill the script slots past the old reallocation threshold and recreate the renderer.
    auto& all = overlay::modules;
    overlay::PrepareMenuCatalog(all);
    auto* original = all.data();
    const auto builtin = all.size();
    for (size_t i = 0; i < overlay::scriptModuleLimit; i++) {
        Check(overlay::AppendScriptModule("script_" + std::to_string(i)) == int(builtin + i), "stable script index");
    }
    overlay::PrepareMenuCatalog(all);
    Check(all.data() == original, "cached Module pointers survive renderer recreation");
    Check(overlay::AppendScriptModule("overflow") == -1 && all.size() == builtin + overlay::scriptModuleLimit,
          "full registry refuses growth");
    Check(all.data() == original && all[builtin].id == "script_0",
          "first script and all module addresses are preserved");
    if (failures) {
        return 1;
    }
    std::printf("menu catalogue checks passed\n");
    return 0;
}
