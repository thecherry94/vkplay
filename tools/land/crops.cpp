// What grows on the fields beside the ways: wheat and barley in rows a hand's breadth apart, young maize with bare soil between, meadows that have been cut, and hay that lies in rows to dry.
// It is the middle of June. Further away fields are a picture seen from above (pictures.cpp), in the same colours.
#include "plants.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

namespace land {

namespace {

// The picture "crops" is laid out like that of the meadow: blades above, colours below.
enum Blades { WheatBlades = 0, BarleyBlades = 10, MaizeBlades = 18, StubBlades = 24, GreenBlades = 29 };
enum Tint { WheatStem, WheatEar, BarleyStem, BarleyEar, Awn, MaizeStem, HayPale, HayGreen, HayGrey };
float column(Rng& rng, int first, int count) { return (static_cast<float>(first + static_cast<int>(rng.next() % static_cast<uint32_t>(count))) + 0.5f) / kShades; }

void leaf(MeshData& to, const std::vector<vec3>& path, float a, float wide, float u, bool pointed, bool fold)
{
    std::vector<vec3> sides(path.size(), vec3(-std::sin(a), 0.12f, std::cos(a)));
    std::vector<float> widths;
    const auto n = static_cast<float>(path.size() - 1);
    for (size_t i = 0; i < path.size(); ++i) {
        const float t = static_cast<float>(i) / n;
        widths.push_back(pointed && i + 1 == path.size() ? 0 : wide * (pointed ? std::min(0.28f + 2.2f * t, 1.25f * (1.15f - t * t)) : 1.0f));
    }
    const float half = kShadeWide / 2;
    MeshData m = fold ? folded(path, sides, widths, 0.20f, u - half, u + half) : ribbon(path, sides, widths, u - half, u + half);
    for (Vertex& v : m.vertices) v.uv.y = 0.01f + 0.47f * v.uv.y;
    append(to, m);
}

// A straight stalk with an ear. Barley's bends over and has long awns.
void corn(MeshData& to, Rng& rng, vec3 root, bool barley, float wider, bool simple)
{
    const float a = rng.in(0, 2 * kPi), high = (barley ? 0.82f : 0.74f) * rng.in(0.90f, 1.07f), out = high * rng.in(0.02f, 0.12f), wide = 0.0034f * wider;
    const std::vector<vec3> path = bow(root, a, high, out, 0.01f, 2);
    const float b = rng.in(0, 2 * kPi);
    MeshData stem = ribbon(path, std::vector<vec3>(3, vec3(std::cos(b), 0, std::sin(b))), {wide, wide, 0.8f * wide}, 0, 0);
    for (Vertex& v : stem.vertices) v.uv = swatch(barley ? BarleyStem : WheatStem, 0.1f + 0.8f * v.uv.y);
    append(to, stem);
    // The ear: four sides, thickest below its middle.
    const vec3 along = glm::normalize(path[2] - path[1] + (barley ? vec3(std::cos(a), -0.4f, std::sin(a)) * 0.5f : vec3(0)));
    const float length = (barley ? 0.075f : 0.085f) * rng.in(0.85f, 1.15f), thick = (barley ? 0.0052f : 0.0062f) * wider * (simple ? 1.5f : 1.0f);        // a flat one is seen from its edge as well
    const mat4 stands = frame(path.back() - 0.004f * along, along, vec3(std::cos(b), 0.2f, std::sin(b)));
    const auto at = [&](float x, vec2 o) { return vec3(stands * glm::vec4(x * length, thick * o.x, thick * o.y, 1)); };
    const int color = barley ? BarleyEar : WheatEar;
    const vec2 ring[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    for (int s = 0; s < 4; s += simple ? 2 : 1) {
        const vec2 o = ring[s], p = simple ? -o : ring[(s + 1) % 4];
        const vec2 low = swatch(color, rng.in(0.1f, 0.6f)), top = swatch(color, rng.in(0.5f, 1.0f));
        triangle(to, at(0, 0.3f * o), at(0.4f, o), at(0.4f, p), low, low, low);
        triangle(to, at(0.4f, o), at(1, {}), at(0.4f, p), low, top, low);
        if (simple) break;
    }
    if (barley) {
        for (int i = 0; i < (simple ? 2 : 6); ++i) {
            const vec3 from = at(0.2f + 0.13f * static_cast<float>(i), {}), way = glm::normalize(along + 0.22f * anywhere_on_ball(rng)) * rng.in(0.09f, 0.13f), across = glm::normalize(glm::cross(way, anywhere_on_ball(rng)));
            triangle(to, from - 0.0005f * wider * across, from + 0.0005f * wider * across, from + way, swatch(Awn, 0.4f), swatch(Awn, 0.4f), swatch(Awn, 1));
        }
    }
    const int leaves = simple ? 2 : 3;
    for (int i = 0; i < leaves; ++i) {
        const float t = 0.35f + 0.20f * static_cast<float>(i) + rng.in(-0.05f, 0.05f), c = rng.in(0, 2 * kPi), reach = rng.in(0.14f, 0.24f);
        const vec3 node = t < 0.5f ? glm::mix(path[0], path[1], 2 * t) : glm::mix(path[1], path[2], 2 * t - 1), way(std::cos(c), 0, std::sin(c));
        std::vector<vec3> bent = {node, node + way * (0.35f * reach) + vec3(0, 0.55f * reach, 0), node + way * (0.85f * reach) + vec3(0, 0.35f * reach, 0)};
        if (simple) bent.erase(bent.begin() + 1);
        leaf(to, bent, c, 0.011f * wider, column(rng, barley ? BarleyBlades : WheatBlades, barley ? 8 : 10), true, false);
    }
}

// Young maize, knee-high: leaves like fountains, two rows of them out of one stalk.
void maize(MeshData& to, Rng& rng, vec3 root, bool simple)
{
    const float high = rng.in(0.40f, 0.62f), a = rng.in(0, 2 * kPi);
    const std::vector<vec3> stem = {root, root + vec3(0, 0.45f * high, 0)};
    for (const float turned : {0.0f, kPi / 2}) {
        MeshData m = ribbon(stem, std::vector<vec3>(2, vec3(std::cos(a + turned), 0, std::sin(a + turned))), {0.019f, 0.010f}, 0, 0);
        for (Vertex& v : m.vertices) v.uv = swatch(MaizeStem, 0.2f + 0.6f * v.uv.y);
        append(to, m);
    }
    const int leaves = simple ? 5 : 7;
    for (int i = 0; i < leaves; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(leaves - 1), c = a + (i % 2 ? kPi : 0.0f) + rng.in(-0.35f, 0.35f), length = high * rng.in(0.75f, 1.0f) * (0.60f + 1.4f * t * (1.2f - t)), up = 0.35f + 0.60f * t;
        const vec3 node = root + vec3(0, 0.45f * high * (0.15f + 0.85f * t), 0), way(std::cos(c), 0, std::sin(c));
        std::vector<vec3> path;
        const int pieces = simple ? 3 : 5;
        for (int k = 0; k <= pieces; ++k) {
            const float s = static_cast<float>(k) / static_cast<float>(pieces);
            path.push_back(node + length * (way * (s * (1.0f - 0.35f * up)) + vec3(0, 1.25f * up * s - 0.95f * s * s * (0.6f + 0.4f * up), 0)));
        }
        leaf(to, path, c, 0.050f * rng.in(0.8f, 1.1f), column(rng, MaizeBlades, 6), true, !simple);
    }
}

void lying(MeshData& to, Rng& rng, vec3 at, float length, float wide, float rises, int color)
{
    const float a = rng.in(0, 2 * kPi);
    const vec3 way = glm::normalize(vec3(std::cos(a), rises * rng.in(-1, 1), std::sin(a))), side = glm::normalize(vec3(-way.z, rng.in(-0.6f, 0.6f), way.x));
    MeshData m = ribbon({at - 0.5f * length * way, at + vec3(0, 0.08f * length, 0), at + 0.5f * length * way}, std::vector<vec3>(3, side), {wide, wide, 0.6f * wide}, 0, 0);
    const vec2 uv = swatch(color, rng.unit());
    for (Vertex& v : m.vertices) v.uv = uv;
    append(to, m);
}

// A square of a field around the origin; its rows run along X. gap: a wheel has gone along there, from z to z.
MeshData crop(Crop kind, float size, uint64_t seed, float density, vec2 gap)
{
    Rng rng(seed * 811 + 19);
    MeshData m;
    const float half = size / 2, wider = 1 / std::sqrt(density);
    const bool simple = density < 1;
    const auto in_rows = [&](float apart, float per_metre, float strays, const auto& plant) {
        for (float z = apart / 2 - half; z < half; z += apart) {
            if (z > gap.x && z < gap.y) continue;
            const int n = std::max(static_cast<int>(std::lround(size * per_metre * apart * density)), 1);
            for (int i = 0; i < n; ++i) plant(vec3(((static_cast<float>(i) + rng.unit()) / static_cast<float>(n) - 0.5f) * size, 0, z + rng.in(-strays, strays)));
        }
    };
    if (density < 0.1f && kind <= Crop::Wheat && kind >= Crop::Barley) {
        // So few stalks let the sun in between them. What a dense field hides is this: its inside, dark but not black, for it gives back as much light as all of the field.
        constexpr int kCells = 8;
        for (int j = 0; j <= kCells; ++j) for (int i = 0; i <= kCells; ++i) m.vertices.push_back({{size * (static_cast<float>(i) / kCells - 0.5f), 0.52f + 0.05f * noise2({static_cast<float>(i) * 0.7f, static_cast<float>(j) * 0.7f}, 0, 0, 908), size * (static_cast<float>(j) / kCells - 0.5f)}, {0, 1, 0}, deep_shade(kind == Crop::Wheat ? WheatEar : BarleyEar)});
        for (uint32_t j = 0; j < kCells; ++j) for (uint32_t i = 0; i < kCells; ++i) { const uint32_t a = j * (kCells + 1) + i, c = a + kCells + 1; m.indices.insert(m.indices.end(), {a, c, c + 1, a, c + 1, a + 1}); }
    }
    switch (kind) {
        case Crop::Wheat: in_rows(0.125f, 330, 0.022f, [&](vec3 at) { corn(m, rng, at, false, wider, simple); }); break;
        case Crop::Barley: in_rows(0.125f, 330, 0.022f, [&](vec3 at) { corn(m, rng, at, true, wider, simple); }); break;
        case Crop::Maize: in_rows(0.75f, simple ? 6.0f / density : 8.9f, 0.018f, [&](vec3 at) { maize(m, rng, at, simple); }); break;
        default: {                          // cut: stubs whose ends are straight, the first new blades, and what the rake has left
            const auto cells = [&](float per_metre, const auto& plant) {
                const int n = static_cast<int>(std::lround(size * std::sqrt(per_metre * density)));
                for (int i = 0; i < n * n; ++i) plant(size * vec3((static_cast<float>(i % n) + rng.unit()) / static_cast<float>(n) - 0.5f, 0, (static_cast<float>(i / n) + rng.unit()) / static_cast<float>(n) - 0.5f));
            };
            cells(kind == Crop::Mown ? 100.0f : 150.0f, [&](vec3 at) {
                for (int i = 0; i < 6; ++i) {
                    const float a = rng.in(0, 2 * kPi), high = rng.in(0.035f, 0.075f);
                    const vec3 root = at + vec3(rng.in(-0.02f, 0.02f), 0, rng.in(-0.02f, 0.02f)), top = root + vec3(std::cos(a) * 0.35f * high, high, std::sin(a) * 0.35f * high);
                    leaf(m, {root, top}, a, 0.0036f * wider, kind == Crop::Mown && i % 3 ? column(rng, GreenBlades, 3) : column(rng, StubBlades, 5), false, false);
                }
            });
            cells(kind == Crop::Mown ? 480.0f : 220.0f, [&](vec3 at) {              // where the hay is gone it has begun to grow again
                const float a = rng.in(0, 2 * kPi), high = rng.in(0.05f, 0.12f);
                leaf(m, bow(at, a, high, high * rng.in(0.2f, 0.9f), 0.15f, 2), a, 0.0040f * wider, column(rng, GreenBlades, 3), true, false);
            });
            cells(kind == Crop::Hay ? 170.0f : 22.0f, [&](vec3 at) { lying(m, rng, at + vec3(0, 0.006f, 0), rng.in(0.05f, 0.16f), 0.0026f * wider, 0.03f, rng.unit() < 0.6f ? HayPale : HayGreen); });
            break;
        }
    }
    return m;
}

// Hay that has been raked together: a metre of a long low heap, along X. Blades lie in all directions; those below hold the others up.
MeshData swath(float length, uint64_t seed, float density)
{
    Rng rng(seed * 613 + 7);
    MeshData m;
    const float wider = 1 / std::sqrt(density);
    for (int i = 0; i < static_cast<int>(950 * length * density); ++i) {
        const float across = (rng.unit() + rng.unit() - 1) * 0.78f, top = 0.26f * std::sqrt(std::max(1 - across * across / 0.62f, 0.0f)), lies = top * std::sqrt(rng.unit());
        const float u = rng.unit();
        lying(m, rng, {(rng.unit() - 0.5f) * length, std::max(lies, 0.02f), across}, rng.in(0.12f, 0.38f), rng.in(0.0022f, 0.0048f) * wider, 0.35f, u < 0.45f ? HayPale : u < 0.8f ? HayGreen : HayGrey);
    }
    return m;
}

}   // namespace

std::vector<Part> crop_square(Crop kind, float size, uint64_t seed, float density, int wheel)
{
    std::vector<Part> parts;
    // Far away corn mirrors nothing: the sheet inside of it would, and the whole field would be white against the sun.
    parts.push_back({density < 0.1f && (kind == Crop::Wheat || kind == Crop::Barley) ? "corn from afar" : "crops",
                     crop(kind, size, seed + 40 * static_cast<uint64_t>(wheel), density, wheel == 1 ? vec2(0.16f, 0.5f) : wheel == 2 ? vec2(-0.5f, -0.24f) : vec2(0))});
    return parts;
}

// book-begin: fields
void crops()
{
    ModelFile& f = file();
    Rng rng(26);
    // As in the meadow: squares of 1, 4 and 8 metres, for maize of 1.5, 4.5 and 9, so that each holds whole rows. A field's squares are laid along its rows.
    static constexpr float kDensity[] = {1, 0.30f, 0.075f}, kVerge = 1.7f;      // so much of the grass beside a road is left to it (road.cpp)
    std::map<std::tuple<int, int, int, int>, int> made;     // what, how fine, whether a wheel has gone there, which
    const auto mesh = [&](int what, int fine, int wheel, int which, const auto& make) {
        const auto [found, isnew] = made.try_emplace({what, fine, wheel, which});
        if (isnew) found->second = f.mesh("crop", {{"crops", make()}});
        return found->second;
    };
    const auto lay = [&](bool maize, bool turned_rows) {
        const float unit = maize ? 1.5f : 1.0f, sizes[] = {unit, maize ? 4.5f : 4.0f, maize ? 9.0f : 8.0f};
        const vec2 rows = turned_rows ? vec2(-kRowsRun.y, kRowsRun.x) : kRowsRun, over(-rows.y, rows.x);
        const float yaw = glm::degrees(std::atan2(-rows.y, rows.x));
        const auto fill = [&](const auto& again, int d, vec2 low) -> void {     // in metres along the rows and across them
            const float size = sizes[d];
            const vec2 in = low + size / 2, at = rows * in.x + over * in.y;
            const float reach = 0.71f * size;
            if (from_ways(at) - 1.6f * reach > kFieldsReach) return;
            const Acre acre = field_at(at);
            const bool ours = (acre.crop == Crop::Maize) == maize && acre.crosses == turned_rows && acre.crop != Crop::Meadow, inside = acre.edge > 1.2f + 1.1f * reach;
            const float away = from_ways(at);
            const int wants = away > 66 ? 2 : away > 30 ? 1 : 0;
            if (d > wants || (d > 0 && (!inside || !clear_of_houses(at, reach) || beside_roads(at) < kVerge + reach))) {
                const int n = static_cast<int>(std::lround(size / sizes[d - 1]));
                if (d > 0) for (int i = 0; i < n * n; ++i) again(again, d - 1, low + sizes[d - 1] * vec2(i % n, i / n));
                return;
            }
            if (!ours || acre.edge < 1.2f || inside_meadow(at) > -3 || wooded(at) > 0.05f || !clear_of_houses(at, 0.5f * size) || beside_roads(at) < kVerge + 0.5f * size || std::abs(beside_track(at).across) < 1.9f + 0.5f * size) return;
            const float lane = in.y - 18 * std::round(in.y / 18);          // see field_color
            const bool rows_of_corn = acre.crop == Crop::Wheat || acre.crop == Crop::Barley;
            const int wheel = d == 0 && rows_of_corn ? (std::abs(std::abs(lane) - 0.5f) < 0.1f ? 1 : std::abs(std::abs(lane) - 1.5f) < 0.1f ? 2 : 0) : 0, any = static_cast<int>(rng.next() % (d == 0 ? 3 : 2)), which = wheel ? 0 : any;
            const int number = grown_mesh(kFirstCrop + static_cast<int>(acre.crop) - static_cast<int>(Crop::Mown), d, which, wheel);
            const float half_turn = wheel ? (lane < 0 ? 180.0f : 0.0f) : 180.0f * static_cast<float>(rng.next() % 2);
            const float tall = rows_of_corn ? 0.96f + 0.12f * noise2(at / 14.0f, 0, 0, 215) : maize ? 1.0f + 0.35f * noise2(at / 19.0f, 0, 0, 216) : 1.0f;
            stand("crop", number, on_slope(at, size, yaw + half_turn, tall), rows_of_corn ? 0.5f : 0.3f);
        };
        const float most = sizes[2];
        const auto may_be = [](vec2 at) { return (at.x > -290 && at.x < 60 && at.y > -1050 && at.y < -190) || from_walked_roads(at) < 54; };       // where any of it can be, quickly asked
        for (float v = grows() ? 300.0f : -1300.0f; v < 300; v += most) for (float u = -900; u < 500; u += most) if (const vec2 at = rows * (u + most / 2) + over * (v + most / 2); may_be(at) && from_ways(at) < kFieldsReach + 1.2f * most) fill(fill, 2, {u, v});
        // Along ways where somebody walks a row of its own, that follows them: the farmer turns there, and no field ends in steps.
        const auto hem = [&](vec2 at, vec2 way) {
            const Acre acre = field_at(at);
            if ((acre.crop == Crop::Maize) != maize || acre.crosses != turned_rows || acre.crop == Crop::Meadow || acre.edge < 1.6f || inside_meadow(at) > -3 || wooded(at) > 0.05f || !clear_of_houses(at, 0.5f * unit) || std::abs(beside_track(at).across) < 1.9f + 0.45f * unit) return;
            const int which = static_cast<int>(rng.next() % 3);
            const int number = grown_mesh(kFirstCrop + static_cast<int>(acre.crop) - static_cast<int>(Crop::Mown), 0, which);
            stand("corn beside a way", number, on_slope(at, unit, glm::degrees(std::atan2(-way.y, way.x)) + 180.0f * static_cast<float>(rng.next() % 2), acre.crop == Crop::Wheat || acre.crop == Crop::Barley ? 0.96f + 0.12f * noise2(at / 14.0f, 0, 0, 215) : 1.0f), 0.4f);
        };
        beside_walked_roads(kVerge + 0.5f * unit, 0.96f * unit, hem);
        for (float along = 0; along < track_length(); along += 0.96f * unit) {
            vec2 way;
            const vec2 on = on_track(along, way);
            for (const float side : {-1.0f, 1.0f}) if (const vec2 at = on + vec2(-way.y, way.x) * (side * (1.95f + 0.5f * unit)); beside_roads(at, 9) > kVerge + 0.5f * unit) hem(at, way);
        }
        if (maize) return;
        // Rows of hay, a rake's breadth from one to the next.
        for (float v = kSwathsApart * std::floor(-1300 / kSwathsApart) + kSwathsApart / 2; v < 300; v += kSwathsApart) {
            for (float u = -900; u < 500; u += 1) {
                const vec2 at = rows * (u + 0.5f) + over * (v + 0.35f * noise2({u / 9, v}, 0, 0, 217));
                const float away = may_be(at) ? from_ways(at) : 1e9f;
                if (away > kFieldsReach) continue;
                const Acre acre = field_at(at);
                if (acre.crop != Crop::Hay || acre.crosses != turned_rows || acre.edge < 3.5f || inside_meadow(at) > -6 || !clear_of_houses(at, 1.5f) || beside_roads(at) < 3.2f || std::abs(beside_track(at).across) < 3.2f || wooded(at) > 0.05f) continue;
                const int d = away > 30 ? 1 : 0, which = static_cast<int>(rng.next() % 3);
                const int number = mesh(100, d, 0, which, [&] { return swath(1.08f, static_cast<uint64_t>(10 * d + which), kDensity[d]); });
                stand("swath", number, on_slope(at, 1, yaw + 180.0f * static_cast<float>(rng.next() % 2) + rng.in(-4, 4), rng.in(0.75f, 1.15f)), 0.1f);
            }
        }
    };
    for (const bool crosses : {false, true}) lay(false, crosses), lay(true, crosses);
}
// book-end: fields

}   // namespace land
