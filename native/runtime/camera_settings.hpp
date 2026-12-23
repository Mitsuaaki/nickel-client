// Field of view, keyboard zoom, stream state and camera effects.
#pragma once

static void BeginCameraSettings(const FrameOptions& frame) {
    // ---- Visuals: Zoom, Full Bright, Time Changer, No Camera Bob, Hurt Color (native/game_view.hpp). Zoom is active while
    // its key is held; with no key bound, while the module is enabled.
    {
        static Module* zoom = ModuleById("zoom");
        auto& camera = game::Camera();
        bool zooming = false;
        if (zoom) {
            zooming = frame.ui.BoundActionHeld(*zoom);
        }
        if (zooming) {
            game::InstallFovHook(WriteLog);
            camera.zoomAmount = SettingNumber(*zoom, "zoom", 50) / 100;
            InterlockedExchange(&camera.zoomAnimation, Flag(*zoom, "animation", true) ? 1 : 0);
        }
        SetZoomLookScale(zooming ? SettingNumber(*zoom, "sensitivity", 50) / 100 : 1);
        InterlockedExchange(&camera.zoom, zooming ? 1 : 0);
        {
            // Custom FOV: the hook multiplies the game's own field of view, so the chosen angle is measured against the
            // game's slider. A failed read (the world is changing) keeps the last angle of the slider.
            static Module* custom = ModuleById("custom_fov");
            static float slider = 0;
            float scale = 0;
            if (custom && custom->enabled) {
                game::InstallFovHook(WriteLog);
                game::FovSlider(&slider);
                if (slider > 0) {
                    scale = SettingNumber(*custom, "fov", 120) / slider;
                }
            }
            camera.fovScale = scale;
        }
        {
            static Module* vsync = ModuleById("vsync_disabler");
            vsyncDisabled = vsync && vsync->enabled;
            static Module* minimized = ModuleById("minimized_fps");
            minimizedFps = minimized && minimized->enabled
                ? std::clamp(int(SettingNumber(*minimized, "limit", 10)), 1, 60) : 0;
        }
        {
            static Module* hide = ModuleById("stream_hide");
            streamHide = hide && hide->enabled;
        }
    }
}
