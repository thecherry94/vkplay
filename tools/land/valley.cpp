// What gives the valley its size: one knows how large a house is. A hamlet of eighteen houses with a church, a road with trees beside it, brooks whose way one sees
// by the trees that follow them, and bales of hay. From our meadow the church is thirty pixels high, so everything is simple; but one can walk there.
#include "land.h"

#include "../paint.h"

#include <cmath>

namespace land {

namespace {

void quad(MeshData& m, vec3 a, vec3 b, vec3 c, vec3 d, float uv)       // counter-clockwise from outside; the picture is `uv` metres wide and stands upright
{
    const vec3 along = glm::normalize(b - a), up = glm::normalize(glm::cross(glm::cross(along, d - a), along));
    const auto at = [&](vec3 p) { return vec2(glm::dot(p, along), -glm::dot(p, up)) / uv; };
    triangle(m, a, b, c, at(a), at(b), at(c));
    triangle(m, a, c, d, at(a), at(c), at(d));
}

void block(MeshData& m, vec3 low, vec3 high, float uv = 1)
{
    const vec3 a = low, b = high;
    quad(m, {a.x, a.y, b.z}, {b.x, a.y, b.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}, uv);
    quad(m, {b.x, a.y, a.z}, {a.x, a.y, a.z}, {a.x, b.y, a.z}, {b.x, b.y, a.z}, uv);
    quad(m, {b.x, a.y, b.z}, {b.x, a.y, a.z}, {b.x, b.y, a.z}, {b.x, b.y, b.z}, uv);
    quad(m, {a.x, a.y, a.z}, {a.x, a.y, b.z}, {a.x, b.y, b.z}, {a.x, b.y, a.z}, uv);
    quad(m, {a.x, b.y, b.z}, {b.x, b.y, b.z}, {b.x, b.y, a.z}, {a.x, b.y, a.z}, uv);
}

struct House { float wide, deep, eaves, steep; const char *wall, *roof; int floors; };      // the ridge runs along x; steep: of the roof, rise per metre

// Walls, two gables, a roof that reaches over them, windows with frames, a chimney.
int house(const House& h, uint64_t seed)
{
    Rng rng(seed);
    MeshData walls, roof, frames, glass, wood;
    const float x = h.wide / 2, z = h.deep / 2, ridge = h.eaves + z * h.steep;
    block(walls, {-x, -1.5f, -z}, {x, h.eaves, z}, 2);
    for (const float s : {1.0f, -1.0f}) triangle(walls, {s * x, h.eaves, s * z}, {s * x, h.eaves, -s * z}, {s * x, ridge, 0}, vec2(s * z, -h.eaves) / 2.0f, vec2(-s * z, -h.eaves) / 2.0f, vec2(0, -ridge) / 2.0f);
    const float over = 0.55f, low = h.eaves - over * h.steep, thick = 0.16f;
    for (const float s : {1.0f, -1.0f}) {
        const vec3 a(-s * (x + 0.35f), low, s * (z + over)), b(s * (x + 0.35f), low, s * (z + over)), c(s * (x + 0.35f), ridge, 0), d(-s * (x + 0.35f), ridge, 0), up(0, thick, 0);
        quad(roof, a + up, b + up, c + up, d + up, 3);
        quad(roof, b, a, d, c, 3);
        quad(roof, a, b, b + up, a + up, 3);
        quad(roof, b, c, c + up, b + up, 3), quad(roof, d, a, a + up, d + up, 3);
    }
    const auto window = [&](vec3 at, vec3 right, float wide, float high) {     // `right`: along the wall, seen from outside
        const vec3 out = glm::cross(right, vec3(0, 1, 0)) , w = right * (wide / 2), t(0, high / 2, 0);
        const auto pane = [&](MeshData& m, vec3 c, vec3 half, vec3 tall, float off) { quad(m, c - half - tall + out * off, c + half - tall + out * off, c + half + tall + out * off, c - half + tall + out * off, 1); };
        pane(frames, at, w + right * 0.09f, t + vec3(0, 0.09f, 0), 0.02f);
        for (const float s : {-1.0f, 1.0f}) pane(glass, at + right * (s * (wide / 4 + 0.015f)), right * (wide / 4 - 0.03f), t, 0.03f);
        if (rng.unit() < 0.6f) for (const float s : {-1.0f, 1.0f}) pane(wood, at + right * (s * (wide * 0.75f + 0.12f)), right * (wide / 4), t, 0.05f);     // shutters
    };
    for (int floor = 0; floor < h.floors; ++floor) {
        const float y = 1.55f + 2.75f * static_cast<float>(floor);
        const int across = static_cast<int>(h.wide / 2.7f), through = static_cast<int>(h.deep / 3.0f);
        for (const float s : {1.0f, -1.0f}) {
            for (int i = 0; i < across; ++i) {
                const float at = (static_cast<float>(i) + 0.5f) / static_cast<float>(across) * h.wide - x;
                if (floor == 0 && s > 0 && i == across / 2) block(wood, {at - 0.55f, -0.2f, z}, {at + 0.55f, 2.1f, z + 0.05f});
                else window({s * at, y, s * z}, {s, 0, 0}, 1.0f, 1.25f);
            }
            for (int i = 0; i < through; ++i) window({s * x, y, -s * ((static_cast<float>(i) + 0.5f) / static_cast<float>(through) * h.deep - z)}, {0, 0, -s}, 0.95f, 1.25f);
        }
    }
    if (h.floors > 0) {
        for (const float s : {1.0f, -1.0f}) window({s * x, h.eaves + 0.42f * (ridge - h.eaves), 0}, {0, 0, -s}, 0.9f, 1.1f);
        block(walls, {x * 0.35f, ridge - 1.2f, -0.9f}, {x * 0.35f + 0.6f, ridge + 0.85f, -0.35f}, 2);
    } else {                            // a barn has a gate
        block(wood, {-1.9f, -0.2f, z}, {1.9f, 3.4f, z + 0.06f});
    }
    std::vector<Part> parts = {{h.wall, walls}, {h.roof, roof}, {"boards", wood}, {"frame", frames}, {"window", glass}};
    std::erase_if(parts, [](const Part& p) { return p.mesh.indices.empty(); });
    return file().mesh("house", parts);
}

int church()
{
    MeshData walls, roof, glass;
    const auto gabled = [&](float x0, float x1, float z, float eaves, float ridge) {
        block(walls, {x0, -1.5f, -z}, {x1, eaves, z}, 2);
        for (const float s : {1.0f, -1.0f}) {
            const float x = s > 0 ? x1 : x0;
            triangle(walls, {x, eaves, s * z}, {x, eaves, -s * z}, {x, ridge, 0}, vec2(s * z, -eaves) / 2.0f, vec2(-s * z, -eaves) / 2.0f, vec2(0, -ridge) / 2.0f);
            const float a = s > 0 ? x0 - 0.3f : x1 + 0.3f, b = s > 0 ? x1 + 0.3f : x0 - 0.3f;
            quad(roof, {a, eaves - 0.5f, s * (z + 0.4f)}, {b, eaves - 0.5f, s * (z + 0.4f)}, {b, ridge + 0.15f, 0}, {a, ridge + 0.15f, 0}, 3);
        }
    };
    gabled(-9, 9, 4.8f, 7.5f, 14.0f);                       // the nave, and behind it the choir
    gabled(9, 14.5f, 3.4f, 6.0f, 10.5f);
    block(walls, {-14.4f, -1.5f, -2.7f}, {-9, 19.0f, 2.7f}, 2);
    const vec3 top(-11.7f, 34.0f, 0);
    const vec3 foot[4] = {{-14.8f, 18.8f, 3.1f}, {-8.6f, 18.8f, 3.1f}, {-8.6f, 18.8f, -3.1f}, {-14.8f, 18.8f, -3.1f}};
    for (int i = 0; i < 4; ++i) {                           // four sides that become slimmer above
        const vec3 a = foot[i], b = foot[(i + 1) % 4], c = glm::mix(vec3(top.x, 22.5f, 0), vec3(b.x, 22.5f, b.z), 0.62f), d = glm::mix(vec3(top.x, 22.5f, 0), vec3(a.x, 22.5f, a.z), 0.62f);
        quad(roof, a, b, c, d, 3);
        triangle(roof, d, c, top, {0, 0}, {3, 0}, {1.5f, -11});
    }
    const auto light = [&](vec3 at, vec3 right, float wide, float high) {
        const vec3 out = glm::cross(right, vec3(0, 1, 0)) * 0.03f, w = right * (wide / 2);
        quad(glass, at - w + out, at + w + out, at + w + vec3(0, high, 0) + out, at - w + vec3(0, high, 0) + out, 1);
        triangle(glass, at - w + vec3(0, high, 0) + out, at + w + vec3(0, high, 0) + out, at + vec3(0, high + 0.8f * wide, 0) + out, {0, 0}, {1, 0}, {0.5f, -1});
    };
    for (const float s : {1.0f, -1.0f}) {
        for (int i = 0; i < 4; ++i) light({s * (-6.6f + 4.4f * static_cast<float>(i)), 2.2f, s * 4.8f}, {s, 0, 0}, 1.1f, 3.0f);
        light({-11.7f, 15.0f, s * 2.7f}, {s, 0, 0}, 1.2f, 1.8f);
    }
    light({-14.4f, 15.0f, 0}, {0, 0, 1}, 1.2f, 1.8f);
    return file().mesh("church", {{"wall white", walls}, {"roof slate", roof}, {"window", glass}});
}

const std::vector<vec2>& road()
{
    static const std::vector<vec2> way = smooth({{-1500, -1180}, {-1180, -1010}, {-850, -960}, {-560, -900}, {-330, -800}, {-190, -770}, {-92, -768}, {30, -790}, {190, -770}, {420, -830}, {700, -870}, {980, -1000}, {1300, -1040}, {1600, -1120}});
    return way;
}

struct Standing { vec2 at; float turn, reach; int what; };       // reach: of the circle around it
const std::vector<Standing>& houses()
{
    // Along the road and the end of the track, never quite in line. 0 to 7: houses, 8 and 9: barns, 10: the church.
    static const std::vector<Standing> all = {
        {{-118, -745}, 8, 17, 10}, {{-160, -790}, 12, 8, 0}, {{-196, -752}, 10, 8, 3}, {{-226, -790}, 28, 8, 1}, {{-216, -814}, -62, 11, 8}, {{-70, -795}, -10, 8, 2}, {{-44, -758}, -14, 8, 4}, {{-34, -806}, -12, 8, 5},
        {{-16, -742}, 74, 8, 6}, {{2, -768}, -6, 8, 7}, {{20, -812}, -8, 11, 9}, {{48, -770}, 4, 8, 1}, {{64, -806}, 6, 8, 3}, {{-70, -715}, 82, 8, 5}, {{-48, -690}, 78, 11, 8}, {{-104, -700}, 100, 8, 2},
        {{98, -758}, 3, 8, 0}, {{-262, -768}, 24, 8, 6}, {{118, -800}, 0, 11, 9}};
    return all;
}

float beside_road(vec2 at)
{
    float best = 1e9f;
    const std::vector<vec2>& t = road();
    for (size_t i = 0; i + 1 < t.size(); ++i) {
        const vec2 way = t[i + 1] - t[i], off = at - t[i];
        best = std::min(best, glm::length(off - way * std::clamp(glm::dot(off, way) / glm::dot(way, way), 0.0f, 1.0f)));
    }
    return best;
}

}   // namespace

const std::vector<vec2>& valley_road() { return road(); }

bool clear_of_houses(vec2 at, float margin)
{
    if (glm::distance(at, kHamlet) < 400) for (const Standing& h : houses()) if (glm::distance(at, h.at) < h.reach + margin) return false;
    return beside_road(at) > 2.6f + margin && clear_of_sites(at, margin);
}

void valley()
{
    ModelFile& f = file();
    Rng rng(24);
    static constexpr House kinds[] = {
        {11.5f, 8.8f, 5.4f, 1.02f, "wall white", "roof red", 2}, {9.6f, 8.2f, 3.0f, 1.15f, "wall cream", "roof red", 1}, {12.4f, 9.2f, 5.6f, 0.95f, "wall cream", "roof brown", 2}, {10.2f, 8.6f, 5.2f, 1.05f, "wall ochre", "roof red", 2},
        {13.5f, 9.6f, 3.1f, 1.10f, "wall white", "roof brown", 1}, {9.4f, 7.8f, 5.3f, 1.12f, "wall white", "roof brown", 2}, {10.8f, 8.4f, 3.0f, 1.08f, "wall ochre", "roof brown", 1}, {12.0f, 9.0f, 5.5f, 1.00f, "wall cream", "roof red", 2},
        {17.0f, 10.5f, 4.6f, 0.90f, "boards", "roof red", 0}, {15.0f, 9.8f, 4.4f, 0.95f, "boards", "roof brown", 0}};
    std::vector<int> meshes;
    for (size_t i = 0; i < std::size(kinds); ++i) meshes.push_back(house(kinds[i], 50 + i));
    meshes.push_back(church());
    for (const Standing& h : houses()) stand("house", meshes[static_cast<size_t>(h.what)], {.at = {h.at.x, mesh_height(h.at) + 0.15f, h.at.y}, .turn = turned(h.turn)});
    // Gardens: a tree or two and some bushes beside every house.
    for (const Standing& h : houses()) {
        for (int i = 0; i < 5; ++i) {
            const float a = rng.in(0, 2 * kPi);
            const vec2 at = h.at + (h.reach + rng.in(2.5f, 9)) * vec2(std::cos(a), std::sin(a));
            if (!clear_of_houses(at, 1.6f) || std::abs(beside_track(at).across) < 3 || glm::distance(at, kLookout) < 24) continue;
            const TreeKind& kind = i < 2 ? (rng.unit() < 0.6f ? kLime : kBirch) : kBush;
            const float size = i < 2 ? rng.in(0.35f, 0.70f) : rng.in(0.45f, 0.9f);
            stand(kind.name, tree_for(kind, std::max(from_people(at), 40.0f), rng), {.at = {at.x, mesh_height(at) - 0.05f, at.y}, .turn = turned(rng.in(0, 360)), .scale = vec3(size)}, tree_sways(kind, std::max(from_people(at), 40.0f)));
        }
    }

    f.object("road", {{"asphalt", strip(road(), 4.8f, 6, 2.5f, [](vec2 p, float s) { return mesh_height(p) + 0.10f - 0.03f * std::abs(s); })}});
    site_roads();
    float gone = 0, next = 0;
    for (size_t i = 0; i + 1 < road().size(); ++i) {
        const vec2 a = road()[i], way = road()[i + 1] - a;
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
        std::erase_if(brook, [](vec2 p) { return glm::length(p) > 3400; });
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
        quad(bale, pb - w, pb + w, pa + w, pa - w, 1);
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
