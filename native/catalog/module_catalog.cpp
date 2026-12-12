// Construct the module list once, independently of the graphics device.
#include "../generated_catalog.hpp"
#include <utility>

namespace overlay {
namespace {
std::vector<Module> MakeCatalog() {
    auto list = BuiltinModules();
    list.reserve(list.size() + scriptModuleLimit);
    return list;
}
} // namespace

std::vector<Module> modules = MakeCatalog();
static const size_t maxModules = modules.size() + scriptModuleLimit;

int AppendScriptModule(const std::string& id) {
    if (modules.size() >= maxModules || modules.size() == modules.capacity()) {
        return -1;
    }
    Module entry{};
    entry.id = id;
    modules.push_back(std::move(entry));
    return static_cast<int>(modules.size() - 1);
}
} // namespace overlay
