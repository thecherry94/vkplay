// The rings that rain makes on water (shaders/rain_rings.slang), without a
// GPU: against rings worked out in double precision by asking all squares
// around, not only the four closest.
#include "base/rain.h"
#include "base/camera.h"
#include "base/tests/cpu_shader.h"
#include "base/tests/rings_on_cpu.h"

#include <cmath>
#include <cstdio>
#include <string>

extern "C" void cs_rings(CpuGroups* groups, void* entry_parameters, void* globals);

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

glm::dvec3 rain_random(int64_t x, int64_t z, uint32_t number)
{
    uint32_t h = static_cast<uint32_t>(x) * 0x8da6b343u ^ static_cast<uint32_t>(z) * 0xd8163841u ^ number * 0xcb1ab31fu;
    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12)) * 0x297a2d39u;
    h ^= h >> 15;
    return {(h & 2047) / 2048.0, (h >> 11 & 2047) / 2048.0, (h >> 22) / 1024.0};
}

// Water at height 0 with a roof over x > 1.
RainMap pond()
{
    RainMap map = {.corner = {-10, -10}, .per_metre = 20, .size = {400, 400}, .squares = std::vector<RainSquare>(160000, {0, kMostShelter})};
    for (size_t i = 0; i < map.squares.size(); ++i) map.squares[i].height = i % 400 >= 220 ? 3.0f : 0.0f;
    return map;
}

glm::dvec2 slope(const RainMap& map, double amount, double clock, glm::dvec2 at)
{
    glm::dvec2 sum(0);
    const int64_t mx = static_cast<int64_t>(std::floor(at.x / 0.42)), mz = static_cast<int64_t>(std::floor(at.y / 0.42));
    for (int64_t z = mz - 2; z <= mz + 2; ++z) {
        for (int64_t x = mx - 2; x <= mx + 2; ++x) {
            for (uint32_t which = 0; which < 3; ++which) {
                const double turn = std::fmod(clock, 256.0) + rain_random(x, z, 5000 + which).x, age = turn - std::floor(turn);
                const glm::dvec3 drop = rain_random(x, z, 6000 + 256 * which + (static_cast<uint32_t>(std::floor(turn)) & 255));
                if (age >= 0.8 || drop.z >= amount) continue;
                const glm::dvec2 middle = (glm::dvec2(x, z) + glm::dvec2(drop)) * 0.42, away = at - middle;
                const double distance = std::max(glm::length(away), 1e-4), behind = distance - age * 0.22, inside = 1 - behind * behind / (0.032 * 0.032);
                if (inside <= 0 || !open_to_sky(map, glm::vec3(middle.x, 0, middle.y))) continue;
                sum += away / distance * (0.16 * inside * inside * (1 - age / 0.8) * std::sin(2 * 3.14159265358979 / 0.034 * behind));
            }
        }
    }
    return sum;
}

constexpr VkExtent2D kGrid = {200, 200};
CpuImage probe(const RainMap& map, float amount, double clock, uint32_t mistake, glm::vec2 corner)
{
    const RainData rain = rain_data(map, reinterpret_cast<VkDeviceAddress>(map.squares.data()), amount, clock, mistake);
    CpuImage slopes(kGrid);
    const struct {
        const RainData* rain;
        glm::vec2 corner;
        float step, height;
    } push = {&rain, corner, 0.0123f, 0.0f};
    struct {
        const void* push;
        CpuImage* slopes;
    } globals = {&push, &slopes};
    cpu_dispatch(cs_rings, kGrid, [&](const auto& go) { go(&globals); });
    return slopes;
}
struct Off {
    double worst = 0, rms = 0, steep = 0, water = 0;    // steep: mean slope (rms); water: share that is not level
};
Off off(const RainMap& map, float amount, double clock, uint32_t mistake, glm::vec2 corner)
{
    const CpuImage got = probe(map, amount, clock, mistake, corner);
    Off o;
    for (uint32_t y = 0; y < kGrid.height; ++y) {
        for (uint32_t x = 0; x < kGrid.width; ++x) {
            const glm::dvec2 at = glm::dvec2(corner) + 0.0123 * glm::dvec2(x, y), right = slope(map, amount, clock, at);
            const glm::vec4& p = got.pixels[size_t{y} * kGrid.width + x];
            const double wrong = glm::length(glm::dvec2(p.x, p.y) - right);
            if (!(wrong <= o.worst)) o.worst = wrong;
            o.rms += wrong * wrong / got.pixels.size();
            o.steep += glm::dot(right, right) / got.pixels.size();
            o.water += (glm::length(right) > 0.01 ? 1.0 : 0.0) / double(got.pixels.size());
            // The normal leans against the slope.
            if (glm::length(glm::dvec2(p.z, p.w) + glm::dvec2(p.x, p.y) / std::sqrt(1 + glm::dot(glm::dvec2(p.x, p.y), glm::dvec2(p.x, p.y)))) > 1e-4) o.worst = 1;
        }
    }
    o.rms = std::sqrt(o.rms);
    o.steep = std::sqrt(o.steep);
    return o;
}

// ---- Rings over a finished picture (rings_after.slang) ----------------------------
// A pond before an endless wall at z = -6, whose colours a formula gives. So
// what a tilted piece of water shows can be calculated. In the pond lies a dry
// island, far brighter than all else: no ring may show it.
constexpr VkExtent2D kPicture = {960, 540};
constexpr float kIsland = 50;

glm::dvec3 on_the_wall(glm::dvec3 from, glm::dvec3 way, double& distance)
{
    distance = (-6 - from.z) / way.z;
    const glm::dvec3 at = from + distance * way;
    return {1 + 0.6 * std::sin(1.7 * at.x), 1 + 0.6 * std::sin(1.3 * at.y + 1), 1 + 0.5 * std::sin(0.9 * at.x + 1.1 * at.y)};
}
bool island(glm::dvec3 at) { return glm::length(glm::dvec2(at.x - 0.3, at.z + 1.2)) < 0.25; }

struct Pond {
    VkExtent2D small;                       // the G-buffer; an upscaler makes the picture larger
    CpuGBuffer gbuffer{small};
    CpuImage picture{kPicture, CpuFormat::Half}, distance{small, CpuFormat::Half};
    ViewRays view, drawn;
    glm::dvec3 eye;

    explicit Pond(VkExtent2D render_size) : small(render_size)
    {
        const CameraPose pose = {.position = {0, 1.2f, 1}, .yaw = 0, .pitch = -35, .fov_y = 40};
        eye = pose.position;
        view = view_rays(camera_view(pose), camera_projection(pose.fov_y, 16.0f / 9), pose.position, kPicture);
        drawn = view_rays(camera_view(pose), camera_projection(pose.fov_y, 16.0f / 9), pose.position, small);
        for (uint32_t i = 0; i < distance.pixels.size(); ++i) {
            const glm::dvec3 ray = ray_at((i % small.width + 0.5) * kPicture.width / small.width, (i / small.width + 0.5) * kPicture.height / small.height), at = water(ray);
            gbuffer.depth.pixels[i] = glm::vec4(view.camera.w / static_cast<float>(-eye.y / ray.y));
            gbuffer.rough_occlusion.pixels[i] = glm::vec4(island(at) ? 0.8f : 0.03f, 1, 0, 0);
            gbuffer.normal.pixels[i] = gbuffer.geometric_normal.pixels[i] = glm::vec4(0, 1, 0, 0);      // straight up, as oct_encode has it
            double far_away = 0;
            on_the_wall(at, glm::reflect(glm::normalize(ray), glm::dvec3(0, 1, 0)), far_away);
            distance.pixels[i] = glm::vec4(0, 0, 0, island(at) ? 0 : far_away);
        }
        for (uint32_t i = 0; i < picture.pixels.size(); ++i) {
            const glm::dvec3 ray = ray_at(i % kPicture.width + 0.5, i / kPicture.width + 0.5);
            double far_away = 0;
            const glm::dvec3 light = on_the_wall(water(ray), glm::reflect(glm::normalize(ray), glm::dvec3(0, 1, 0)), far_away);
            picture.pixels[i] = dry(i) ? glm::vec4(kIsland, kIsland, kIsland, 1) : glm::vec4(light, 1);
        }
        picture.store();
        distance.store();
    }
    // What the G-buffer has at this pixel of the picture. In floats, as the
    // shader does it: at 2 : 3 some pixels lie on the border between two.
    bool dry(uint32_t i) const
    {
        const uint32_t x = static_cast<uint32_t>((static_cast<float>(i % kPicture.width) + 0.5f) / static_cast<float>(kPicture.width) * static_cast<float>(small.width));
        const uint32_t y = static_cast<uint32_t>((static_cast<float>(i / kPicture.width) + 0.5f) / static_cast<float>(kPicture.height) * static_cast<float>(small.height));
        return gbuffer.rough_occlusion.pixels[size_t{y} * small.width + x].x > 0.5f;
    }
    glm::dvec3 ray_at(double x, double y) const
    {
        return glm::dvec3(view.forward) + (2 * x / kPicture.width - 1) * glm::dvec3(view.right) + (2 * y / kPicture.height - 1) * glm::dvec3(view.down);
    }
    glm::dvec3 water(glm::dvec3 ray) const { return eye - eye.y / ray.y * ray; }
};

struct Shown {
    double rms = 0, moved = 0, shown = 0;       // off; how much the rings change; share of ring pixels with something to show
    uint32_t forgotten = 0, tiles = 0;          // pixels left level where the light should have changed a lot; tiles looked at
    uint32_t island = 0;                        // pixels of rings that show the island
    bool dry_same = true;
};
Shown rings_over(const RainMap& map, uint32_t mistake, VkExtent2D render_size = kPicture)
{
    Pond pond(render_size);
    const CpuImage before = pond.picture;
    const uint32_t tiles = cpu_rings_draw(pond.gbuffer, pond.picture, pond.distance, pond.view, pond.drawn, rain_data(map, reinterpret_cast<VkDeviceAddress>(map.squares.data()), 1, 3.3, mistake));
    Shown out = {.tiles = tiles};
    uint32_t rings = 0, compared = 0;
    for (uint32_t i = 0; i < before.pixels.size(); ++i) {
        const glm::vec4 was = before.pixels[i], is = pond.picture.pixels[i];
        if (pond.dry(i)) {
            out.dry_same = out.dry_same && was == is;
            continue;
        }
        out.island += is.x > 0.5f * kIsland / 4;
        glm::dvec3 right(0);
        bool ring = false, inside = true;
        for (int k = 0; k < 4; ++k) {
            const double dx = (k + 0.5) / 4, dy = ((k * 2 + 1) % 5 + 0.5) / 4;
            const glm::dvec3 ray = pond.ray_at(i % kPicture.width + dx, i / kPicture.width + dy), at = pond.water(ray), way = glm::normalize(ray);
            const glm::dvec2 s = slope(map, 1, 3.3, {at.x, at.z});
            const glm::dvec3 towards = glm::reflect(way, glm::normalize(glm::dvec3(-s.x, 1, -s.y)));
            double distance = 0;
            right += on_the_wall(at, towards, distance) / 4.0;
            ring = ring || glm::length(s) > 1e-3;
            // Is it in the level picture? The image of the thing is as deep below the water.
            const glm::dvec3 thing = at + distance * towards, image = glm::dvec3(thing.x, -thing.y, thing.z) - pond.eye;
            const glm::dvec3 across = glm::inverse(glm::dmat3(glm::dvec3(pond.view.right), glm::dvec3(pond.view.down), glm::dvec3(pond.view.forward))) * image;
            const glm::dvec2 place = glm::dvec2(across) / across.z;
            inside = inside && towards.z < 0 && across.z > 0 && std::abs(place.x) < 0.98 && std::abs(place.y) < 0.98 && glm::length(pond.water(image) - glm::dvec3(0.3, 0, -1.2)) > 0.3;
        }
        if (!ring) continue;
        ++rings;
        if (!inside) continue;
        ++compared;
        const glm::dvec3 off = glm::dvec3(is) - right, change = glm::dvec3(was) - right;
        out.forgotten += was == is && glm::length(change) > 0.1;
        out.rms += glm::dot(off, off) / 3;
        out.moved += glm::dot(change, change) / 3;
    }
    out.rms = std::sqrt(out.rms / std::max(compared, 1u));
    out.moved = std::sqrt(out.moved / std::max(compared, 1u));
    out.shown = double(compared) / std::max(rings, 1u);
    return out;
}

}   // namespace

int main()
{
    const RainMap map = pond();
    double worst = 0;
    Off open;
    for (const double clock : {0.0, 3.3, 255.97, 1e5 + 0.4}) {
        for (const glm::vec2 corner : {glm::vec2(-3, -3), glm::vec2(-0.5f, 1), glm::vec2(-9, 5)}) {
            open = off(map, 1, clock, 0, corner);
            worst = std::max(worst, open.worst);
        }
    }
    expect(worst < 0.01, text("rings where they should be, also across the squares' borders: %.4f off at most", worst));
    const Off heavy = off(map, 1, 3.3, 0, {-3, -3}), light = off(map, 0.3f, 3.3, 0, {-3, -3});
    expect(heavy.water > 0.2 && light.water < 0.6 * heavy.water && light.water > 0.03, text("in motion: %.0f %% of the water in heavy rain (slope %.3f), %.0f %% in light rain", 100 * heavy.water, heavy.steep, 100 * light.water));
    const Off stands = off(map, 1, 3.3, 204, {-3, -3}), dry = off(map, 1, 3.3, 205, {0.4f, -3});
    expect(stands.rms > 0.02, text("rings that do not spread (204): %.3f", stands.rms));
    expect(dry.rms > 0.01, text("rings under a roof (205): %.3f", dry.rms));
    bool level = true;
    for (const glm::vec4& p : probe(map, 0, 3.3, 0, {-3, -3}).pixels) level = level && p.z == 0 && p.w == 0;
    for (const glm::vec4& p : probe({}, 1, 3.3, 0, {-3, -3}).pixels) level = level && p.z == 0 && p.w == 0;
    expect(level, "without rain, or without a map, the water is level");

    const Shown shown = rings_over(map, 0);
    expect(shown.shown > 0.5 && shown.rms < 0.1 * shown.moved, text("over a finished picture: %.4f off, where rings change %.3f; %.0f %% of the rings have something to show", shown.rms, shown.moved, 100 * shown.shown));
    expect(shown.dry_same && shown.island == 0, "the island stays as it is, and no ring shows it");
    for (const VkExtent2D render_size : {VkExtent2D{640, 360}, VkExtent2D{480, 270}, VkExtent2D{577, 325}}) {
        const Shown larger = rings_over(map, 0, render_size);
        expect(larger.rms < 0.1 * larger.moved && larger.dry_same && larger.island == 0 && larger.forgotten == 0,
               text("from a G-buffer of %u x %u pixels: %.4f off, dry pixels changed: %s, pixels that show the island: %u, pixels of rings lost: %u", render_size.width,
                    render_size.height, larger.rms, larger.dry_same ? "no" : "yes", larger.island, larger.forgotten));
    }
    const Shown own_square = rings_over(map, 209);
    expect(shown.forgotten == 0 && shown.tiles < 0.8 * kPicture.width * kPicture.height / 64 && own_square.forgotten > 100,
           text("no ring is lost at the edge of a tile, and %u of %u tiles are looked at; tiles that ask their own square alone (209) lose %u pixels", shown.tiles,
                kPicture.width * kPicture.height / 64, own_square.forgotten));
    const Shown wrong_way = rings_over(map, 207);
    expect(wrong_way.rms > 0.5 * wrong_way.moved, text("shifted the wrong way (207): %.3f", wrong_way.rms));
    expect(rings_over(map, 208).island > 0, "rings that show what lies beside the water (208)");
    const Shown none = rings_over(map, 204);
    expect(none.dry_same, "rings that stand still leave the island alone, too");
    std::printf("%s\n", g_failures == 0 ? "rings ok" : "rings WRONG");
    return g_failures == 0 ? 0 : 1;
}
