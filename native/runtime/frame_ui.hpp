// UI actions requested by modules on the render thread. No ImGui or window types cross this interface.
#pragma once
#include "../catalog/module_catalog.hpp"
#include "../world_seed_rules.hpp"

namespace overlay {
class FrameUi {
public:
    virtual ~FrameUi() = default;

    virtual bool MenuOpen() const = 0;
    virtual bool GameplayAllowed() const = 0;
    virtual bool BoundActionHeld(const Module& module) const = 0;
    virtual bool UseHeld() const = 0;

    virtual void Persist(const Module& module, const Setting* changed = nullptr) = 0;
    // A false return allows one-shot warnings to retry if the queue was full.
    virtual bool Notify(const std::string& title, const std::string& body, bool chat = false) = 0;
    virtual void OpenPacks() = 0;
    virtual void BeginSeedDialog() = 0;
    virtual void FinishSeed(const nickel::seed::Result& result, bool chat, bool copy) = 0;
    virtual void PumpScreens() = 0;
};
} // namespace overlay
