// Runtime catalogue types. Only module_catalog.cpp needs the full data initializer.
#pragma once
#include <cstddef>
#include <string>
#include <vector>

namespace overlay {
struct Setting {
    std::string id, name, description, kind;
    double minimum, maximum, step, number;
    std::string text;
    std::vector<std::string> options;
    std::string unit;
    int dependsOn = -1;
    bool dependsEqual = true;
    int dependsValue = 0;
};

struct Module {
    std::string id, name, description, category;
    std::vector<Setting> settings;
    bool enabled = false;
};

// Built-ins and scripts share stable indices. Cached Module pointers survive renderer recreation.
extern std::vector<Module> modules;
inline constexpr size_t scriptModuleLimit = 1024;
int AppendScriptModule(const std::string& id);
} // namespace overlay
