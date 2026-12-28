// Feed synthetic lighting records through the actual camera callbacks. No game required.
#include "game_view.hpp"
#include <cstddef>
#include <cstdio>

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (false)

struct LightBlock {
    unsigned char padding[0x24]{};
    unsigned char active = 0;
    float value = 0;
};
struct Vision {
    unsigned char active = 0;
    float value = 0;
};
struct Effect {
    Vision* target;
    unsigned char kind;
};
static_assert(offsetof(LightBlock, value) == 0x28 && offsetof(Vision, value) == 4 && offsetof(Effect, kind) == 8);

int main() {
    auto& camera = game::Camera();
    LightBlock light;
    void* block = &light;
    Vision vision;
    Effect effect{&vision, 3};
    auto apply = [&] {
        game::LightGuarded(&block);
        game::VisionGuarded(&effect);
    };
    apply();
    CHECK(!light.active && !vision.active);
    camera.brightness = .5f;
    apply();
    CHECK(light.active == 1 && light.value == .5f && camera.lightSeen && !vision.active && !camera.visionSeen);

    // Vibrant Visuals used to skip the light texture whenever the frame hook was installed.
    light = {};
    camera.vibrant = true;
    apply();
    CHECK(light.active == 1 && light.value == .5f && vision.active == 1 && vision.value == .5f);
    CHECK(camera.visionSeen && !camera.visionFault && !camera.lightFault);
    vision.value = .95f;
    light.value = 1.f;
    apply();
    CHECK(vision.value == .95f && light.value == 1.f);
    vision = {};
    light = {};
    effect.kind = 2;
    apply();
    CHECK(!vision.active && light.value == .5f);
    effect.kind = 3;
    block = nullptr;
    apply();
    CHECK(vision.value == .5f && !camera.lightFault);
    block = &light;
    light = {};
    vision = {};
    camera.brightness = 0.f;
    apply();
    CHECK(!light.active && !vision.active);
    return 0;
}
