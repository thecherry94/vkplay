// What people have made of the land: fields, each with its crop and its rows, hedges between some of them, and the woods they have left.
#include "land.h"

#include "../paint.h"

#include <cmath>

namespace land {

// Fields are the cells around points strewn over a grid that lies askew.
Acre field_at(vec2 at)
{
    constexpr vec2 kSize(230, 135);
    const vec2 bent = at + 40.0f * vec2(noise2(at / 300.0f, 0, 0, 101), noise2(at / 300.0f, 0, 0, 102)), lain(0.90f * bent.x + 0.43f * bent.y, 0.90f * bent.y - 0.43f * bent.x), g = lain / kSize;
    Acre f{};
    float first = 1e9f, second = 1e9f;
    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            const vec2 c = glm::floor(g) + vec2(i, j);
            Rng rng(static_cast<uint64_t>((static_cast<int64_t>(c.x) + 4096) * 8192 + static_cast<int64_t>(c.y) + 4096));
            const vec2 off = glm::abs(g - c - vec2(rng.in(0.25f, 0.75f), rng.in(0.25f, 0.75f)));
            const float away = off.x + off.y;
            const uint32_t number = rng.next();
            if (away < first) second = first, f.neighbour = f.number, first = away, f.number = number;
            else if (away < second) second = away, f.neighbour = number;
        }
    }
    Rng rng(f.number);
    static constexpr Crop kinds[] = {Crop::Meadow, Crop::Mown, Crop::Hay, Crop::Barley, Crop::Wheat, Crop::Maize, Crop::Meadow, Crop::Wheat, Crop::Mown};
    f.crop = kinds[rng.next() % std::size(kinds)];
    f.edge = (second - first) * 85;
    f.crosses = rng.unit() >= 0.7f;         // borders bend, rows do not
    f.across = f.crosses ? glm::dot(at, -kRowsRun) : glm::dot(at, vec2(-kRowsRun.y, kRowsRun.x));
    f.hedge = (f.number ^ f.neighbour) % 100 < 40;
    return f;
}

vec3 field_color(vec2 at)
{
    const Acre f = field_at(at);
    Rng rng(f.number + 77);
    const float light = rng.in(0.88f, 1.12f), fine = fbm2(at / 9.0f, 0, 0, 4, 104), large = fbm2(at / 55.0f, 0, 0, 4, 103);
    // Wheels run through a crop every 18 metres, two of them side by side.
    const float lane = std::abs(f.across / 18 - std::round(f.across / 18)) * 18, wheels = ramp(0.55f, 0.25f, std::abs(lane - 0.95f));
    const float swath = std::sin(f.across * kPi / 5.2f) > 0 ? 1.0f : -1.0f, rakes = std::abs(f.across / kSwathsApart - std::round(f.across / kSwathsApart)) * kSwathsApart;
    const auto sheet = [](Crop crop) { return sheet_color(kFirstCrop + static_cast<int>(crop) - static_cast<int>(Crop::Mown)); };
    vec3 c;
    switch (f.crop) {
        case Crop::Mown: c = sheet(f.crop) * (1 + 0.07f * swath); break;
        case Crop::Hay: c = glm::mix(vec3(0.155f, 0.135f, 0.070f), sheet(f.crop), ramp(0.5f, 1.0f, rakes)); break;       // cut, and raked into rows
        case Crop::Barley:
        case Crop::Wheat: c = glm::mix(sheet(f.crop), vec3(0.075f, 0.066f, 0.040f), 0.65f * wheels); break;
        case Crop::Maize: c = sheet(f.crop) * (1 + 0.25f * large + 0.15f * std::sin(f.across * 2 * kPi / 0.75f)); break;
        default: c = kMeadowSheet; break;
    }
    c *= light * (1 + 0.22f * large + 0.20f * fine);
    return glm::mix(c, kMeadowSheet, ramp(3.5f, 1.5f, f.edge));     // a green strip between two fields
}

// Woods stand where it is steep or high, and never quite where one expects them; people have cleared pieces of them.
float wooded(vec2 at)
{
    const float in = inside_meadow(at);
    if (in > -8 || glm::distance(at, kHamlet) < 240 || from_sites(at) < 40 || (from_sites(at) < 450 && beside_roads(at, 13) < 12)) return 0;
    const vec2 c = kPlace + at;
    const float dx = carved_height(c + vec2(30, 0)) - carved_height(c - vec2(30, 0)), dz = carved_height(c + vec2(0, 30)) - carved_height(c - vec2(0, 30));
    const float steep = std::sqrt(dx * dx + dz * dz) / 60, high = carved_height(c);
    float likes = 5.0f * (steep - 0.15f) + 0.0022f * (high - 160) + 0.95f * noise2(at / 520.0f, 0, 0, 56) + 0.35f * noise2(at / 130.0f, 0, 0, 57) + 0.10f * noise2(at / 38.0f, 0, 0, 59);
    likes -= 1.1f * ramp(0.42f, 0.62f, noise2(at / 260.0f, 0, 0, 60)) + 2.0f * ramp(330, 250, glm::distance(at, kHamlet));
    likes += 1.2f * ramp(20, 120, at.y) * ramp(700, 300, glm::length(at));           // behind us it begins at the edge of the meadow
    return under_water(at, 1) ? 0 : std::max(ramp(0.0f, 0.06f, likes) * ramp(8, 16, -in), on_moraine(at));
}

bool in_spruces(vec2 at)
{
    const vec2 lain(0.8f * at.x + 0.6f * at.y, 0.8f * at.y - 0.6f * at.x);          // planted, so with straight edges
    const vec2 block = glm::floor((lain + 25.0f * noise2(at / 200.0f, 0, 0, 69)) / vec2(190, 120));
    return noise2(block * 0.37f + 0.5f, 0, 0, 70) + 0.0009f * (carved_height(kPlace + at) - 260) > 0.12f;
}

}   // namespace land
