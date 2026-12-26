// Wet surfaces (shaders/wet.slang) without a GPU: how much darker water makes
// things, against Fresnel's equations; where it is wet; drops and stones that
// look the same from near and far and stick to what moves.
#include "base/model.h"
#include "base/rain.h"
#include "base/tests/cpu_shader.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <random>
#include <string>

extern "C" void cs_wet(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

int g_failures = 0;
void expect(bool ok, const std::string& what)
{
    std::printf("%s %s\n", ok ? "  ok" : "FAIL", what.c_str());
    if (!ok) ++g_failures;
}
std::string text(const char* format, auto... values)
{
    char line[256];
    std::snprintf(line, sizeof(line), format, values...);
    return line;
}

// As in wet_probe.slang.
struct Asked {
    glm::vec3 position = {};
    float kind = 0;                 // 0: a thing that stands still, 1: one that moves, 2: one that bends, 3: as a path sees it after a bounce
    glm::vec3 facing = {0, 1, 0};
    float footprint = 0;
    glm::vec3 color = glm::vec3(0.2f);
    float metallic = 0;
    float roughness = 0.5f, porosity = 1, grain = 0, around = 0.5f;
    glm::vec4 uv_density = {};
    glm::vec4 tangent = {1, 0, 0, 0}, bitangent = {0, 0, 1, 0};        // tangent.w: 1 if it has no skin that mirrors
};
struct Answer {
    glm::vec3 color;
    float metallic;
    glm::vec3 normal;
    float roughness;
    glm::vec4 bare;                 // x: 1 if it has none now
};
static_assert(sizeof(Asked) == 112 && sizeof(Answer) == 48);

std::vector<Answer> ask(const RainData& rain, std::vector<Asked> asked, const GpuInstance& instance = {})
{
    const uint32_t rows = static_cast<uint32_t>((asked.size() + 1023) / 1024);
    asked.resize(size_t{(rows + 7) / 8 * 8} * 1024);
    std::vector<Answer> answers(asked.size());
    const struct {
        const RainData* rain;
        const Asked* asked;
        Answer* answers;
        const GpuInstance* instance;
    } push = {&rain, asked.data(), answers.data(), &instance};
    const void* globals = &push;
    cpu_dispatch(cs_wet, {1024, rows}, [&](const auto& go) { go(&globals); });
    return answers;
}

// Ground at height 0 from -10 to 10 m, a roof 3 m high over x > 2 and one 1 m high over x < -4.
RainMap yard()
{
    ModelData data;
    const auto add = [&](glm::vec3 corner, glm::vec3 a, glm::vec3 b) {
        const uint32_t first = static_cast<uint32_t>(data.vertices.size()), index = static_cast<uint32_t>(data.indices.size());
        for (const glm::vec3 p : {corner, corner + a, corner + a + b, corner + b}) data.vertices.push_back({.position = p});
        data.indices.insert(data.indices.end(), {0, 1, 2, 0, 2, 3});
        data.primitives.push_back({index, 6, first, 4, 0});
        data.instances.push_back({static_cast<uint32_t>(data.primitives.size() - 1)});
    };
    data.materials.push_back({});
    add({-10, 0, -10}, {20, 0, 0}, {0, 0, 20});
    add({2, 3, -10}, {8, 0, 0}, {0, 0, 20});
    add({-10, 1, -10}, {6, 0, 0}, {0, 0, 20});
    return rain_map_build(data);
}
RainData wet(const RainMap& map, uint32_t mistake = 0, float how = 1) { return rain_data(map, reinterpret_cast<VkDeviceAddress>(map.squares.data()), 0, 0, mistake, how); }

// Light that water sends back down: one minus the share of diffuse light from
// inside that gets out, over all directions beyond which nothing does.
double sent_back(double n)
{
    double out = 0;
    constexpr int kSteps = 100000;
    for (int i = 0; i < kSteps; ++i) {
        const double inside = (i + 0.5) / kSteps, sine2 = n * n * (1 - inside * inside);
        if (sine2 >= 1) continue;
        const double outside = std::sqrt(1 - sine2);
        const double s = (n * inside - outside) / (n * inside + outside), p = (inside - n * outside) / (inside + n * outside);
        out += 2 * inside * (1 - (s * s + p * p) / 2) / kSteps;
    }
    return 1 - out;
}

double worst_darkness(const RainMap& map, uint32_t mistake)
{
    const double back = sent_back(1.33);
    double worst = 0;
    for (const double a : {0.02, 0.05, 0.2, 0.5, 0.9, 1.0}) {
        for (const bool soaks : {true, false}) {
            const Asked one = {.color = glm::vec3(a), .roughness = 0.6f, .porosity = soaks ? 1.0f : 0.0f, .grain = 0.008f};
            // Bounce by bounce instead of the series' sum.
            double light = 0, still = 1;
            for (int i = 0; i < 200; ++i) light += still * a * (1 - back), still *= a * back;
            worst = std::max(worst, std::abs(ask(wet(map, mistake), {one})[0].color.r - (soaks ? light : a)));
        }
    }
    const Asked metal = {.color = glm::vec3(0.6f), .metallic = 1};
    return std::max(worst, std::abs(ask(wet(map, mistake), {metal})[0].color.r - 0.6));
}

double d_ggx(double cosine, double roughness)
{
    const double a2 = std::pow(roughness, 4), x = cosine * cosine * (a2 - 1) + 1;
    return a2 / (3.14159265 * x * x);
}

struct Looks {
    double near_by = 0, far_away = 0;                   // brightness of a highlight
    double covered = 0, too_fine = 0;                   // share of the surface under drops, close by and from afar
};
// `grain`: stones on porous ground instead of drops on paint.
Looks looks(const RainMap& map, glm::vec3 facing, float grain, uint32_t mistake = 0)
{
    std::mt19937 random(7);
    std::uniform_real_distribution<float> any(-1, 1);
    std::vector<Asked> close, distant;
    const glm::vec3 a = glm::normalize(glm::cross(facing, glm::vec3(0.3f, 0.2f, 0.9f))), b = glm::cross(facing, a);
    for (int i = 0; i < 100000; ++i) {
        Asked one = {.position = glm::vec3(-1, 3, 0) + 2.0f * any(random) * a + 0.9f * any(random) * b, .facing = facing, .roughness = 0.45f, .porosity = grain > 0 ? 1.0f : 0.0f, .grain = grain};
        close.push_back(one);
        one.footprint = 1;
        distant.push_back(one);
    }
    Looks out;
    const auto mean = [&](const std::vector<Asked>& asked, double& light, double& covered) {
        const std::vector<Answer> got = ask(wet(map, mistake), asked);
        for (size_t i = 0; i < asked.size(); ++i) {
            const double cosine = glm::dot(got[i].normal, facing);
            light += d_ggx(cosine, got[i].roughness) / double(asked.size());
            covered += (cosine < 0.99999 ? 1.0 : 0.0) / double(asked.size());
        }
    };
    mean(close, out.near_by, out.covered);
    mean(distant, out.far_away, out.too_fine);
    return out;
}

// Drops on something smooth: the longest way across one, in metres, and the share they cover.
struct Beads {
    float longest = 0;
    double covered = 0;
};
Beads beads_on(const RainMap& map, float grain, uint32_t mistake = 0)
{
    constexpr int kRows = 60, kAlong = 4000;
    constexpr float kStep = 0.00025f;
    std::vector<Asked> asked;
    for (int row = 0; row < kRows; ++row) for (int i = 0; i < kAlong; ++i) asked.push_back({.position = {-0.5f + kStep * static_cast<float>(i), 0, -0.9f + 0.0307f * static_cast<float>(row)}, .roughness = 0.45f, .porosity = 0, .grain = grain});
    const std::vector<Answer> got = ask(wet(map, mistake), asked);
    Beads out;
    for (int row = 0; row < kRows; ++row) {
        glm::vec3 before(0);
        for (int i = 0, run = 0; i < kAlong; ++i) {
            const glm::vec3 n = got[static_cast<size_t>(row * kAlong + i)].normal;
            const bool on = n.y < 0.99999f;
            // The slope changes evenly across a drop, and jumps where the next one begins.
            run = on ? (run > 0 && glm::distance(n, before) < 0.4f ? run + 1 : 1) : 0;
            before = n, out.longest = std::max(out.longest, kStep * static_cast<float>(run)), out.covered += (on ? 1.0 : 0.0) / (kRows * kAlong);
        }
    }
    return out;
}

// Of the stones that stick out of wet asphalt: the share of them that is flat,
// asked at two places a tenth of a millimetre apart, and the mean slope there.
struct Tops {
    double flat = 0, slope = 0;
};
Tops stone_tops(const RainMap& map, uint32_t mistake = 0)
{
    std::mt19937 random(11);
    std::uniform_real_distribution<float> any(-1, 1);
    std::vector<Asked> pairs;
    for (int i = 0; i < 50000; ++i) {
        const float x = any(random), z = 5 * any(random);
        for (const float step : {0.0f, 1e-4f}) pairs.push_back({.position = {x + step, 0, z}, .roughness = 0.9f, .grain = 0.008f});
    }
    const std::vector<Answer> got = ask(wet(map, mistake), pairs);
    double stones = 0;
    Tops out;
    for (size_t i = 0; i < pairs.size(); i += 2) {
        const glm::dvec3 a = got[i].normal, b = got[i + 1].normal;
        if (a.y > 0.99999 || b.y > 0.99999) continue;               // between the stones
        ++stones;
        if (glm::length(a - b) > 1e-5) continue;
        ++out.flat;
        out.slope += std::sqrt(1 - a.y * a.y) / a.y;
    }
    out.slope /= std::max(out.flat, 1.0);
    out.flat /= stones;
    return out;
}

// How wet things are below lids of all kinds, against what the CPU makes of the
// same squares. Returns the largest difference after a bounce, and how wet the
// wettest place indoors is when looked at closely, where noise shifts all borders.
struct Lids {
    double after_a_bounce = 0, indoors = 0;
};
constexpr double kSoaked = 0.2 - 0.2 * 0.5281 / (1 - 0.4719 * 0.2);     // how much darker stones of colour 0.2 get
Lids below_lids(bool ignored)
{
    std::mt19937 random(3);
    RainMap map = {.corner = {-5, -5}, .per_metre = 10, .size = {100, 100}};
    std::vector<Asked> bounced, close;
    std::vector<double> right;
    for (uint32_t i = 0; i < 10000; ++i) {
        const float any = static_cast<float>(random() % 1000) / 1000.0f;
        const RainSquare square = {.height = 3 + 6 * any, .shelter = static_cast<uint16_t>(random() % 40000), .lid = static_cast<uint8_t>(random() % 256)};
        const glm::vec3 at(-4.95f + 0.1f * static_cast<float>(i % 100), 3.0f * static_cast<float>(random() % 1000) / 1000.0f - 0.1f, -4.95f + 0.1f * static_cast<float>(i / 100));
        right.push_back(rain_blown_in(square, at.y));
        bounced.push_back({.position = at, .kind = 3, .grain = 0.008f});
        map.squares.push_back(square);
    }
    if (ignored) for (RainSquare& square : map.squares) square.lid = 0;
    Lids out;
    const std::vector<Answer> got = ask(wet(map), bounced);
    for (size_t i = 0; i < right.size(); ++i) out.after_a_bounce = std::max(out.after_a_bounce, std::abs((0.2 - got[i].color.r) / kSoaked - right[i]));
    // Just inside a room: 2 m below its ceiling, which hangs 5 m below the roof.
    std::ranges::fill(map.squares, RainSquare{.height = 7, .shelter = 2000, .lid = static_cast<uint8_t>(ignored ? 0 : kIndoors | 50)});
    for (uint32_t i = 0; i < 10000; ++i) close.push_back({.position = {-4.9f + 0.098f * static_cast<float>(i % 100), 0, -4.9f + 0.098f * static_cast<float>(i / 100)}, .grain = 0.008f});
    for (size_t i = 0; const Answer& a : ask(wet(map), close)) out.indoors = std::max(out.indoors, i++ < close.size() ? (0.2 - a.color.r) / kSoaked : 0);
    return out;
}

// The same place on a thing in two poses, turned back into its own space: how
// far the two normals are apart.
double apart(const RainMap& map, float kind, uint32_t mistake)
{
    std::mt19937 random(5);
    std::uniform_real_distribution<float> any(-0.3f, 0.3f);
    std::vector<glm::vec3> places;
    for (int i = 0; i < 20000; ++i) places.push_back({any(random), 0, any(random)});
    std::vector<glm::dvec3> normals[2];
    for (int pose = 0; pose < 2; ++pose) {
        glm::mat4 world = glm::translate(glm::mat4(1), pose == 0 ? glm::vec3(0, 1, 0) : glm::vec3(0.6f, 1.3f, -1.1f));
        if (pose == 1) world = glm::scale(glm::rotate(world, 0.4f, glm::normalize(glm::vec3(1, 2, 3))), glm::vec3(-1, 1, 1));    // turned, and its own mirror image
        const glm::mat4 rows = glm::transpose(world);
        GpuInstance instance = {.world = {rows[0], rows[1], rows[2]}};
        const glm::mat3 turn(world);
        std::vector<Asked> asked;
        for (const glm::vec3& p : places) {
            asked.push_back({.position = glm::vec3(world * glm::vec4(p, 1)), .kind = kind, .facing = glm::normalize(turn * glm::vec3(0, 1, 0)), .roughness = 0.3f, .porosity = 0,
                             .uv_density = {p.x * 0.5f, p.z * 0.5f, -1, 0}, .tangent = glm::vec4(turn * glm::vec3(1, 0, 0), 0), .bitangent = glm::vec4(turn * glm::vec3(0, 0, 1), 0)});
        }
        const std::vector<Answer> got = ask(wet(map, mistake), asked, instance);
        for (size_t i = 0; i < places.size(); ++i) normals[pose].push_back(glm::inverse(glm::dmat3(turn)) * glm::dvec3(got[i].normal));
    }
    double sum = 0;
    for (size_t i = 0; i < places.size(); ++i) sum += glm::length(normals[0][i] - normals[1][i]) / double(places.size());
    return sum;
}

}   // namespace

int main()
{
    const RainMap map = yard();
    const double wrong = worst_darkness(map, 0);
    expect(wrong < 2e-4, text("water sends %.4f of the light back down; colours of wet things %.5f off", sent_back(1.33), wrong));
    expect(worst_darkness(map, 210) > 0.05 && worst_darkness(map, 211) > 0.05, text("light that is lost (210): %.3f, metal and paint that soak (211): %.3f", worst_darkness(map, 210), worst_darkness(map, 211)));

    // How dark, from the open under the roofs. 0: dry, 1: soaked.
    const auto soaked = [&](glm::vec3 at, glm::vec3 facing, uint32_t mistake = 0) {
        double sum = 0;
        std::vector<Asked> row;
        for (int i = 0; i < 400; ++i) row.push_back({.position = at + glm::vec3(0, 0, i * 0.03f - 6), .facing = facing, .grain = 0.008f});
        const std::vector<Answer> got = ask(wet(map, mistake), row);
        for (int i = 0; i < 400; ++i) sum += (0.2 - got[i].color.r) / kSoaked / 400;
        return sum;
    };
    const glm::vec3 up(0, 1, 0), wall(1, 0, 0);
    const double open = soaked({0, 0, 0}, up), deep = soaked({4, 0, 0}, up), high_roof = soaked({2.25f, 0, 0}, up), low_roof = soaked({-4.25f, 0, 0}, up);
    expect(std::abs(open - 1) < 1e-3 && std::abs(deep) < 1e-3 && high_roof > 0.1 && high_roof < 0.95 && low_roof < 0.5 * high_roof,
           text("in the open %.2f, 25 cm under a roof 3 m high %.2f, 1 m high %.2f, 2 m under it %.2f", open, high_roof, low_roof, deep));
    expect(soaked({4, 0, 0}, up, 212) > 0.9, "roofs that keep nothing dry (212)");
    const double foot = soaked({0, 0.05f, 0}, wall), above = soaked({0, 2, 0}, wall);
    expect(foot > 0.9 && above > 0.05 && above < 0.5 && std::abs(soaked({0, 1, 0}, -up)) < 1e-3, text("a wall: %.2f at its foot, %.2f above in streaks, nothing from below", foot, above));
    expect(soaked({0, 2, 0}, wall, 216) > 0.9, "walls as wet as the ground (216)");
    // What is sheltered wherever it goes (grain below 0), such as a face under a hood, stays as it is; everything else does not.
    const auto changed = [&](float grain, uint32_t mistake = 0) {
        float most = 0;
        for (const float porosity : {0.0f, 1.0f}) {
            for (const float kind : {1.0f, 3.0f}) {
                std::vector<Asked> patch;
                for (int i = 0; i < 4000; ++i) patch.push_back({.position = {0.01f * static_cast<float>(i % 63), 1.6f, 0.01f * static_cast<float>(i / 63)}, .kind = kind, .facing = glm::normalize(glm::vec3(0, 1, 1)), .porosity = porosity, .grain = grain});
                const std::vector<Answer> got = ask(wet(map, mistake), patch);
                for (size_t i = 0; i < patch.size(); ++i) most = std::max({most, std::abs(got[i].color.r - 0.2f), std::abs(got[i].roughness - 0.5f), glm::length(got[i].normal - patch[i].facing)});
            }
        }
        return most;
    };
    expect(changed(-1) < 1e-6f && changed(0) > 0.1f, text("under a hood rain changes %.6f, in the open %.2f", static_cast<double>(changed(-1)), static_cast<double>(changed(0))));
    expect(changed(-1, 320) > 0.1f, "a hood that keeps nothing dry (320)");
    // The top of a roof is in the open.
    expect(std::abs(soaked({4, 3, 0}, up) - 1) < 1e-3, "on top of the roof it is wet");

    // Below the lids of rooms and doors.
    const Lids lids = below_lids(false), no_lids = below_lids(true);
    expect(lids.after_a_bounce < 1e-3 && no_lids.after_a_bounce > 0.5, text("below ceilings and lintels rain is %.5f off after a bounce; without them %.2f", lids.after_a_bounce, no_lids.after_a_bounce));
    expect(std::abs(lids.indoors) < 1e-5 && no_lids.indoors > 0.9, text("the wettest place in a room: %.5f; if there were only the roof %.2f", lids.indoors, no_lids.indoors));

    // Nothing is read beside the map. It is dry everywhere, and around it lies one that is wet.
    RainMap inside = {.corner = {-1, -1}, .per_metre = 20, .size = {40, 40}};
    constexpr size_t kBeside = 200000;
    std::vector<RainSquare> memory(2 * kBeside + 1600, {-1e9f, 0, 0});
    std::fill_n(memory.begin() + kBeside, 1600, RainSquare{100, 65535});
    std::vector<Asked> everywhere;
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    for (const float x : {-1e30f, -1e6f, -1.1f, -1.0000001f, -1.0f, -0.99f, -0.975f, 0.0f, 0.974f, 0.976f, 0.99f, 0.9999999f, 1.0f, 1.1f, 1e6f, 1e30f, inf, -inf, nan}) {
        for (const float z : {-1e30f, -1.0000001f, -1.0f, -0.99f, 0.0f, 0.99f, 0.9999999f, 1.0f, 1e30f, inf, nan}) {
            for (const glm::vec3 facing : {up, wall, -wall, glm::vec3(0, 0, 1)}) everywhere.push_back({.position = {x, 0, z}, .facing = facing, .grain = 0.008f});
        }
    }
    bool dry = true;
    for (size_t i = 0; const Answer& a : ask(rain_data(inside, reinterpret_cast<VkDeviceAddress>(memory.data() + kBeside), 0, 0, 0, 1), everywhere)) dry = dry && (i++ >= everywhere.size() || a.color.r == 0.2f);
    expect(dry, "nothing is read beside the map, whatever the place");

    // Drops and stones.
    for (const glm::vec3 facing : {up, glm::normalize(glm::vec3(0.3f, 0.9f, -0.2f)), glm::normalize(glm::vec3(-0.5f, 0.7f, 0.5f))}) {
        const Looks drops = looks(map, facing, 0), stones = looks(map, facing, 0.008f);
        expect(std::abs(drops.covered - 0.215) < 0.02 && std::abs(drops.far_away / drops.near_by - 1) < 0.15 && std::abs(stones.far_away / stones.near_by - 1) < 0.25,
               text("drops cover %.3f; a highlight from afar is %.2f times as bright as close by, on stones %.2f", drops.covered, drops.far_away / drops.near_by, stones.far_away / stones.near_by));
    }
    // A material may say how large its drops are. On porous ground the same number is the size of stones.
    const Beads usual = beads_on(map, 0), small = beads_on(map, 0.005f), ignored = beads_on(map, 0.005f, 870);
    expect(usual.longest > 0.010f && usual.longest < 0.0155f && small.longest > 0.0033f && small.longest < 0.0055f && std::abs(small.covered - 0.215) < 0.03,
           text("drops are up to %.1f mm wide, on a coat that wants them small %.1f mm, where they cover %.3f", 1000.0 * usual.longest, 1000.0 * small.longest, small.covered));
    expect(ignored.longest > 0.010f, text("drops of one size on everything (870): %.1f mm", 1000.0 * ignored.longest));
    const Tops tops = stone_tops(map), beads = stone_tops(map, 231);
    // Three quarters of the radius are 0.56 of the disc; the mean length of a slope of up to 0.15 along both axes is 0.115.
    expect(std::abs(tops.flat - 0.56) < 0.03 && std::abs(tops.slope - 0.115) < 0.005 && beads.flat < 0.05,
           text("%.2f of a stone is flat, with a slope of %.3f; as round as a bead (231): %.2f", tops.flat, tops.slope, beads.flat));
    const double faded = looks(map, up, 0).too_fine, drawn = looks(map, up, 0, 214).too_fine;
    expect(faded == 0 && drawn > 0.1, text("drops finer than a pixel tilt %.3f of the surface; drawn all the same (214) %.3f", faded, drawn));
    const double moves = apart(map, 1, 0), bends = apart(map, 2, 0), behind = apart(map, 1, 213);
    expect(moves < 2e-3 && bends < 2e-3 && behind > 0.05, text("drops stick to what moves (%.5f) and bends (%.5f); left behind (213) %.3f", moves, bends, behind));

    // A bent thing without texture coordinates has nowhere to keep drops, and no direction along itself.
    // The same for a stretch in which they do not change: all of it would lie in one drop.
    std::vector<Asked> bare;
    for (int i = 0; i < 4000; ++i) {
        const float place = static_cast<float>(i / 8) * 0.013f;
        const bool stretch = i % 2 != 0;        // else no tangent either
        bare.push_back({.position = {i * 0.001f - 2, 1, 0}, .kind = 2, .roughness = 0.3f, .porosity = i % 4 < 2 ? 0.0f : 1.0f, .grain = i % 4 < 2 ? 0.0f : 0.008f,
                        .uv_density = {place, place, i % 8 < 4 ? -33.0f : nan, 0}, .tangent = glm::vec4(stretch ? 1 : 0, 0, 0, 0), .bitangent = glm::vec4(0, 0, stretch ? 1 : 0, 0)});
    }
    uint32_t strange = 0;
    for (size_t i = 0; const Answer& a : ask(wet(map), bare)) {
        if (i++ >= bare.size()) break;
        strange += !(glm::length(a.normal - up) < 1e-4f && a.roughness >= 0 && a.roughness <= 1 && a.color.r > 0);
    }
    expect(strange == 0, text("%u of %zu places on bent things without texture coordinates carry a drop or are no numbers", strange, bare.size()));

    // Soil has no skin that mirrors, but the water on it is one: in the open, also after a bounce, and not under the roof.
    const auto mirrors = [&](float x, float kind, uint32_t mistake) { return ask(wet(map, mistake), {{.position = {x, 0, 0}, .kind = kind, .roughness = 0.95f, .tangent = {1, 0, 0, 1}}})[0].bare.x == 0; };
    expect(mirrors(0, 0, 0) && mirrors(0, 3, 0) && !mirrors(8, 0, 0) && !mirrors(8, 3, 0), "wet soil mirrors, dry soil under a roof does not");
    expect(!mirrors(0, 0, 860) && !mirrors(0, 3, 860), "as if it were dry (860) it mirrors nothing");

    // Dry is dry, and a little rain does a little.
    const Asked one = {.roughness = 0.6f};
    const Answer same = ask(wet(map, 0, 0), {one})[0], half = ask(wet(map, 0, 0.5f), {one})[0], full = ask(wet(map), {one})[0];
    expect(same.color.r == 0.2f && same.roughness == 0.6f && half.color.r < 0.2f && half.color.r > full.color.r && half.roughness >= full.roughness, "wet=0 changes nothing, wet=0.5 less than 1");
    std::printf("%s\n", g_failures == 0 ? "wet ok" : "wet WRONG");
    return g_failures == 0 ? 0 : 1;
}
