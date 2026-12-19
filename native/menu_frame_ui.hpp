// Implement render-thread module requests using the current menu and window state.
#pragma once

class MenuFrameUi final : public FrameUi {
public:
    bool MenuOpen() const override { return opened; }

    bool GameplayAllowed() const override { return GameplayInputAllowed(); }

    bool BoundActionHeld(const Module& module) const override {
        const auto bound = keycodes.find(module.id);
        if (bound == keycodes.end() || !binds::module.legacy(module.id)) {
            return module.enabled;
        }
        return (overlay::AsyncKey(bound->second) & 0x8000) != 0 && !opened && KeysAllowed();
    }

    bool UseHeld() const override { return !opened && KeysAllowed() && (overlay::AsyncKey(VK_RBUTTON) & 0x8000) != 0; }

    void Persist(const Module& module, const Setting* changed) override { Save(module, changed); }

    bool Notify(const std::string& title, const std::string& body) override {
        if (notices.size() >= 16) {
            return false;
        }
        notices.push_back({5, title, body});
        return true;
    }

    void OpenPacks() override {
        if (opened && !waypointsOpen && !mapOpen && !hudEditing) {
            packsReload = true;
            packsOpen = true;
        }
    }

    void BeginSeedDialog() override {
        seedShown = nickel::seed::Result{};
        if (opened) {
            seedOpen = true;
        }
    }

    void FinishSeed(const nickel::seed::Result& result, bool chat, bool copy) override {
        const bool shown = nickel::seed::Shown(result);
        const auto seed = nickel::seed::SeedText(result.raw);
        if (chat) {
            if (shown && copy) {
                ImGui::SetClipboardText(seed.c_str());
            }
            if (result.status == nickel::seed::Status::NoWorld || result.status == nickel::seed::Status::Failed) {
                Notify("World Seed", nickel::seed::Explain(result));
            }
            return;
        }
        seedShown = result;
        if (!seedOpen) {
            Notify("World Seed",
                   shown ? lang::Tr("Seed") + std::string(" ") + seed : std::string(nickel::seed::Explain(result)));
        }
    }

    void PumpScreens() override {
        MenuFollowScreens(gameWindowForKeys);
        filedialog::Pump();
    }
};
