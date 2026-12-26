// How strongly areas come closer to each other in which light (local_tone_now in surroundings.h). Plain executable: returns the failure count.
#include "scenes/model/model_settings.h"
#include "scenes/model/surroundings.h"

#include <glm/glm.hpp>

#include <cmath>
#include <cstdio>

static int g_failures = 0;

static void expect(float got, float want, const char* what)
{
    const bool ok = std::abs(got - want) < 0.002f;
    std::printf("%s %s: %.3f\n", ok ? "  ok" : "FAIL", what, static_cast<double>(got));
    if (!ok) ++g_failures;
}

static Surroundings sun_at(float degrees)
{
    Surroundings sky;
    sky.moment.to_sun = {std::cos(glm::radians(degrees)), std::sin(glm::radians(degrees)), 0};
    return sky;
}

static Surroundings photograph(float brightness)
{
    Surroundings sky;
    sky.photograph = "a.hdr";
    sky.brightness = brightness;
    return sky;
}

static void each_light(int mistake = 0)
{
    const auto with = [&](float hour, bool night) {
        ModelSettings s = {.mistake = mistake, .night = night, .time_of_day = hour};
        s.local_tone.strength = 0.4f;
        return s;
    };
    ModelSettings hour = with(17.0f, false), night = with(-1.0f, true), older = with(-1.0f, false);
    expect(local_tone_now(sun_at(50), hour), 0.16f, "at noon");
    expect(local_tone_now(sun_at(3), hour), 0.4f, "with a low sun");
    expect(local_tone_now(sun_at(-20), hour), 0.4f, "at midnight");
    expect(local_tone_now(sun_at(50), night), 0.4f, "in a calculated night");
    older.sun_elevation = 60;
    expect(local_tone_now({}, older), 0.16f, "under the older sky, whose sun is put somewhere");
    older.sun_elevation = 5;
    expect(local_tone_now({}, older), 0.4f, "and put low");
    older.sun_elevation = 60;
    expect(local_tone_now(photograph(-5.1f), older), 0.4f, "before the photograph of a night");
    expect(local_tone_now(photograph(-0.4f), hour), 0.16f, "and of a day, whatever the hour");
}

static void whoever_sets_it_is_right()
{
    ModelSettings s = {.sun_elevation = 60, .time_of_day = -1.0f};
    s.local_tone.strength = 0.3f;
    s.tone_by_sun = false;
    expect(local_tone_now(photograph(0), s), 0.3f, "set for a photograph of a day");
    expect(local_tone_now({}, s), 0.3f, "set for a high sun");
    s.local_tone.strength = 0;
    expect(local_tone_now({}, s), 0, "off");
    s.local_tone.strength = 7;
    expect(local_tone_now({}, s), kMostLocalTone, "never more than allowed");
}

int main()
{
    each_light();
    whoever_sets_it_is_right();
    for (const int mistake : {672, 673}) {
        const int before = g_failures;
        std::printf("mistake %d; the next FAIL is wanted\n", mistake);
        each_light(mistake);
        const bool noticed = g_failures > before;
        g_failures = noticed ? before : before + 1;
        std::printf("%s mistake %d is noticed\n", noticed ? "  ok" : "FAIL", mistake);
    }
    if (g_failures == 0) std::printf("all checks passed\n");
    return g_failures;
}
