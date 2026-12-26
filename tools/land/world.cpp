// The same land with places for a town: make_land world <dir>. Quarters of the town (tools/town) stand on it as models of their own, and world.txt
// says where (base/world_file.h). Here only the ground is prepared: flat where a quarter stands, nothing grows there, and a road leads from its
// southern street to the one that goes through the hamlet.
#include "outskirts.h"

#include "base/platform.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <fstream>

namespace land {

namespace {

// What a quarter covers, counted from its own middle, and where its southern street ends (tools/town/town.h). Its ground lies 3 to 12 cm below its
// streets, so ours has to lie a little deeper.
constexpr vec2 kQuarterLow(-139, -291), kQuarterHigh(183, 37), kWayOut(38.5f, 36);
constexpr float kBelow = 0.20f, kLevel = 13, kSlopes = 70;           // so far around it the land stays level, for the rim; metres in which it then gets back to where it was
// Its ground is a plate with straight edges: concrete 3 cm below the streets, and beyond that something dark for afar, 12 cm below.
constexpr vec2 kPlateLow(-138, -290), kPlateHigh(182, 36), kConcreteLow(-64, -214), kConcreteHigh(108, 36);
constexpr float kConcrete = -0.03f, kPlate = -0.12f, kRoadWide = 5.0f;

std::vector<Site> g_sites;

struct Flat { vec2 low, high; float height; };
std::vector<Flat> g_flats;

float outside(const Flat& f, vec2 at) { return glm::length(glm::max(glm::max(f.low - at, at - f.high), vec2(0))); }

}   // namespace

void begin_world()
{
    // The first one is the home: 180 m of road from the hamlet, and the track to the meadow begins there. The second lies beside it, the third a kilometre to the west.
    g_sites = {{{60, -996}, {{98.5f, -960}, {98.5f, -925}, {95, -870}, {96, -815}, {100, -783}}},
               {{430, -1290}, {{468.5f, -1254}, {468, -1200}, {460, -1100}, {462, -960}, {466, -837}}},
               {{-950, -1230}, {{-911.5f, -1194}, {-911, -1150}, {-906, -1060}, {-902, -968}}}};
    for (Site& s : g_sites) {
        s.road = smooth(s.road);
        s.road.insert(s.road.begin(), s.road.front() - vec2(0, 0.25f));         // a little under the end of the street
        road(s.road, kRoadWide, true);                  // people walk where they like: the fields beside the second and third take about 38 MiB
        Flat f = {s.middle + kQuarterLow, s.middle + kQuarterHigh, 0};
        for (int i = 0; i < 49; ++i) f.height += ground_height(glm::mix(f.low, f.high, vec2(i % 7, i / 7) / 6.0f)) / 49;      // as it was: g_flats does not know this one yet
        g_flats.push_back(f);
    }
}

float with_sites(vec2 at, float height)
{
    for (const Flat& f : g_flats) {
        const float s = 1 - std::clamp((outside(f, at) - kLevel) / kSlopes, 0.0f, 1.0f);
        height = glm::mix(height, f.height - kBelow, s * s * (3 - 2 * s));
    }
    return height;
}

float from_sites(vec2 at)
{
    float best = 1e9f;
    for (const Flat& f : g_flats) best = std::min(best, outside(f, at));
    return best;
}

void site_lines(std::vector<float>& xs, std::vector<float>& zs)
{
    const auto add = [](std::vector<float>& lines, float low, float high, float apart) {
        for (float x = low; x <= high; x += apart) if (std::ranges::none_of(lines, [&](float l) { return std::abs(l - x) < 0.4f * apart; })) lines.push_back(x);
        std::ranges::sort(lines);
    };
    for (const Flat& f : g_flats) {
        // Two lines close to each edge, or a slope would begin somewhere under the houses; the slopes themselves in eight steps.
        for (const float s : {-1.0f, 1.0f}) {
            const vec2 edge = s < 0 ? f.low : f.high;
            for (int i = 0; i <= 8; ++i) add(xs, edge.x + s * kSlopes * static_cast<float>(i) / 8, edge.x + s * kSlopes * static_cast<float>(i) / 8, 4), add(zs, edge.y + s * kSlopes * static_cast<float>(i) / 8, edge.y + s * kSlopes * static_cast<float>(i) / 8, 4);
        }
    }
    for (const Site& s : g_sites) {
        const vec2 a = s.road.front(), b = s.road.back();
        add(xs, std::min(a.x, b.x) - 12, std::max(a.x, b.x) + 12, 4);
        add(zs, a.y, b.y + 8, 8);
    }
}

namespace {

float ramp(float from, float to, float x)
{
    const float s = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return s * s * (3 - 2 * s);
}

// book-begin: joint
// The road begins as high as the street ends and as flat as that is, and within 14 metres it has its crown and lies on the land.
constexpr float kCrown = 0.105f;                        // the middle of a road above the ground (road.cpp)
float above_street(float street, float above) { return street - 0.006f + 0.12f * (above - kCrown); }
}   // namespace

float road_on_land(vec2 at, float above)
{
    const float on_land = mesh_height(at) + above;
    for (size_t i = 0; i < g_sites.size(); ++i) {
        const float away = glm::distance(at, g_sites[i].road.front());
        if (away < 14) return glm::mix(above_street(g_flats[i].height, above), on_land, ramp(1, 14, away));
    }
    return on_land;
}

namespace {

// Gravel around a quarter, from 4 metres inside its plate to 10 outside. It is an uneven sheet that comes out of the concrete on the one side and goes down into the
// meadow on the other. Where exactly it does so its bumps decide, so both borders are frayed although nobody has drawn them. `at` counts from the quarter's middle.  In metres above the street.
float rim_height(const Site& s, float street, vec2 at)
{
    const vec2 off = glm::max(glm::max(kPlateLow - at, at - kPlateHigh), vec2(0)), in = glm::min(at - kPlateLow, kPlateHigh - at);
    const float out = std::max(off.x, off.y) > 0 ? glm::length(off) : -std::min(in.x, in.y);
    const vec2 to_concrete = glm::max(glm::max(kConcreteLow - at, at - kConcreteHigh), vec2(0));
    const float plate = glm::mix(kConcrete, kPlate, ramp(0, 3, std::max(to_concrete.x, out > 0 && at.y > kPlateHigh.y ? 0.0f : to_concrete.y)));
    const float bumps = 0.050f * noise2(at / 3.1f, 0, 0, 230) + 0.022f * noise2(at / 0.9f, 0, 0, 231) + 0.010f * noise2(at / 0.33f, 0, 0, 232) + 0.16f * ramp(0.5f, 4, out) * noise2(at / 8.0f, 0, 0, 239);
    float h = plate + bumps + (out < 0 ? glm::mix(0.022f, -0.085f, std::min(-out / 4, 1.0f)) : 0.022f - 0.36f * std::pow(out / 10, 1.15f));
    // Under the street and the road.
    const vec2 land = s.middle + at;
    float across = 1e9f;
    for (size_t i = 0; i + 1 < s.road.size(); ++i) {
        const vec2 way = s.road[i + 1] - s.road[i], from = land - s.road[i];
        across = std::min(across, glm::length(from - way * std::clamp(glm::dot(from, way) / std::max(glm::dot(way, way), 1e-6f), 0.0f, 1.0f)));
    }
    if (out < 0.5f) across = std::min(across, std::abs(land.x - s.road.front().x));
    // Beside the road it comes up to its rim, so that there is no ditch between two kinds of gravel.
    if (out > -0.5f && across < 5) h = std::max(h, road_on_land(land, 0) - street - 0.014f - 0.055f * std::max(across - 2.8f, 0.0f) + 0.3f * bumps * ramp(2.8f, 4, across));
    return h - 0.12f * ramp(2.75f, 2.3f, across);
}

// book-end: joint

}   // namespace

const std::vector<Site>& sites() { return g_sites; }
float street_height(size_t site) { return g_flats[site].height; }

float floor_height(vec2 at)
{
    for (size_t i = 0; i < g_sites.size(); ++i) {
        const vec2 q = at - g_sites[i].middle, off = glm::max(kPlateLow - q, q - kPlateHigh);
        const float out = std::max(off.x, off.y);
        if (out > 10) continue;
        const bool concrete = q.x > kConcreteLow.x && q.x < kConcreteHigh.x && q.y > kConcreteLow.y;
        const float plate = out > 0 ? mesh_height(at) : g_flats[i].height + (concrete ? kConcrete : kPlate);
        return out > -4 ? std::max(plate, g_flats[i].height + rim_height(g_sites[i], g_flats[i].height, q)) : plate;
    }
    return mesh_height(at);
}

namespace {

// fine: where people arrive its points are 25 cm apart, or one would see straight sides and corners in its border.
MeshData rim(const Site& s, float street, bool fine)
{
    MeshData m;
    constexpr float kIn = 4, kOut = 10;
    const auto lines = [&](float low, float high, float from, float to) {
        std::vector<float> l;
        for (float x = low; x <= high + 0.01f; x += fine && x >= from && x < to ? 0.25f : fine && x >= from - 26 && x < to + 45 ? 0.5f : 1.0f) l.push_back(x);
        return l;
    };
    const std::vector<float> xs = lines(kPlateLow.x - kOut, kPlateHigh.x + kOut, kWayOut.x - 20.5f, kWayOut.x + 20.5f), zs = lines(kPlateLow.y - kOut, kPlateHigh.y + kOut, kPlateHigh.y - 5, kPlateHigh.y + kOut);
    std::vector<uint32_t> number(xs.size() * zs.size(), UINT32_MAX);
    const auto corner = [&](size_t i, size_t j) {
        uint32_t& n = number[j * xs.size() + i];
        if (n != UINT32_MAX) return n;
        const vec2 at(xs[i], zs[j]);
        n = static_cast<uint32_t>(m.vertices.size());
        m.vertices.push_back({{s.middle.x + at.x, street + rim_height(s, street, at), s.middle.y + at.y}, {}, at / 3.0f});
        return n;
    };
    for (size_t j = 0; j + 1 < zs.size(); ++j) {
        for (size_t i = 0; i + 1 < xs.size(); ++i) {
            const vec2 at = vec2(xs[i] + xs[i + 1], zs[j] + zs[j + 1]) / 2.0f, in = glm::min(at - kPlateLow, kPlateHigh - at);
            if (std::min(in.x, in.y) > kIn) continue;            // the quarter itself
            const uint32_t a = corner(i, j), b = corner(i + 1, j), c = corner(i + 1, j + 1), d = corner(i, j + 1);
            m.indices.insert(m.indices.end(), {a, d, c, a, c, b});
        }
    }
    set_normals(m, 80);
    return m;
}

}   // namespace

void site_rims()
{
    if (g_sites.empty()) return;
    file().porosity["gravel"] = 0.9f;
    file().material({.name = "gravel", .roughness = 0.93f, .base = "land_gravel.jpg", .normal = "land_gravel_n.jpg", .sheltered = true});
    for (size_t i = 0; i < g_sites.size(); ++i) file().object("rim of the town", {{"gravel", rim(g_sites[i], g_flats[i].height, i == 0)}});

    // What grows in gravel, where one comes by: little on the bare stones, more the nearer to the meadow.
    const Site& s = g_sites.front();
    const float street = g_flats.front().height;
    Rng rng(233);
    for (int i = 0; i < 15000; ++i) {
        const vec2 at(rng.in(-30, 106), rng.in(31, 48)), land = s.middle + at;
        const float out = at.y - kPlateHigh.y, near_way = ramp(75, 20, std::abs(at.x - kWayOut.x)), patches = 0.55f + 1.1f * noise2(at / 2.4f, 0, 0, 234);
        const float side = out < 0.5f ? std::abs(at.x - kWayOut.x) - kRoadWide / 2 : beside_roads(land, 5);
        if (side < 0.35f || rng.unit() > near_way * patches * ramp(-6, 7, out)) continue;
        const float h = std::max(street + rim_height(s, street, at), out > 0 ? mesh_height(land) : street + kConcrete), u = rng.unit(), wild = ramp(1, 8, out);
        const Clump kind = u < 0.30f * wild ? Clump::Tall : u < 0.55f ? Clump::Rye : u < 0.75f ? Clump::Turf : u < 0.87f ? Clump::Plantain : u < 0.95f ? Clump::Dandelion : Clump::Clover;
        stand("clump", clump_mesh(kind, rng.next()), {.at = {land.x, h - 0.008f, land.y}, .turn = turned(rng.in(0, 360)), .scale = vec3(rng.in(0.5f, 0.8f) + 0.35f * wild)}, 0.3f);
    }
}

// The line at which crops and grass end beside a quarter: frayed, and never closer than `margin`.
bool clear_of_sites(vec2 at, float margin)
{
    const float site = from_sites(at);
    if (site > 40) return true;
    const float slow = noise2(at / 4.3f, 0, 0, 235), quick = noise2(at / 1.1f, 0, 0, 236);
    return site > margin + 4.5f + 2.0f * slow + 1.0f * quick;
}

namespace {

// A flight along these points (base/camera_path.h), at one pace in metres a second, looking where it goes. rest: so many seconds it stands at its beginning.
bool write_way(const std::filesystem::path& file, const char* what, const std::vector<vec3>& way, float pace, float eye, float pitch, float rest = 0)
{
    std::string text = std::format("# {} seconds x y z yaw pitch\n", what);
    float seconds = 0;
    vec3 last = way.front();
    for (size_t i = 0; i < way.size(); ++i) {
        const float step = glm::distance(way[i], last);
        if (i > 0 && step < 0.25f * pace) continue;            // a quarter of a second at least, or the camera trembles
        seconds += step / pace;
        last = way[i];
        const size_t ahead = std::min(i + 2, way.size() - 1);
        const vec3 to = ahead > i ? way[ahead] - way[i] : way[i] - way[i - 1];
        const auto line = [&] { text += std::format("{:.2f} {:.2f} {:.2f} {:.2f} {:.1f} {:g}\n", seconds, way[i].x, way[i].y + eye, way[i].z, glm::degrees(std::atan2(-to.x, -to.z)), pitch); };
        line();
        if (i == 0 && rest > 0) seconds += rest, line();
    }
    std::ofstream out(file, std::ios::binary);
    out << text;
    return out.good();
}

}   // namespace

// world.txt: the quarters at their places, the first in the middle of the world. Beside it ways through all of it.
bool write_world(const std::filesystem::path& dir)
{
    const Flat& home = g_flats.front();
    const vec2 middle = g_sites.front().middle;
    const auto from_home = [&](vec2 at) { return at - middle; };
    for (const char* which : {"world.txt", "world_person.txt"}) {
        std::string text = "# A world out of several files (base/world_file.h). Written by make_land world; the quarters come from make_town --world.\n# place <file> x y z [yaw]\n";
        text += std::format("place {} 0 0 0\n", std::string(which) == "world.txt" ? "town_1.gltf" : "town_1_person.gltf");
        const vec2 land = from_home({0, 0});
        text += std::format("place land.gltf {:g} {:.3f} {:g}\n", land.x, -home.height, land.y);
        for (size_t i = 1; i < g_sites.size(); ++i) {
            const vec2 at = from_home(g_sites[i].middle);
            text += std::format("place town_{}.gltf {:g} {:.3f} {:g}\n", i + 1, at.x, g_flats[i].height - home.height, at.y);
        }
        std::ofstream(dir / which, std::ios::binary) << text;
    }

    // Ways through it, for people who want to see it and for tools/measure/world.py. All in the coordinates of the first quarter.
    const auto on_land = [&](vec2 at, float up) { const vec2 p = from_home(at); return vec3(p.x, mesh_height(at) + up - home.height, p.y); };
    // The walk begins 15 metres before the end of the southern street: there the first look has street, road, fields, the hamlet and the hills in it.
    std::vector<vec3> walk = {{39.4f, 0, 21}, {39.6f, 0, 30}};
    for (const vec2 p : g_sites.front().road) walk.push_back(on_land(p + vec2(1.2f, 0), 0.10f));
    for (float along = track_length() - 3; along > beside_track({5, 84}).along; along -= 6) {
        vec2 to;
        walk.push_back(on_land(on_track(along, to), 0.05f));
    }
    // Out of the third quarter, along the valley and into the second.
    std::vector<vec3> drive;
    const std::vector<vec2>& in = g_sites[2].road;
    const std::vector<vec2>& out = g_sites[1].road;
    for (const vec2 p : in) drive.push_back(on_land(p, 0.12f));
    for (const vec2 p : valley_road()) if (p.x > in.back().x + 5 && p.x < out.back().x - 5) drive.push_back(on_land(p, 0.12f));
    for (size_t i = out.size(); i-- > 0;) drive.push_back(on_land(out[i], 0.12f));
    // Over all of them, up over the meadow and back.
    std::vector<vec3> flight;
    for (const vec2 p : smooth({{-1300, -1300}, {-950, -1300}, {-400, -1150}, {60, -1080}, {430, -1380}, {620, -1100}, {420, -500}, {60, 40}, {-60, -60}, {-60, -500}, {90, -900}, {70, -1290}})) flight.push_back(on_land(p, 32));
    if (!write_way(dir / "walk.txt", "Out of the southern street, down to the hamlet and up into the meadow.", walk, 2, 1.62f, 1, 2) ||
        !write_way(dir / "drive.txt", "By car, 108 km/h: out of one quarter, along the valley and into another.", drive, 30, 1.25f, 0) ||
        !write_way(dir / "flight.txt", "Low over everything, 360 km/h.", flight, 100, 0, -12)) {
        return false;
    }
    for (size_t i = 0; i < g_flats.size(); ++i) {
        float low = 1e9f, high = -1e9f;             // of the land before it was made flat
        for (int k = 0; k < 400; ++k) {
            const vec2 at = glm::mix(g_flats[i].low, g_flats[i].high, vec2(k % 20, k / 20) / 19.0f);
            const float h = carved_height(kPlace + at) - carved_height(kPlace);
            low = std::min(low, h), high = std::max(high, h);
        }
        std::printf("quarter %zu stands at %.0f, %.0f, %.1f m high, where the land went from %.1f to %.1f\n", i + 1, g_sites[i].middle.x, g_sites[i].middle.y, g_flats[i].height, low, high);
    }
    return true;
}

}   // namespace land
