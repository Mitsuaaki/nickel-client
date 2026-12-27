// Held items, camera controls, block styles and sky.
#pragma once

// The Sync* functions run every frame: what is derived from a setting's text (lists, parsed styles) is rebuilt only
// when that text changes. Also used by utility, inventory and movement settings (module_frame.hpp includes them after).
struct TextCache {
    std::string text;
    bool set = false;
};
static bool TextChanged(TextCache& cache, const Setting* setting) {
    static const std::string none;
    const std::string& now = setting ? setting->text : none;
    if (cache.set && cache.text == now) {
        return false;
    }
    cache.text = now;
    cache.set = true;
    return true;
}

static int ChoiceIndex(Module* item, const char* id) {
    auto setting = Find(*item, id);
    if (!setting) {
        return 0;
    }
    const auto found = std::find(setting->options.begin(), setting->options.end(), setting->text);
    return found == setting->options.end() ? 0 : (int)(found - setting->options.begin());
}

static void SyncFreeCamera() {
    // Freecam: catalogue settings; hooks installed on first activation.
    {
        static Module* freecam = ModuleById("freecam");
        nickel::visual::CameraSettings camera{};
        bool on = freecam && freecam->enabled;
        if (on) {
            camera.horizontal = std::clamp(SettingNumber(*freecam, "horizontal_speed", 1.f), .1f, 5.f);
            camera.vertical = std::clamp(SettingNumber(*freecam, "vertical_speed", 1.f), .1f, 5.f);
            camera.smoothing = std::clamp(SettingNumber(*freecam, "smoothing", .02f), .02f, 1.f);
            camera.offset = {std::clamp(SettingNumber(*freecam, "starting_x_offset", 0.f), -100.f, 100.f),
                             std::clamp(SettingNumber(*freecam, "starting_y_offset", 0.f), -100.f, 100.f),
                             std::clamp(SettingNumber(*freecam, "starting_z_offset", 0.f), -100.f, 100.f)};
            if (game::InstallFreeCameraHooks(WriteLog) != 1) {
                on = false;
            }
        }
        game::ConfigureFreeCamera(on, camera);
        static bool toldSeen = false;
        if (on && !toldSeen && game::FreeCameraState().seen) {
            toldSeen = true;
            if (WriteLog) {
                WriteLog("Freecam: first camera update written");
            }
        }
    }
}

static void SyncFreeLook() {
    // Free Look: active while the key is held; Perspective (0 ThirdPerson, 1 FirstPerson, 2 Current), Keep Camera Rotation.
    {
        static Module* freeLook = ModuleById("free_look");
        bool on = freeLook && freeLook->enabled;
        int mode = 0;
        bool keep = false;
        if (on) {
            mode = std::clamp(ChoiceIndex(freeLook, "perspective"), 0, 2);
            keep = Flag(*freeLook, "keep_camera_rotation", false);
        }
        if (on && game::InstallFreeLookHooks(WriteLog) != 1) {
            on = false;
        }
        game::ConfigureFreeLook(on, mode, keep);
        static bool toldSeen = false;
        if (on && !toldSeen && game::FreeLookState().seen) {
            toldSeen = true;
            if (WriteLog) {
                WriteLog("Free Look: first held rotation written");
            }
        }
    }
}

static void SyncHighlights() {
    // Chams, Walls and Outline ESP use the game's EditorHighlightScene pass, see native/game_highlight.hpp.
    {
        static Module* chams = ModuleById("chams");
        static Module* walls = ModuleById("walls");
        static Module* outlineEsp = ModuleById("outline_esp");
        game::HlModules hm{};
        auto colorOf = [&](Module* m, const char* id, float* out) {
            auto st = Find(*m, id);
            if (st && st->kind == "color" && st->text.size() == 9) {
                const ImVec4 c = ParseColor(st->text);
                out[0] = c.x;
                out[1] = c.y;
                out[2] = c.z;
                out[3] = c.w;
            }
        };
        if (chams && chams->enabled) {
            hm.chams = true;
            hm.chamsMode = std::clamp(ChoiceIndex(chams, "mode"), 0, 2);
            colorOf(chams, "color", hm.chamsColor);
            hm.chamsIntensity = SettingNumber(*chams, "intensity", 1.2f);
            hm.chamsSpeed = SettingNumber(*chams, "speed", 1.f);
            hm.chamsP = Flag(*chams, "players", true);
            hm.chamsM = Flag(*chams, "mobs", true);
            hm.chamsI = Flag(*chams, "items", false);
            hm.chamsPr = Flag(*chams, "projectiles", false);
        }
        if (walls && walls->enabled) {
            hm.walls = true;
            hm.wallsP = Flag(*walls, "players", true);
            hm.wallsM = Flag(*walls, "mobs", true);
            hm.wallsI = Flag(*walls, "items", true);
            hm.wallsPr = Flag(*walls, "projectiles", true);
        }
        if (outlineEsp && outlineEsp->enabled) {
            hm.outline = true;
            colorOf(outlineEsp, "color", hm.outlineColor);
            hm.outlineWidth = SettingNumber(*outlineEsp, "width", 2.f);
            hm.outlineGlow = Flag(*outlineEsp, "glow", false);
            hm.outlineGlowRadius = SettingNumber(*outlineEsp, "glow_radius", 8.f);
            hm.outlineGlowIntensity = SettingNumber(*outlineEsp, "glow_intensity", 1.5f);
            hm.outlineVisibleOnly = Flag(*outlineEsp, "visible_only", false);
            hm.outlinePlayersOnly = Flag(*outlineEsp, "players_only", true);
            hm.outlineSelf = Flag(*outlineEsp, "include_local_player", false);
        }
        // Hand Chams: same settings for the main hand, arm and offhand.
        {
            static Module* handChams = ModuleById("hand_chams");
            if (handChams && handChams->enabled) {
                nickel::visual::HighlightStyle st{};
                uint8_t* raw = reinterpret_cast<uint8_t*>(&st);
                const int fillMode = std::clamp(ChoiceIndex(handChams, "fill_mode"), 0, 2),
                          outlineMode = std::clamp(ChoiceIndex(handChams, "outline_mode"), 0, 2);
                if (fillMode == 2) {
                    const float w[4]{1, 1, 1, .25f};
                    std::memcpy(st.fill, w, 16);
                } else {
                    colorOf(handChams, "color", st.fill);
                }
                st.mode = (uint8_t)fillMode;
                st.intensity = SettingNumber(*handChams, "fill_intensity", .8f);
                st.speed = SettingNumber(*handChams, "speed", 0);
                st.fillEnabled = Flag(*handChams, "fill", true) ? 1 : 0;
                float second[4]{1, 1, 1, 1};
                if (outlineMode == 0) {
                    colorOf(handChams, "outline_color", st.outline);
                } else if (outlineMode == 2) {
                    const float w[4]{1, 1, 1, 1};
                    std::memcpy(st.outline, w, 16);
                } else {
                    auto g = Find(*handChams, "outline_gradient");
                    std::string ends[2];
                    if (g) {
                        GradientEnds("hand_chams", g->text, ends);
                    }
                    const ImVec4 a = ParseColor(ends[0]), b = ParseColor(ends[1]);
                    const float fa[4]{a.x, a.y, a.z, a.w};
                    std::memcpy(st.outline, fa, 16);
                    second[0] = b.x;
                    second[1] = b.y;
                    second[2] = b.z;
                    second[3] = b.w;
                }
                st.outlineB[0] = SettingNumber(*handChams, "width", 2);
                st.outlineB[1] = Flag(*handChams, "glow", false) ? SettingNumber(*handChams, "glow_radius", 0) : 0.f;
                st.outlineC[0] = SettingNumber(*handChams, "glow_intensity", 0);
                raw[0x45] = (uint8_t)outlineMode;
                if (outlineMode == 1) {
                    std::memcpy(raw + 0x48, second, 16);
                }
                st.outlineEnabled = Flag(*handChams, "outline", false) ? 1 : 0;
                hm.hand = st.fillEnabled || st.outlineEnabled;
                hm.handMainOn = Flag(*handChams, "main_hand", true);
                hm.handOffOn = Flag(*handChams, "offhand", true);
                hm.handArm = hm.handMainOn && Flag(*handChams, "arm", true);
                hm.handMain = st;
                hm.handOff = st;
                hm.handMerged = hm.handMainOn && hm.handOffOn;
                if (!hm.handMainOn && !hm.handOffOn) {
                    hm.hand = false;
                }
            }
        }
        // Block ESP (native/game_block_esp.hpp): default style with fill alpha 0.25 and outline width 1.
        {
            static Module* blockEsp = ModuleById("block_esp");
            game::BeConfig bc{};
            if (blockEsp && blockEsp->enabled) {
                bc.enabled = true;
                // Block names and their own styles (at most 7, in list order), parsed when either text changes.
                static TextCache blocksText, stylesText;
                static std::vector<std::string> names;
                static std::vector<std::pair<size_t, BlockOwnStyle>> styled;
                Setting* store = nullptr;
                for (auto& other : blockEsp->settings) {
                    if (other.id == "block_styles") {
                        store = &other;
                    }
                }
                if (TextChanged(blocksText, Find(*blockEsp, "blocks")) | TextChanged(stylesText, store)) { // |: both caches update
                    const std::string& text = blocksText.text;
                    names.clear();
                    size_t from = 0;
                    while (from <= text.size()) {
                        size_t comma = text.find(',', from);
                        if (comma == std::string::npos) {
                            comma = text.size();
                        }
                        std::string name = text.substr(from, comma - from);
                        while (!name.empty() && name.front() == ' ') {
                            name.erase(0, 1);
                        }
                        while (!name.empty() && name.back() == ' ') {
                            name.pop_back();
                        }
                        if (!name.empty()) {
                            names.push_back(name);
                        }
                        from = comma + 1;
                    }
                    const auto own = store ? ParseBlockStyles(stylesText.text) : std::map<std::string, BlockOwnStyle>{};
                    styled.clear();
                    for (size_t i = 0; i < names.size() && styled.size() < 7; ++i) {
                        auto f = own.find(names[i]);
                        if (f != own.end() && f->second.mode != 'd') {
                            styled.emplace_back(i, f->second);
                        }
                    }
                }
                bc.names = names;
                bc.limit = Flag(*blockEsp, "limit_blocks", true);
                bc.maxBlocks = (int)SettingNumber(*blockEsp, "max_blocks", 4096);
                bc.scanMs = SettingNumber(*blockEsp, "scan_speed", 1);
                nickel::visual::HighlightStyle bs{};
                uint8_t* raw = reinterpret_cast<uint8_t*>(&bs);
                const int mode = std::clamp(ChoiceIndex(blockEsp, "default_mode"), 0, 2);
                float color[4]{1, 1, 1, 1}, second[4]{1, 1, 1, 1};
                if (mode == 0) {
                    auto g = Find(*blockEsp, "default_gradient");
                    std::string ends[2];
                    GradientEnds("block_esp", g ? g->text : "", ends);
                    const ImVec4 a = ParseColor(ends[0]), b = ParseColor(ends[1]);
                    color[0] = a.x;
                    color[1] = a.y;
                    color[2] = a.z;
                    color[3] = a.w;
                    second[0] = b.x;
                    second[1] = b.y;
                    second[2] = b.z;
                    second[3] = b.w;
                } else {
                    colorOf(blockEsp, "default_color", color);
                }
                bs.fill[0] = color[0];
                bs.fill[1] = color[1];
                bs.fill[2] = color[2];
                bs.fill[3] = .25f;
                bs.mode = 0;
                bs.intensity = 1;
                bs.speed = 0;
                bs.shinyFlag = 1;
                bs.fillEnabled = 1;
                std::memcpy(bs.outline, color, 16);
                bs.outlineB[0] = 1;
                bs.outlineB[1] = 0;
                bs.outlineC[0] = 0;
                raw[0x44] = Flag(*blockEsp, "visible_only", false) ? 1 : 0;
                raw[0x45] = (uint8_t)(mode == 0 ? 1 : mode == 1 ? 2 : 0);
                std::memcpy(raw + 0x48, second, 16);
                bs.outlineEnabled = 1;
                hm.block = true;
                hm.blockStyle = bs;
                // Per-block styles (at most 7, in list order) -> indices 1..7, slots 9..15.
                {
                    bc.styleOf.assign(bc.names.size(), 0);
                    int next = 1;
                    hm.blockUsed = 1;
                    for (const auto& [i, o] : styled) {
                        nickel::visual::HighlightStyle cs = bs;
                        uint8_t* cr = reinterpret_cast<uint8_t*>(&cs);
                        ImVec4 ca = ParseColor(o.a), cb = ParseColor(o.b);
                        if (o.mode == 'r') {
                            ca = ImVec4(1, 1, 1, 1);
                        }
                        cs.fill[0] = ca.x;
                        cs.fill[1] = ca.y;
                        cs.fill[2] = ca.z;
                        cs.fill[3] = .25f;
                        const float oc[4]{ca.x, ca.y, ca.z, ca.w}, ob[4]{cb.x, cb.y, cb.z, cb.w};
                        std::memcpy(cs.outline, oc, 16);
                        cr[0x45] = (uint8_t)(o.mode == 'g' ? 1 : o.mode == 'r' ? 2 : 0);
                        std::memcpy(cr + 0x48, ob, 16);
                        hm.blockOwn[next] = cs;
                        hm.blockUsed |= (uint8_t)(1 << next);
                        bc.styleOf[i] = (uint8_t)next;
                        ++next;
                    }
                }
            }
            static bool beSeen = false;
            if (bc.enabled || beSeen) {
                beSeen = true;
                if (bc.enabled) {
                    game::InstallMapHooks(WriteLog);
                    if (game::InstallWorldHook(WriteLog) != 1) {
                        bc.enabled = false;
                    }
                }
                game::ConfigureBlockEsp(bc, WriteLog);
                if (!bc.enabled) {
                    hm.block = false;
                }
            }
        }
        // Item ESP, Outline option
        {
            static Module* itemEsp = ModuleById("item_esp");
            static TextCache renderText, whiteText, blackText;
            static bool outlinePicked = false;
            static std::vector<std::string> whiteList, blackList;
            if (itemEsp && itemEsp->enabled) {
                if (TextChanged(renderText, Find(*itemEsp, "render"))) {
                    const auto picked = SplitList(renderText.text);
                    outlinePicked = std::find(picked.begin(), picked.end(), "Outline") != picked.end();
                }
                if (outlinePicked) {
                    hm.item = true;
                    hm.itemWhite = Flag(*itemEsp, "whitelist", false);
                    hm.itemBlack = Flag(*itemEsp, "blacklist", false);
                    if (TextChanged(whiteText, Find(*itemEsp, "whitelisted_items"))) {
                        whiteList = SplitList(whiteText.text);
                    }
                    if (TextChanged(blackText, Find(*itemEsp, "blacklisted_items"))) {
                        blackList = SplitList(blackText.text);
                    }
                    hm.itemWhiteList = whiteList;
                    hm.itemBlackList = blackList;
                }
            }
        }
        if ((hm.chams || hm.walls || hm.outline || hm.hand || hm.block || hm.item)
            && game::InstallHighlightHooks(WriteLog) != 1) {
            hm.chams = hm.walls = hm.outline = hm.hand = hm.block = hm.item = false;
        }
        game::ConfigureHighlight(hm);
        game::ConfigureWallsBlockActors(hm.walls && walls && Flag(*walls, "block_actors", true), WriteLog);
        static bool told = false;
        if (!told && game::Highlight().seen) {
            told = true;
            if (WriteLog) {
                WriteLog("Highlight: first style items inserted into the frame builder");
            }
        }
        static bool toldFault = false;
        if (!toldFault && game::Highlight().fault) {
            toldFault = true;
            if (WriteLog) {
                WriteLog("Highlight: a guarded game access failed; highlighting disabled until restart");
            }
        }
    }
}

static void SyncXray() {
    // Xray: only listed blocks are meshed, at full brightness; the world is re-meshed when the list changes.
    {
        static Module* xray = ModuleById("xray");
        bool on = xray && xray->enabled;
        std::string list;
        if (on) {
            auto st = Find(*xray, "blocks");
            if (st) {
                list = st->text;
            }
            if (game::InstallXrayHooks(WriteLog) != 1) {
                on = false;
            }
        }
        if (on || game::Xray().enabled) {
            game::InstallScreenHook(WriteLog);
            game::ConfigureXray(on, list);
        }
    } // reload goes through the screen hook (game thread)
}

static void SyncCustomSky(const FrameOptions& frame) {
    // ---- Custom Sky (native/game_sky.hpp): hooks installed on first activation; the Sky material is patched at injection.
    {
        static Module* sky = ModuleById("custom_sky");
        game::SkyConfig c{};
        c.enabled = sky && sky->enabled;
        if (sky) {
            auto st = Find(*sky, "mode");
            if (st) {
                const auto at = std::find(st->options.begin(), st->options.end(), st->text);
                c.mode = at == st->options.end() ? 0 : (int)(at - st->options.begin());
            }
            c.speed = SettingNumber(*sky, "speed", 1);
            c.stars = Flag(*sky, "stars", true);
            c.clouds = Flag(*sky, "clouds", true);
            c.overridePack = Flag(*sky, "override_pack_sky", true);
        }
        if (c.enabled && game::InstallSkyHooks(WriteLog) != 1) {
            c.enabled = false;
        }
        static bool configured = false;
        if (c.enabled || configured) {
            configured = true;
            game::ConfigureSky(c);
        }
        static bool told = false;
        if (!c.enabled) {
            told = false;
        } else if (!told && game::SkyUnavailable()) {
            told = true;
            frame.ui.Notify("Custom Sky",
                            "The game had already loaded its sky. Restart Minecraft and load Nickel before joining a "
                            "world.");
        }
    }
}

static void SyncVisualSettings(const FrameOptions& frame) {
    // ---- Visuals: View Model, Block Hit, Item Inspect, No Armor, Third Person Nametags, Block Outline (native/game_hand.hpp).
    // This only passes the settings to the game's render thread and installs the hooks on first activation.
    // Item Inspect is a trigger: enabling it (V by default) plays the animation, then turns the module off.
    {
        static Module* viewModel = ModuleById("view_model");
        static Module* blockHit = ModuleById("block_hit");
        static Module* inspect = ModuleById("item_inspect");
        static Module* noArmor = ModuleById("no_armor");
        static Module* ownTag = ModuleById("third_person_nametags");
        static Module* outline = ModuleById("block_outline");
        auto& hand = game::Hand();
        static bool inspectUsed = false;
        if (inspect && inspect->enabled) {
            inspectUsed = true;
            InterlockedExchange(&hand.inspectRequest, 1);
            inspect->enabled = false;
            frame.ui.Persist(*inspect);
        }
        const bool vm = viewModel && viewModel->enabled, bh = blockHit && blockHit->enabled,
                   armor = noArmor && noArmor->enabled, box = outline && outline->enabled;
        InterlockedExchange(&hand.playing, Playing() ? 1 : 0);
        AcquireSRWLockExclusive(&hand.lock);
        hand.viewModel = vm;
        if (vm) {
            const char* ids[6] = {"main_hand_x", "main_hand_y", "main_hand_z", "offhand_x", "offhand_y", "offhand_z"};
            for (int i = 0; i < 3; ++i) {
                hand.mainOffset[i] = SettingNumber(*viewModel, ids[i], 0);
                hand.offOffset[i] = SettingNumber(*viewModel, ids[3 + i], 0);
            }
        }
        hand.blockHit = bh;
        if (bh) {
            hand.animation = ChoiceIndex(blockHit, "animation");
            hand.always = ChoiceIndex(blockHit, "trigger") == 1;
            hand.allItems = Flag(*blockHit, "all_items", false);
            hand.blockScale = SettingNumber(*blockHit, "scale", 1);
        }
        hand.inspect = inspectUsed;
        if (inspect) {
            hand.inspectMode = ChoiceIndex(inspect, "mode");
            hand.inspectSpeed = SettingNumber(*inspect, "speed", 1);
            hand.cancelOnAttack = Flag(*inspect, "cancel_on_attack", true);
        }
        hand.noArmor = armor;
        if (armor) {
            const char* ids[4] = {"helmet", "chestplate", "leggings", "boots"};
            for (int i = 0; i < 4; ++i) {
                hand.armorSlot[i] = Flag(*noArmor, ids[i], true);
            }
            hand.armorTarget = ChoiceIndex(noArmor, "target");
        }
        hand.outline = box;
        if (box) {
            auto read = [&](const char* id, ImVec4 fallback, float* out) {
                auto setting = Find(*outline, id);
                const ImVec4 color = setting && setting->kind == "color" && setting->text.size() == 9
                                             ? ParseColor(setting->text)
                                             : fallback;
                out[0] = color.x;
                out[1] = color.y;
                out[2] = color.z;
                out[3] = color.w;
            };
            read("outline_color", ImVec4(1, 1, 1, 1), hand.outlineColor);
            read("overlay_color", ImVec4(1, 1, 1, .25f), hand.overlayColor);
            hand.thickness = SettingNumber(*outline, "thickness", 1.5f);
            hand.visibleOnly = Flag(*outline, "visible_only", true);
            hand.overlay = Flag(*outline, "overlay", true);
            hand.faceOnly = Flag(*outline, "selected_face_only", false);
        }
        ReleaseSRWLockExclusive(&hand.lock);
        if (vm || bh || inspectUsed) {
            game::InstallHandHooks(WriteLog);
        }
        if (armor) {
            game::InstallArmorHook(WriteLog);
        }
        if (box) {
            game::InstallOutlineHook(WriteLog);
        }
        SyncFreeCamera();
        SyncFreeLook();
        SyncHighlights();
        SyncXray();
        SyncCustomSky(frame);
        static int tagState = -1;
        const int wanted = ownTag && ownTag->enabled ? 1 : 0;
        if (wanted != tagState && (wanted || tagState == 1)) {
            tagState = wanted;
            game::PatchOwnNametag(wanted != 0, WriteLog);
        }
        static bool told[4]{};
        auto once = [&](int i, bool when, const char* text) {
            if (when && !told[i]) {
                told[i] = true;
                if (WriteLog) {
                    WriteLog(text);
                }
            }
        };
        once(0,
             hand.fault != 0,
             "Held item: a fault was caught while changing the item transform; View Model, Block Hit and Item Inspect "
             "are disabled until the game restarts");
        once(1, hand.seen != 0, "Held item: first transform written");
        once(2,
             hand.outlineFault != 0,
             "Block Outline: a fault was caught while drawing; the game outline is back until the game restarts");
        once(3, hand.outlineSeen != 0, "Block Outline: first outline drawn");
    }
}
