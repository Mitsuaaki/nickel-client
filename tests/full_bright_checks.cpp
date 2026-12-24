// Exercise the shared light controls and the reference used by the GPU probes.
#include <nickel/full_bright.hpp>
#include <cstdio>
#include <limits>

#define CHECK(test) do { if (!(test)) { std::fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (false)

int main() {
    using namespace nickel::lighting;
    const auto both = plan(true, "Combined", 100);
    CHECK(both.game == 1 && both.shadows == 1);
    const auto oldProfile = plan(true, "", 50);
    CHECK(oldProfile.game == .5f && oldProfile.shadows == .5f);
    CHECK(plan(false, "Combined", 100).shadows == 0);
    CHECK(plan(false, "Combined", 100).game == 0);
    CHECK(plan(true, "Game light", 100).shadows == 0);
    CHECK(plan(true, "Game light", 100).game == 1);
    CHECK(plan(true, "Shadows only", 100).game == 0);
    CHECK(plan(true, "Shadows only", 120).shadows == 1);
    for (float value : {0.f, -5.f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()}) {
        auto off = plan(true, "Combined", value);
        CHECK(off.game == 0 && off.shadows == 0);
    }
    CHECK(!needsLight(0, false, 1));
    CHECK(!needsLight(.3f, true, .5f));
    CHECK(!needsLight(.5f, true, .5f));
    CHECK(needsLight(.5f, true, .3f));
    CHECK(needsLight(.5f, false, 1));
    for (int step = 0; step <= 100; ++step) {
        const float amount = step / 100.f;
        float last = -1;
        for (int i = 0; i <= 4096; ++i) {
            const float p = i / 4096.f;
            const float out = p * shadowScale(p, amount);
            CHECK(out > last && out >= p && out <= 1.f);
            if (!i || !step || p >= cutoff) CHECK(out == p);
            last = out;
        }
    }
    CHECK(16 * shadowScale(16.f / 255, 1) > 70);
    CHECK(32 * shadowScale(32.f / 255, 1) > 100);
    CHECK(shadowScale(1.5f, 1) == 1.f);
    CHECK(shadowScale(.1f, 1) > shadowScale(.1f, .5f));
    return 0;
}
