// The same land with a lake in its valley: make_land lake <dir>. Water has carved that valley, so it has a way out, to the west. There ice has left a moraine now, a wooded ridge across the valley, and
// behind it water stands up to 44 metres below our meadow: 6 km long, with the hamlet on a tongue of land in it. Where one comes down to the shore there is a bank of gravel.
// Without begin_lake there is no lake, and all of these do nothing.
#include "land.h"

#include "../paint.h"

#include "base/image_io.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>
#include <fstream>

namespace land {
namespace {

bool g_lake = false;
constexpr float kLevel = -44, kDeepest = -84;                                   // metres
constexpr vec2 kLow(-3080, -3300), kHigh(3440, 460);                            // the piece of land in which water stands: in the west it ends inside the moraine
constexpr vec2 kBank(-450, -372);                                               // where one comes to it
constexpr float kBankWide = 30, kBankOut = 60, kBankBack = 20;                  // of the shore that is finely made: to both sides, into the water, and up the land
constexpr float kFalls = 1 / 18.0f;                                             // how steep it is

// Waves lay gravel in low ridges along the shore, with hollows across it.
float of_the_bank(vec2 at)
{
    return kLevel - kFalls * (kBank.y - at.y) + 0.05f * std::sin(0.9f * at.x + 1.3f * std::sin(0.4f * at.y)) + 0.035f * std::sin(2.1f * at.x + 1.7f * at.y) + 0.12f * std::sin(0.21f * at.x + 0.5f) * std::cos(0.13f * at.y);
}
float square(float x) { return x * x; }
float on_bank(vec2 at)
{
    return ramp(kBankWide + 25, kBankWide, std::abs(at.x - kBank.x)) * ramp(kBankBack + 25, kBankBack, at.y - kBank.y) * ramp(kBankOut + 40, kBankOut, kBank.y - at.y);
}
// How far a place is from the middle of the moraine, as a share of half its width.
float across_moraine(vec2 at) { return (at.x + 3080 - 90 * std::sin(at.y / 420) - 40 * noise2(at / 240.0f, 0, 0, 902)) / 270; }
bool in_rect(vec2 at) { return glm::all(glm::greaterThan(at, kLow)) && glm::all(glm::lessThan(at, kHigh)); }

}   // namespace

void begin_lake() { g_lake = true; }

float with_lake(vec2 at, float height)
{
    if (!g_lake) return height;
    const float off = across_moraine(at), ridge = kLevel + 17 + 6 * noise2(at / 150.0f, 0, 0, 901) + 2 * noise2(at / 37.0f, 0, 0, 903) - 34 * off * off;
    // In the east the land itself is nearly high enough.
    const float sill = kLevel + 5 + 2 * noise2(at / 90.0f, 0, 0, 908) - 9 * square((at.x - kHigh.x) / 200);
    // The hamlet stands on a tongue of land a little higher than it was, or its lowest house would be in the water.
    const float dry = glm::mix(height, std::max(height, kLevel + 1.6f), ramp(330, 230, glm::distance(at, kHamlet)));
    return glm::mix(std::max({dry, ridge, sill}), of_the_bank(at), on_bank(at));
}
float on_moraine(vec2 at) { return g_lake && ground_height(at) < kLevel + 30 && ground_height(at) > kLevel + 2 ? ramp(1, 0.8f, std::abs(across_moraine(at))) : 0; }

// Whether the ground lies in the water, or so little above it that nothing grows there: on gravel nothing does.
bool under_water(vec2 at, float margin)
{
    if (!g_lake || !in_rect(at)) return false;
    const float uneven = 0.5f * noise2(at / 7.0f, 0, 0, 904);       // nothing finer, or single metres stay bare in the meadow
    return ground_height(at) < kLevel + margin + 0.2f * uneven || (on_bank(at) > 0.35f + 0.3f * uneven && at.y - kBank.y < 14 + 6 * uneven);
}
// The picture of the land from above: gravel along the shore, and further out mud, which one hardly sees.
vec3 lake_floor(vec2 at, vec3 color)
{
    if (!g_lake || !in_rect(at)) return color;
    const float above = ground_height(at) - kLevel + 0.4f * noise2(at / 11.0f, 0, 0, 906);
    return glm::mix(glm::mix(vec3(0.10f, 0.095f, 0.075f), vec3(0.23f, 0.215f, 0.185f), ramp(-4, -0.8f, above)) * (1 + 0.2f * noise2(at / 3.0f, 0, 0, 907)), color, ramp(0.3f, 0.7f, above));
}
void lake_lines(std::vector<float>& xs, std::vector<float>& zs)
{
    if (!g_lake) return;
    for (float x = kBank.x - 66; x <= kBank.x + 66; x += 4) xs.push_back(x);
    for (float z = kBank.y - 96; z <= kBank.y + 52; z += 4) zs.push_back(z);
    std::ranges::sort(xs), std::ranges::sort(zs);
}
// The ground is drawn a little lower where the finer bank lies on it, and not at all where so much water stands above it that nobody can see it.
float below_bank(vec2 at) { return g_lake && std::abs(at.x - kBank.x) < kBankWide - 1 && at.y < kBank.y + kBankBack - 1 && at.y > kBank.y - kBankOut + 1 ? 0.5f : 0.0f; }
bool too_deep(vec2 at) { return g_lake && in_rect(at) && ground_height(at) < kLevel - 14; }

namespace {

float bank_mesh_height(vec2 at)
{
    const float rim = std::min({kBankWide - std::abs(at.x - kBank.x), kBank.y + kBankBack - at.y, at.y - kBank.y + kBankOut});
    return ground_height(at) - 0.6f * ramp(0.6f, 0, rim);                       // its rim goes into the ground
}
MeshData bank_mesh()
{
    constexpr float kStep = 0.25f, kRepeats = 2.5f;
    const int wide = static_cast<int>(2 * kBankWide / kStep), deep = static_cast<int>((kBankBack + kBankOut) / kStep);
    MeshData m;
    for (int j = 0; j <= deep; ++j) {
        for (int i = 0; i <= wide; ++i) {
            const vec2 at(kBank.x - kBankWide + kStep * static_cast<float>(i), kBank.y - kBankOut + kStep * static_cast<float>(j)), e(0.1f, 0), f(0, 0.1f);
            const vec3 n = glm::normalize(vec3(ground_height(at - e) - ground_height(at + e), 0.2f, ground_height(at - f) - ground_height(at + f)));
            m.vertices.push_back({{at.x, bank_mesh_height(at), at.y}, n, at / kRepeats});
        }
    }
    for (int j = 0; j < deep; ++j) {
        for (int i = 0; i < wide; ++i) {
            const auto a = static_cast<uint32_t>(j * (wide + 1) + i), b = a + static_cast<uint32_t>(wide) + 1;
            m.indices.insert(m.indices.end(), {a, b, b + 1, a, b + 1, a + 1});
        }
    }
    return m;
}

// The water: level above, and closed, so that light knows where it is in it. In three pieces, since a piece is what is asked whether it can be in the picture: the lake itself, and its bay in the south.
MeshData piece_of_water(vec2 low, vec2 high)
{
    const vec3 a(low.x, kDeepest, low.y), b(high.x, kLevel, high.y);
    MeshData m;
    const auto side = [&](vec3 p, vec3 u, vec3 v) {
        const auto n = static_cast<uint32_t>(m.vertices.size());
        const vec3 up = glm::normalize(glm::cross(u, v));
        for (const vec3 q : {p, p + u, p + u + v, p + v}) m.vertices.push_back({q, up, {}});
        m.indices.insert(m.indices.end(), {n, n + 1, n + 2, n, n + 2, n + 3});
    };
    const vec3 x(b.x - a.x, 0, 0), y(0, b.y - a.y, 0), z(0, 0, b.z - a.z);
    side({a.x, b.y, a.z}, z, x), side(a, x, z), side(a, y, x), side({a.x, a.y, b.z}, x, y), side(a, z, y), side({b.x, a.y, a.z}, y, z);
    return m;
}

// A square metre of stones that the waves have sorted, as one thing: each by itself there would be a hundred thousand of them, and rays would go through all their boxes.
MeshData square_of_stones(uint64_t seed, int most, float smallest, float largest)
{
    static const std::vector<MeshData> shapes = [] {
        std::vector<MeshData> all;
        for (uint64_t k = 0; k < 64; ++k) all.push_back(river_stone(910 + k, k < 48 ? 1 : 2));       // the last ones, for large stones, are rounder
        return all;
    }();
    Rng rng(seed + 9300);
    MeshData m;
    std::vector<vec3> lie;                                      // x, z and radius
    for (int tries = 0; tries < 9 * most && static_cast<int>(lie.size()) < most; ++tries) {
        const float u = rng.unit(), size = smallest + (largest - smallest) * u * u * u;
        const vec3 at(rng.in(-0.5f, 0.5f), rng.in(-0.5f, 0.5f), 0.42f * size);
        if (std::ranges::any_of(lie, [&](vec3 o) { return glm::distance(vec2(o), vec2(at)) < o.z + at.z; })) continue;
        lie.push_back(at);
        const float a = rng.in(0, 2 * kPi);
        const size_t shape = size > 0.05f ? 48 + rng.next() % 16 : rng.next() % 48;
        append(m, moved(shapes[shape], frame({at.x, rng.in(0.08f, 0.2f) * size, at.y}, {std::cos(a), rng.in(-0.12f, 0.12f), std::sin(a)}, {rng.in(-0.12f, 0.12f), 1, 0}, size)));
    }
    return m;
}

void stones()
{
    file().porosity["shore stones"] = 0.9f;
    file().material({.name = "shore stones", .roughness = 0.72f, .base = "land_pebbles.jpg", .normal = "land_pebbles_n.jpg", .normal_scale = 0.5f});
    file().soft.insert("shore stones");                         // nobody stumbles over them
    struct Kind { int most; float smallest, largest; };
    constexpr Kind kKinds[] = {{420, 0.020f, 0.085f}, {150, 0.022f, 0.10f}, {38, 0.025f, 0.13f}};
    constexpr uint64_t kDifferent = 4;
    std::vector<int> meshes;
    for (size_t k = 0; k < std::size(kKinds); ++k) for (uint64_t i = 0; i < kDifferent; ++i) meshes.push_back(file().mesh("stones", {{"shore stones", square_of_stones(10 * k + i, kKinds[k].most, kKinds[k].smallest, kKinds[k].largest)}}));
    Rng rng(911);
    // Close together where the waves are at work, and thinner up the bank and out in the lake.
    for (float z = kBank.y - 41; z < kBank.y + 14; z += 1) {
        for (float x = kBank.x - kBankWide + 1.5f; x < kBank.x + kBankWide - 1; x += 1) {
            const vec2 at(x, z);
            const float out = kLevel - ground_height(at), waves = std::exp(-square((out - 0.03f) / 0.16f)) + 0.45f * noise2(at / 4.1f, 0, 0, 912) + 0.2f * noise2(at / 1.6f, 0, 0, 913);
            const size_t kind = waves > 0.62f ? 0 : waves > 0.18f ? 1 : 2;
            const auto which = static_cast<size_t>(rng.next() % kDifferent);
            const vec2 e(0.5f, 0), f(0, 0.5f);
            stand("stones", meshes[kind * kDifferent + which], {.at = {x, ground_height(at), z}, .turn = turned(90.0f * static_cast<float>(rng.next() % 4)),
                                                                .slope = {ground_height(at + e) - ground_height(at - e), ground_height(at + f) - ground_height(at - f)}});
        }
    }
    // Large ones, each for itself.
    std::vector<int> large;
    for (uint64_t k = 0; k < 6; ++k) large.push_back(file().mesh("large stone", {{"shore stones", river_stone(980 + k, 3)}}));
    for (int i = 0; i < 420; ++i) {
        const vec2 at(kBank.x + rng.in(-28, 28), kBank.y - rng.in(-13, 40));
        const float u = rng.unit(), size = 0.12f + 0.24f * u * u * u;
        const size_t kind = rng.next() % large.size();
        const float turns = rng.in(0, 360), tilts = rng.in(-0.2f, 0.2f);
        stand("large stone", large[kind], {.at = {at.x, ground_height(at) + rng.in(0.05f, 0.2f) * size, at.y}, .turn = turned(turns) * glm::angleAxis(tilts, vec3(1, 0, 0)), .scale = vec3(size)});
    }
}

}   // namespace

// After everything else: what stands in the water by now is taken away.
void lake()
{
    if (!g_lake) return;
    const size_t drowned = forget_places([](const Place& p) { return p.at.y < kLevel + 0.12f && in_rect({p.at.x, p.at.z}); });
    std::printf("the lake: %zu things would have stood in it\n", drowned);
    file().porosity["shore"] = 1;
    file().material({.name = "shore", .roughness = 0.93f, .base = "land_gravel.jpg", .normal = "land_gravel_n.jpg"});
    file().tangents["shore"] = [](const Vertex& v) { return glm::vec4(glm::normalize(vec3(1, 0, 0) - v.normal * v.normal.x), 1); };
    file().object("bank", {{"shore", bank_mesh()}});
    stones();
    // A clear lake below mountains: what a metre of it leaves of red, green and blue, as a hundredth root.
    file().material({.name = "lake", .color = glm::pow(vec3(0.742f, 0.918f, 0.851f), vec3(0.01f)), .roughness = 0, .clear = 1.333f});
    file().object("lake", {{"lake", piece_of_water(kLow, {kHigh.x, -300})}});
    file().object("bay", {{"lake", piece_of_water({kLow.x, -300}, {-1500, kHigh.y})}});
}

bool write_lake(const std::filesystem::path& dir)
{
    if (!g_lake) return true;
    // How deep it is: 0 to 12.75 m in steps of 5 cm, from above.
    constexpr int kWide = 2048, kDeep = 1024;
    std::vector<uint8_t> depths(static_cast<size_t>(kWide) * kDeep);
    const vec2 size = kHigh - kLow;
    for (int z = 0; z < kDeep; ++z) {
        for (int x = 0; x < kWide; ++x) {
            const vec2 at = kLow + (vec2(x, z) + 0.5f) / vec2(kWide, kDeep) * size;
            depths[static_cast<size_t>(z) * kWide + static_cast<size_t>(x)] = static_cast<uint8_t>(std::clamp((kLevel - (on_bank(at) > 0.5f ? ground_height(at) : mesh_height(at))) * 20.0f, 0.0f, 255.0f));
        }
    }
    // The shore that is finely made: how high the ground is, -0.51 to 0.1275 m, and which way it rises, both without what is smaller than a wave.
    constexpr int kEdge = 1024;
    const vec2 edge_low(kBank.x - kBankWide, kBank.y - 14), edge_size(2 * kBankWide, 20);
    std::vector<uint8_t> edge(static_cast<size_t>(kEdge) * kEdge * 4, 255);
    for (int z = 0; z < kEdge; ++z) {
        for (int x = 0; x < kEdge; ++x) {
            const vec2 at = edge_low + (vec2(x, z) + 0.5f) / static_cast<float>(kEdge) * edge_size, e(0.6f, 0), f(0, 0.6f);
            const vec2 up = glm::normalize(vec2(ground_height(at + e) - ground_height(at - e), ground_height(at + f) - ground_height(at - f)) + vec2(0, 1e-4f));
            uint8_t* const to = &edge[(static_cast<size_t>(z) * kEdge + static_cast<size_t>(x)) * 4];
            const auto byte = [](float v) { return static_cast<uint8_t>(std::clamp(v * 255 + 0.5f, 0.0f, 255.0f)); };
            to[0] = byte((ground_height(at) - kLevel + 0.51f) / 0.6375f), to[1] = byte(0.5f + 0.5f * up.x), to[2] = byte(0.5f + 0.5f * up.y);
        }
    }
    if (!write_png(dir / "shore.png", kEdge, kEdge, edge.data())) return false;
    std::vector<uint8_t> rgba(depths.size() * 4, 255);
    for (size_t i = 0; i < depths.size(); ++i) rgba[4 * i] = rgba[4 * i + 1] = rgba[4 * i + 2] = depths[i];
    if (!write_png(dir / "depths.png", kWide, kDeep, rgba.data())) return false;
    std::ofstream(dir / "water.txt", std::ios::binary) << std::format("# The lake (src/base/water.h). Written by make_land.\npool {:g} {:g} {:g} {:g} {:g} {:g}\nwind 4 330 400\nbody 0.004 0.020 0.017\ndepths {:g} {:g} {:g} {:g}\nedge {:g} {:g} {:g} {:g}\n",
                                                                     kLow.x, kLow.y, kHigh.x, kHigh.y, kLevel, kDeepest, kLow.x, kLow.y, size.x, size.y, edge_low.x, edge_low.y, edge_size.x, edge_size.y);
    struct Pose { const char* name; vec2 at; float eye, yaw, pitch; const char* what; };
    static constexpr Pose poses[] = {{"shore", {-450, -369}, 1.7f, 0, -7, "at the water, looking across it"}, {"feet", {-450, -369}, 1.7f, 20, -32, "the ground through the water"},
                                     {"west", {-450, -369}, 1.7f, 62, -4, "along the lake, to where the sun sets"}, {"above", {-455, -235}, 4, 0, -5, "from the slope behind the shore"},
                                     {"low", {-446, -372.5f}, 0.5f, 35, -4, "close above the water"}};
    std::string text = "# name | camera, for vkplay --model land.gltf --camera ...\n";
    for (const Pose& p : poses) text += std::format("{} | {:.2f},{:.2f},{:.2f},{:g},{:g} | {}\n", p.name, p.at.x, std::max(ground_height(p.at), kLevel) + p.eye, p.at.y, p.yaw, p.pitch, p.what);
    std::ofstream(dir / "poses.txt", std::ios::binary) << text;
    // Along the water, 1.2 m a second.
    std::string walk = "# Along the shore. seconds x y z yaw pitch\n";
    for (int i = 0; i <= 20; ++i) {
        const float along = -22 + 2.2f * static_cast<float>(i), seconds = 2.2f / 1.2f * static_cast<float>(i);
        const vec2 at(kBank.x + along, kBank.y + 2.6f + 0.8f * std::sin(0.3f * along));
        walk += std::format("{:.2f} {:.2f} {:.2f} {:.2f} {:.1f} {:.1f}\n", seconds, at.x, ground_height(at) + 1.65f, at.y, -40 + 95 * ramp(0, 20, static_cast<float>(i)), -9 + 4 * std::sin(0.5f * seconds / 2));
    }
    std::ofstream(dir / "walk.txt", std::ios::binary) << walk;
    return std::filesystem::exists(dir / "walk.txt");
}

}   // namespace land
