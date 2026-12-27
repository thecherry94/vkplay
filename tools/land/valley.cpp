// What gives the valley its size: one knows how large a house is. A hamlet (farm.cpp, church.cpp), a road with trees beside it (road.cpp), brooks whose way one sees by the trees that follow them, and bales of hay.
#include "outskirts.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>

namespace land {

static bool all_around(vec2 at, float margin, const auto& is) { return is(at) && is(at + vec2(margin, 0)) && is(at - vec2(margin, 0)) && is(at + vec2(0, margin)) && is(at - vec2(0, margin)); }
bool clear_of_buildings(vec2 at, float margin) { return clear_of_sites(at, margin) && all_around(at, margin, [](vec2 p) { return ground_at(p) != Ground::Built; }); }
bool clear_of_houses(vec2 at, float margin)
{
    return beside_roads(at) > margin && clear_of_sites(at, margin) && all_around(at, margin, [](vec2 p) { return ground_at(p) == Ground::Wild; });
}

void valley()
{
    ModelFile& f = file();
    Rng rng(24);
    if (!sites().empty()) yard_materials();
    farms();
    wires();
    roads();
    site_rims();
    outskirts();
    float gone = 0, next = 0;
    const std::vector<vec2>& road = valley_road();
    for (size_t i = 0; i + 1 < road.size(); ++i) {
        const vec2 a = road[i], way = road[i + 1] - a;
        const float length = glm::length(way);
        for (; next < gone + length; next += rng.in(12.5f, 15.5f)) {
            const vec2 on = a + way * ((next - gone) / length), side = vec2(-way.y, way.x) / length;
            if (glm::distance(on, kHamlet) < 190 || noise2(on / 160.0f, 0, 0, 79) < -0.22f) continue;
            const vec2 at = on + side * 5.2f;
            stand("lime", tree_for(kLime, std::max(from_people(at), 60.0f), rng), {.at = {at.x, mesh_height(at) - 0.05f, at.y}, .turn = turned(rng.in(0, 360)), .scale = vec3(rng.in(0.48f, 0.66f))}, tree_sways(kLime, std::max(from_people(at), 60.0f)));
        }
        gone += length;
    }

    // Alders and birches follow the water; the water itself is narrow and dark.
    std::vector<Part> water;
    for (std::vector<vec2> brook : streams(1.3e6f)) {
        for (vec2& p : brook) p -= kPlace;
        std::erase_if(brook, [](vec2 p) { return glm::length(p) > 3400 || under_water(p, 0); });
        if (brook.size() < 8) continue;
        water.push_back({"water", strip(brook, 2.4f, 2, 4, [](vec2 p, float) { return mesh_height(p) + 0.05f; })});
        for (size_t i = 0; i + 1 < brook.size(); ++i) {
            const vec2 way = brook[i + 1] - brook[i];
            if (glm::length(way) > 200) continue;                // where a piece outside has been left out
            for (float s = 0; s < 1; s += 6.0f / std::max(glm::length(way), 1.0f)) {
                const vec2 at = brook[i] + way * s + rng.in(2.2f, 4.5f) * (rng.unit() < 0.5f ? 1.0f : -1.0f) * vec2(-way.y, way.x) / glm::length(way);
                if (noise2(at / 70.0f, 0, 0, 80) < -0.12f || wooded(at) > 0.1f || !clear_of_houses(at, 6) || inside_meadow(at) > -20) continue;
                const float u = rng.unit(), size = rng.in(0.5f, 0.95f);
                const TreeKind& kind = u < 0.45f ? kBush : u < 0.75f ? kBirch : kOak;
                stand(kind.name, tree_for(kind, std::max(from_people(at), 200.0f), rng), {.at = {at.x, mesh_height(at) - 0.05f, at.y}, .turn = turned(rng.in(0, 360)), .scale = vec3(kind.habit == Habit::Bush ? 1.6f * size : size)}, tree_sways(kind, std::max(from_people(at), 200.0f)));
            }
        }
    }
    f.object("brooks", water);

    // Round bales wait on fields that have been cut.
    MeshData bale;
    constexpr int kAround = 18;
    for (int i = 0; i < kAround; ++i) {
        const float a = 2 * kPi * static_cast<float>(i) / kAround, b = 2 * kPi * static_cast<float>(i + 1) / kAround;
        const vec3 pa(0, 0.72f * std::cos(a), 0.72f * std::sin(a)), pb(0, 0.72f * std::cos(b), 0.72f * std::sin(b)), w(0.62f, 0, 0);
        const float u0 = 0.72f * a, u1 = 0.72f * b;
        face(bale, {pb - w, pb + w, pa + w, pa - w}, {{-0.62f, u1}, {0.62f, u1}, {0.62f, u0}, {-0.62f, u0}});
        triangle(bale, w, pa + w, pb + w, {0.5f, 0.5f}, vec2(pa.z, pa.y) + 0.5f, vec2(pb.z, pb.y) + 0.5f);
        triangle(bale, -w, pb - w, pa - w, {0.5f, 0.5f}, vec2(pb.z, pb.y) + 0.5f, vec2(pa.z, pa.y) + 0.5f);
    }
    const int mesh = f.mesh("bale", {{"hay", bale}});
    for (float z = -900; z < 300; z += 27) {
        for (float x = -900; x < 900; x += 27) {
            const vec2 at = vec2(x, z) + vec2(rng.in(-9, 9), rng.in(-9, 9));
            const Acre field = field_at(at);
            if (field.crop != Crop::Hay || field.edge < 7 || inside_meadow(at) > -10 || wooded(at) > 0 || !clear_of_houses(at, 8) || rng.unit() < 0.35f) continue;
            stand("bale", mesh, {.at = {at.x, mesh_height(at) + 0.66f, at.y}, .turn = turned(rng.in(0, 360))});
        }
    }
}

}   // namespace land
