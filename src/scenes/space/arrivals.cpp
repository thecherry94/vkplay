#include "scenes/space/arrivals.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

// book-begin: arrival
float arrival_brakes(float length) { return kBrakes * std::clamp(std::sqrt(length / 18.0f), 1.0f, 2.4f); }

ArrivalLook arrival_look(float since, float length)
{
    ArrivalLook a;
    const float brakes = arrival_brakes(length), t = (since - kOmen) / brakes;
    if (since < 0) return a;
    a.over = since > kOmen + brakes + kWakeLasts;
    a.omen = since < kOmen ? (since / kOmen) * (since / kOmen) : std::max(0.0f, 1 - 3 * t);
    if (t < 0) return a;
    a.there = true;
    const float left = 1 - std::min(t, 1.0f);           // it brakes the harder the closer it is
    a.back = 130 * std::max(length, 18.0f) * left * left * left * left;
    a.longer = 1 + std::min(46.0f, 1400 / length) * left * left * left;
    a.light = t < 1 ? 1.0f : std::max(0.0f, 1 - (since - kOmen - brakes) / kWakeLasts);
    return a;
}

TearLook tear_look(float since)
{
    TearLook t;
    t.over = since < 0 || since > kTears + kPushes + kCloses;
    if (t.over) return t.out = since < 0 ? 0.0f : 1.0f, t;
    const float x = std::clamp((since - kTears) / kPushes, 0.0f, 1.0f);
    t.omen = std::min(1.0f, since / kTears);
    t.out = since < kTears ? 0.0f : std::max(0.012f, 1 - (1 - x) * (1 - x) * (1 - x));
    t.open = since < kTears ? 0.0f : std::min(1.0f, 7 * x + 0.1f) * (1 - glm::smoothstep(kTears + kPushes, kTears + kPushes + kCloses, since));
    return t;
}

glm::mat4 tear_squeezes(float out, float stern)
{
    return glm::translate(glm::scale(glm::translate(glm::mat4(1), glm::vec3(0, 0, stern)), glm::vec3(1, 1, out)), glm::vec3(0, 0, -stern));
}
// book-end: arrival
