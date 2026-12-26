// Tests the steam (base/steam.h) without a GPU, in the world of air_world.h.
// How dense it is, is written down here a second time, in double precision, and
// added up in many small steps; the shader takes 16.
// Every deliberate mistake must be noticed by the test it is listed with.
#include "base/tests/air_world.h"
#include "base/tests/steam_on_cpu.h"

#include <limits>

namespace {

constexpr VkExtent2D kPicture = {64, 36};

// ---- The same steam, written a second time -----------------------------------------

uint32_t stirred(int64_t at, uint32_t factor)
{
    const uint32_t h = static_cast<uint32_t>(at) * factor;
    return h ^ (h >> 15);
}
double corner(int64_t x, int64_t y, int64_t z)
{
    uint32_t h = (stirred(x, 0x8da6b343u) ^ stirred(((y % 128) + 128) % 128, 0xd8163841u) ^ stirred(z, 0xcb1ab31fu)) * 0x2c1b3c6du;
    h = (h ^ (h >> 13)) * 0x297a2d39u;
    return (h >> 8) / 16777216.0;
}
double smooth(double t) { return t * t * (3 - 2 * t); }
double noise(dvec3 p)
{
    const dvec3 low = glm::floor(p), part = p - low;
    double sum = 0;
    for (int i = 0; i < 8; ++i) {
        const int o[3] = {i & 1, i >> 1 & 1, i >> 2};
        double weight = 1;
        for (int k = 0; k < 3; ++k) weight *= o[k] ? smooth(part[k]) : 1 - smooth(part[k]);
        sum += weight * corner(int64_t(low.x) + o[0], int64_t(low.y) + o[1], int64_t(low.z) + o[2]);
    }
    return sum;
}
double density(const Plume& p, double billows, double clock, dvec3 at)
{
    const dvec3 base(p.base), d = at - base;
    const double r = p.radius, up = d.y / p.height;
    if (up <= 0 || up >= 1) return 0;
    const double size = 0.85f * p.radius, risen = (d.y - p.speed * clock) / (1.7f * size), turn = 2 * kPi * risen / 256;
    const double sway = 1.0 * r * up * billows;
    const double x = d.x - p.lean.x * up - sway * (0.6 * std::sin(41 * turn + base.x) + 0.4 * std::sin(97 * turn + base.z));
    const double z = d.z - p.lean.y * up - sway * (0.6 * std::sin(41 * turn + base.z + 2) + 0.4 * std::sin(97 * turn + base.x + 4));
    const double wide = r * (1 + 2 * up), inside = 1 - (x * x + z * z) / (wide * wide);
    if (inside <= 0) return 0;
    const double cover = smooth(inside), side = cover + billows * (smooth(std::min(inside / 0.25, 1.0)) - cover);
    const double column = side * smooth(std::min(up / 0.06, 1.0)) * (1 - up) * r / wide;
    const dvec3 q = {(d.x - p.lean.x * up) / size + base.x + 11.3, risen, (d.z - p.lean.y * up) / size + base.z + 7.7};
    const double cloud = 0.6 * noise(q) + 0.4 * noise(3.0 * q + dvec3(5.2, 0, 3.1)), from = 0.32 + 0.2 * up + 0.3 * (1 - cover), to = 0.67 + 0.1 * up + 0.3 * (1 - cover);
    const double torn = 1.6 * smooth(std::clamp((cloud - from) / (to - from), 0.0, 1.0));
    return p.density * column * (1 + billows * (torn - 1));
}

// Fog and steam along a line; the light of both comes from `arriving`.
struct Air {
    std::vector<Plume> plumes;
    double billows = 1, clock = 0;
    FogSettings fog;            // density 0: none
};
Seen through_air(const Air& a, dvec3 from, dvec3 d, double length, const std::function<dvec3(dvec3)>& arriving, int steps = 3000)
{
    Seen out;
    length = std::min(length, 20.0);        // behind that there is nothing in these tests
    double depth = 0;
    const double step = length / steps;
    for (int i = 0; i < steps; ++i) {
        const dvec3 p = from + d * ((i + 0.5) * step);
        double here = a.fog.density * std::exp(-p.y / a.fog.height);
        const double close = smooth(std::min((i + 0.5) * step / 4, 1.0));       // steam closer than 4 m is thinner
        for (const Plume& plume : a.plumes) here += density(plume, a.billows, a.clock, p) * close;
        if (here == 0) continue;
        out.light += arriving(p) * (std::exp(-depth) * (1 - std::exp(-here * step)));
        depth += here * step;
    }
    out.clear = std::exp(-depth);
    return out;
}

// Is the noise noise? Evenly spread numbers, neighbours that know nothing of
// each other.
void noise_is_noise()
{
    double mean = 0, square = 0, beside[4] = {};
    constexpr int kSide = 48;
    for (int x = 0; x < kSide; ++x) {
        for (int y = 0; y < kSide; ++y) {
            for (int z = 0; z < kSide; ++z) {
                const double here = corner(x - 20, y, z - 20) - 0.5;
                mean += here;
                square += here * here;
                beside[0] += here * (corner(x - 19, y, z - 20) - 0.5);
                beside[1] += here * (corner(x - 20, y + 1, z - 20) - 0.5);
                beside[2] += here * (corner(x - 20, y, z - 19) - 0.5);
                beside[3] += here * (corner(x - 19, y + 1, z - 19) - 0.5);
            }
        }
    }
    const double count = double(kSide) * kSide * kSide;
    double worst = 0;
    for (const double b : beside) worst = std::max(worst, std::abs(b / square));
    expect(std::abs(mean / count) < 0.005 && std::abs(square / count - 1.0 / 12) < 0.002 && worst < 0.015,
           text("noise: mean %+.4f, variance %.4f of 0.0833, neighbours alike by %.4f", mean / count, square / count, worst));
}

// ---- Pictures ------------------------------------------------------------------------

const std::vector<Plume> kPot = {{.base = {0, 1, 0}, .radius = 0.15f, .height = 1.4f, .density = 6, .speed = 0.4f, .lean = {0.25f, -0.1f}}};

// A wall behind everything, so that there is an end to the fog.
World walled()
{
    World w;
    w.distance = [](dvec3 p, dvec3 d) { return d.z < 0 ? (-3 - p.z) / d.z : 1e9; };
    return w;
}

struct Shot {
    World world;
    CameraPose pose = {.position = {0, 1.6f, 2.6f}, .fov_y = 40};
    Air air = {.plumes = kPot};
    float surface = 1;
    uint32_t frames = 1;
    uint32_t mistake = 0;
};
CpuImage draw(const Shot& s, CpuSteam& steam, uint32_t first = 0)
{
    const ViewRays v = view_of(s.pose, kPicture);
    CpuGBuffer g = gbuffer_of(s.world, v);
    CpuFog fog(kPicture, &s.world.box);
    FogSettings settings = s.air.fog;
    settings.mistake = s.mistake;
    CpuImage hdr;
    for (uint32_t f = 0; f < s.frames; ++f) {
        hdr = filled(kPicture, s.surface);
        if (settings.density > 0) fog.draw(g, hdr, s.world.scene(), v, s.world.light, first + f, settings);
        steam.draw(g, hdr, fog.light(), s.world.scene(), v, s.world.light, first + f, s.air.clock, s.air.plumes,
                   {.amount = 1, .frames = 1024, .billows = float(s.air.billows)}, settings);
    }
    return hdr;
}
Error off(const Shot& s, const std::function<std::function<dvec3(dvec3)>(dvec3)>& arriving, uint32_t step = 1)
{
    CpuSteam steam(&s.world.box);
    const CpuImage picture = draw(s, steam);
    const ViewRays v = view_of(s.pose, kPicture);
    Error e;
    dvec3 together(0);
    double count = 0, light = 0;
    for (uint32_t y = 0; y < kPicture.height; y += step) {
        for (uint32_t x = 0; x < kPicture.width; x += step) {
            const dvec3 ray = ray_of(v, x, y), d = glm::normalize(ray);
            const Seen right = through_air(s.air, dvec3(v.camera), d, seen(s.world, v, ray), arriving(d), step == 1 ? 3000 : 400);
            const dvec3 wrong = dvec3(picture.pixels[size_t{y} * kPicture.width + x]) - (right.light + right.clear * double(s.surface)), a = glm::abs(wrong);
            const double most = std::max({a.r, a.g, a.b});
            if (!(most <= e.worst)) e.worst = most;     // NaN too
            e.rms += most * most;
            e.brightest = std::max({e.brightest, right.light.r, right.light.g, right.light.b});
            together += wrong;
            light += right.light.r;
            count += 1;
        }
    }
    e.rms = std::sqrt(e.rms / count);
    e.mean = std::abs(together.r) / std::max(light, 1e-9);      // here as a share of the light
    return e;
}
const auto kDark = [](dvec3) { return no_light; };

// ---- What hides --------------------------------------------------------------------------

void hides()
{
    // A calm column, crossed level through its middle, has a formula: the
    // integral of s^2 (3 - 2 s) with s = 1 - x^2 from -1 to 1 is 48/35, and what the
    // column gains in width it loses in density.
    const Plume& p = kPot[0];
    Air calm = {.plumes = kPot, .billows = 0};
    calm.plumes[0].lean = {};
    const double height = 0.5, formula = std::exp(-p.density * (1 - height) * p.radius * 48 / 35);
    const dvec3 from = {0, p.base.y + height * p.height, 5};       // so far away that steam is not thinned any more
    const double steps = through_air(calm, from, {0, 0, -1}, 10, no_light, 20000).clear;
    expect(std::abs(steps - formula) < 1e-4, text("the reference itself: %.5f gets through, by the formula %.5f", steps, formula));
    Shot level = {.pose = {.position = glm::vec3(from), .fov_y = 0.5f}, .air = calm};
    CpuSteam steam(&level.world.box);
    const double middle = draw(level, steam).pixels[18 * 64 + 32].r;
    expect(std::abs(middle - formula) < 0.002, text("a calm column through its middle: %.5f", middle));

    double worst = 0, rms = 0;
    const CameraPose poses[] = {{.position = {0, 1.6f, 2.6f}, .fov_y = 40}, {.position = {0.05f, 3.2f, 0.1f}, .pitch = -85, .fov_y = 60},
                                {.position = {0.1f, 0.2f, 0.4f}, .pitch = 70, .fov_y = 80}, {.position = {0, 1.7f, 0.05f}, .yaw = 30, .fov_y = 90},
                                {.position = {-1, 2.6f, 1}, .yaw = -45, .pitch = -35}};
    for (const CameraPose& pose : poses) {
        for (const double clock : {0.0, 7.31, 1e6 + 0.37}) {
            const Error e = off({.pose = pose, .air = {.plumes = kPot, .clock = clock}}, kDark);
            worst = std::max(worst, e.worst);
            rms = std::max(rms, e.rms);
        }
    }
    // The worst are single pixels that look down the whole length of the column.
    expect(rms < 0.006 && worst < 0.2, text("billows from five sides, at three moments: off by %.4f (rms), %.4f at most", rms, worst));
    const Error stands = off({.air = {.plumes = kPot, .clock = 7.31}, .mistake = 153}, kDark);
    expect(stands.rms > 3 * rms, text("billows that do not rise (153): %.4f", stands.rms));
    const Error a_wall = off({.air = {.plumes = kPot, .clock = 7.31}, .mistake = 684}, kDark);
    expect(a_wall.rms > 3 * rms, text("as dense right before the camera as anywhere (684): %.4f", a_wall.rms));

    // Several, one behind the other, given in the wrong order; and a wall in the last.
    std::vector<Plume> row;
    for (const float z : {0.0f, -1.5f, 0.8f}) row.push_back({{0.05f * z, 1, z}, 0.15f, 1.4f, 5, 0.3f});
    Shot wall = {.air = {.plumes = row, .clock = 3}};
    wall.world.distance = [](dvec3 p, dvec3 d) { return d.z < 0 ? (-1.5 - p.z) / d.z : 1e9; };
    const Error behind = off(wall, kDark);
    wall.mistake = 151;
    const Error through = off(wall, kDark);
    expect(behind.rms < 0.01, text("three in a row, a wall in the last: %.4f", behind.rms));
    expect(through.worst > 5 * behind.rms && through.rms > 2 * behind.rms, text("steam seen through a wall (151): %.4f, at most %.3f", through.rms, through.worst));
}

// ---- What shines ----------------------------------------------------------------------------

void shines()
{
    // White steam, and fog, in white light: nothing may be seen.
    Shot white = {.world = walled(), .air = {.plumes = kPot, .fog = {.density = 0.08f, .height = 5, .frames = 64, .passes = 0}}, .frames = 200};
    white.world.sky = uniform_sky();
    const auto one = [](dvec3) { return [](dvec3) { return dvec3(1); }; };
    Shot alone = white;
    alone.air.fog.density = 0;
    const Error steam_only = off(alone, one, 2);
    expect(steam_only.rms < 0.005, text("white steam in white light: off by %.4f", steam_only.rms));
    const Error invisible = off(white, one, 2);
    expect(invisible.rms < 0.01, text("white steam in white fog and light: off by %.4f", invisible.rms));

    // Sun from the side; a box throws its shadow over half of the plume and of the fog.
    Shot sun = {.world = walled(), .air = {.plumes = kPot, .clock = 2, .fog = {.density = 0.15f, .height = 20, .forward = 0.4f, .frames = 64, .passes = 0}}, .surface = 0.2f, .frames = 100};
    sun.world.light.to_sun = glm::vec4(glm::normalize(glm::vec3(1, 0.2f, 0.3f)), 0);
    sun.world.light.sun_light = {3, 2, 1, 0};
    const auto lit = [&](dvec3 d) { return sun_in(sun.world, sun.air.fog, d); };
    const Error open = off(sun, lit, 2);
    expect(open.rms < 0.01, text("steam and fog in the sun, light up to %.2f: off by %.4f", open.brightest, open.rms));
    sun.world.box = {glm::vec4(1, 0, -3, 0), glm::vec4(1.5f, 2.0f, 3, 0)};
    const Error shade = off(sun, lit, 2);
    expect(shade.rms < 0.005, text("half in the shade: off by %.4f", shade.rms));
    // Thick fog in the shade in front of steam in the sun: there it matters
    // what lies before what.
    sun.world.box = {glm::vec4(1, 0, 0.9f, 0), glm::vec4(1.5f, 4.0f, 3, 0)};
    sun.air.fog.density = 0.5f;
    const Error behind = off(sun, lit, 2);
    sun.mistake = 152;
    const Error forgotten = off(sun, lit, 2);
    expect(behind.rms < 0.01, text("behind fog in the shade, light up to %.3f: off by %.4f", behind.brightest, behind.rms));
    expect(forgotten.rms > 3 * behind.rms, text("the fog in front of it forgotten (152): %.4f", forgotten.rms));

    // Two lamps and a board, as for the fog.
    static const World lamps = lamp_world();
    const std::vector<Plume> between = {{{0.3f, 0.6f, -6.5f}, 0.15f, 1.8f, 6, 0.5f}};
    Shot neon = {.world = lamps, .pose = {.position = {0, 1.7f, -2}, .fov_y = 40}, .air = {.plumes = between, .clock = 1, .fog = {.forward = 0.5f}}, .surface = 0, .frames = 300};
    const Error glow = off(neon, [&](dvec3 d) { return lamps_in(lamps, neon.air.fog, d); }, 2);
    expect(glow.mean < 0.02 && glow.rms < 0.08 * glow.brightest,
           text("lit by lamps, up to %.4f: off by %.5f, all pixels together by %.2f %%", glow.brightest, glow.rms, 100 * glow.mean));
}

// The light is kept in the world: a camera that turns or cuts away finds it
// as it was; after a cut it starts again.
void remembers()
{
    static const World lamps = lamp_world();
    Shot neon = {.world = lamps, .pose = {.position = {0, 1.7f, -2}, .fov_y = 40},
                 .air = {.plumes = {{{0.3f, 0.6f, -6.5f}, 0.15f, 1.8f, 6, 0.5f}}, .clock = 1}, .surface = 0, .frames = 100};
    CpuSteam steam(&lamps.box);
    (void)draw(neon, steam);
    neon.frames = 1;
    const CpuImage before = draw(neon, steam, 100), after = draw(neon, steam, 101);
    double change = 0, light = 0;
    for (size_t i = 0; i < before.pixels.size(); ++i) {
        change += std::pow(before.pixels[i].r - after.pixels[i].r, 2);
        light += std::pow(after.pixels[i].r, 2);
    }
    expect(std::sqrt(change / light) < 0.02, text("held still, it changes by %.4f of its light per frame", std::sqrt(change / light)));
    CpuSteam fresh(&lamps.box);
    const CpuImage cut = draw(neon, steam, 0), first = draw(neon, fresh, 0);
    expect(cut.pixels == first.pixels, "after a cut nothing is left of the light from before");
}

World open_sun()
{
    World w;
    w.light.to_sun = glm::vec4(glm::normalize(glm::vec3(1, 0.5f, 0.3f)), 0);
    w.light.sun_light = {3, 2, 1, 1};
    return w;
}

// As old_light_left in test_fog.cpp, for the light kept in the cells.
double old_light_left(const Change& c, uint32_t mistake)
{
    const std::vector<Plume> plume = {{{0.3f, 0.6f, -6.5f}, 0.15f, 1.8f, 6, 0.5f}};
    FogSettings before = c.air_before, after = c.air_after;
    before.mistake = after.mistake = mistake;
    const ViewRays v = view_of({.position = {0, 1.7f, -2}, .fov_y = 40}, kPicture);
    CpuGBuffer g = gbuffer_of(c.before, v);
    CpuSteam steam(&c.before.box), fresh(&c.before.box);
    CpuImage scrap = filled(kPicture, 0);
    for (uint32_t f = 0; f < 20; ++f) steam.draw(g, scrap, nullptr, c.before.scene(), v, c.before.light, f, 1, plume, {.amount = 1}, before);
    const std::vector<glm::vec4> was = steam.cells();
    steam.draw(g, scrap, nullptr, c.after.scene(), v, c.after.light, 20, 1, plume, {.amount = 1}, after);
    fresh.draw(g, scrap, nullptr, c.after.scene(), v, c.after.light, 20, 1, plume, {.amount = 1}, after);
    double left = 0, all = 0;
    for (size_t i = 0; i < kSteamCells; ++i) {
        left += std::abs(double(steam.cells()[i].r) - double(fresh.cells()[i].r));
        all += std::abs(double(was[i].r) - double(fresh.cells()[i].r));
    }
    return left / all;
}

// The light in the cells was turned towards where the camera was. Walking past
// at 1.5 m from the plume, how wrong is that? Metres per second; 0: it stands.
Error walking_past(double speed, uint32_t mistake = 0)
{
    static const World lamps = lamp_world();
    const std::vector<Plume> plume = {{{0.3f, 0.6f, -6.5f}, 0.15f, 1.8f, 6, 0.5f}};
    const FogSettings air = {.forward = 0.6f, .mistake = mistake};
    CpuSteam steam(&lamps.box);
    ViewRays v;
    CpuImage hdr;
    constexpr int kFrames = 120;
    for (int f = 0; f < kFrames; ++f) {
        v = view_of({.position = {static_cast<float>(0.3 - speed * (kFrames - 1 - f) / 60), 1.5f, -5.0f}, .fov_y = 60}, kPicture);
        CpuGBuffer g = gbuffer_of(lamps, v);
        hdr = filled(kPicture, 0);
        steam.draw(g, hdr, nullptr, lamps.scene(), v, lamps.light, static_cast<uint32_t>(f), 1, plume, {.amount = 1}, air);
    }
    Error e;
    double light = 0, together = 0;
    for (uint32_t y = 0; y < kPicture.height; y += 2) {
        for (uint32_t x = 0; x < kPicture.width; x += 2) {
            const dvec3 ray = ray_of(v, x, y), d = glm::normalize(ray);
            const double right = through_air({.plumes = plume, .clock = 1}, dvec3(v.camera), d, seen(lamps, v, ray), lamps_in(lamps, air, d), 400).light.r;
            const double wrong = hdr.pixels[size_t{y} * kPicture.width + x].r - right;
            light += right * right;
            together += right;
            e.rms += wrong * wrong;
            e.mean += wrong;
        }
    }
    e.rms = std::sqrt(e.rms / light);       // both as a share of the light
    e.mean /= together;
    return e;
}

// Of eight plumes all around, those in the picture get new light in every frame, and nobody else waits for long.
void turns()
{
    std::vector<Plume> around;
    for (int i = 0; i < 8; ++i) around.push_back({.base = {4 * std::cos(0.8f * static_cast<float>(i)), 0.8f, 4 * std::sin(0.8f * static_cast<float>(i))}, .radius = 0.15f, .height = 1.2f, .density = 6, .speed = 0.4f});
    int seen_without = 0, longest = 0, looks = 0;
    for (int yaw = 0; yaw < 360; yaw += 7) {
        const ViewRays v = view_of({.position = {0.3f, 1.4f, 0.2f}, .yaw = static_cast<float>(yaw - 180), .pitch = static_cast<float>(yaw % 40 - 20), .fov_y = 40}, kPicture);
        std::vector<int> waited(around.size(), 0);
        for (uint32_t frame = 0; frame < 20; ++frame) {
            const std::vector<uint32_t> now = steam_turns(around, v, frame);
            looks += static_cast<int>(now.size());
            for (uint32_t i = 0; i < around.size(); ++i) {
                const bool has = std::ranges::find(now, i) != now.end();
                waited[i] = has ? 0 : waited[i] + 1;
                longest = std::max(longest, waited[i]);
                // In the picture is whatever has a point in it: asked by the rays themselves.
                for (int part = 0; part <= 8 && !has; ++part) {
                    const dvec3 off = dvec3(around[i].base) + dvec3(0, 0.15 * part, 0) - dvec3(v.camera);
                    const dvec3 at = glm::inverse(glm::dmat3(dvec3(v.right), dvec3(v.down), dvec3(v.forward))) * off;
                    seen_without += at.z > 0 && std::abs(at.x) < at.z && std::abs(at.y) < at.z;
                }
            }
        }
    }
    expect(seen_without == 0 && longest <= 7, text("turns: %.1f of 8 plumes in each frame, nobody waits longer than %d frames, %d seen without", looks / (52.0 * 20), longest, seen_without));

    // Somebody walks up to a plume and looks elsewhere. What do they see when they turn round? The light of the first frame alone, if nobody has looked after it.
    static const World lamps = lamp_world();
    const std::vector<Plume> plume = {{{0.3f, 0.6f, -6.5f}, 0.15f, 1.8f, 6, 0.5f}};
    const auto turns_round = [&](uint32_t mistake) {
        CpuSteam steam(&lamps.box);
        const FogSettings air = {.forward = 0.6f, .mistake = mistake};
        ViewRays v;
        CpuImage hdr;
        for (uint32_t f = 0; f < 150; ++f) {
            const float walked = std::min(static_cast<float>(f) * 0.03f, 3.0f);
            v = view_of({.position = {0.3f - 3 + walked, 1.5f, -5.0f}, .yaw = f < 149 ? 180.0f : 0.0f, .fov_y = 60}, kPicture);
            CpuGBuffer g = gbuffer_of(lamps, v);
            hdr = filled(kPicture, 0);
            steam.draw(g, hdr, nullptr, lamps.scene(), v, lamps.light, f, 1, plume, {.amount = 1}, air);
        }
        double wrong = 0, light = 0;
        for (uint32_t y = 0; y < kPicture.height; y += 2) {
            for (uint32_t x = 0; x < kPicture.width; x += 2) {
                const dvec3 ray = ray_of(v, x, y), d = glm::normalize(ray);
                const double right = through_air({.plumes = plume, .clock = 1}, dvec3(v.camera), d, seen(lamps, v, ray), lamps_in(lamps, air, d), 400).light.r;
                wrong += std::pow(hdr.pixels[size_t{y} * kPicture.width + x].r - right, 2), light += right * right;
            }
        }
        return std::sqrt(wrong / light);
    };
    const double looked_after = turns_round(0), asleep = turns_round(kBreakSteamAsleep);
    expect(looked_after < 0.15 && asleep > 1.5 * looked_after, text("turning round to a plume: %.1f %% off; if nobody has looked after it (566) %.1f %%", 100 * looked_after, 100 * asleep));
}

// Whoever is so far away that a plume is narrower than two and a half pixels has no work with it, and sees neither it go nor it come back.
void far_away()
{
    const Plume plume = {{0, 0.6f, 0}, 0.15f, 1.8f, 6, 0.5f};
    const float wide = 6 * plume.radius;
    // Whole until it is 3 pixels wide, of a picture 1080 high that shows 60 degrees, gone at 2.5, and never a jump in between.
    const float pixels = 540 / std::tan(glm::radians(30.0f));
    float before = 1, jump = 0, whole_at = 0, gone_at = 1e9f;
    for (float d = 1; d < 3000; d *= 1.002f) {
        const float shows = steam_shows(plume, {0, 1, d});
        jump = std::max(jump, before - shows);
        if (shows > before || shows < 0 || shows > 1) jump = 1;
        if (shows == 1) whole_at = d;
        if (shows == 0) gone_at = std::min(gone_at, d);
        before = shows;
    }
    expect(jump < 0.02f && std::abs(wide * pixels / whole_at - 3) < 0.05f && std::abs(wide * pixels / gone_at - 2.5f) < 0.05f,
           text("far away: whole until %.0f m, gone at %.0f m, no step above %.3f", whole_at, gone_at, jump));

    // Which passes there are: nobody's turn and nothing to draw, from there on and in every direction.
    static const World lamps = lamp_world();
    const std::vector<Plume> plumes = {plume};
    const auto asked = [&](glm::vec3 from, float yaw, const SteamPast* past, uint32_t mistake = 0) {
        return steam_frame({.amount = 1}, plumes, {.mistake = mistake}, view_of({.position = from, .yaw = yaw, .fov_y = 60}, kPicture), lamps.light, lamps.scene(), 5, past, 1);
    };
    SteamPast past;
    const SteamFrame close = asked({0, 1, 5}, 0, nullptr), behind = asked({0, 1, 5}, 180, nullptr), tiny = asked({0, 1, gone_at + 41}, 0, nullptr), wakes = asked({0, 1, gone_at + 30}, 0, nullptr);
    expect(steam_turns(close) == 1 && close.options.z == 1 && steam_turns(behind) == 1 && behind.options.z == 0 && steam_turns(tiny) == 0 && tiny.options.z == 0 && steam_turns(wakes) == 1 &&
               wakes.plumes[0].shape.y == 0, "far away: no turn and nothing to draw; close by but behind one's back: a turn, nothing to draw; 40 m before it shows: a turn");
    // Its light from before it slept counts no more, neither that of long ago nor what has never been written.
    steam_remember(past, close, air_lit({}, lamps.light, lamps.scene()));
    const float remembers = asked({0, 1, 5}, 0, &past).plumes[0].more.z;
    steam_remember(past, tiny, air_lit({}, lamps.light, lamps.scene()));
    const float anew = asked({0, 1, 5}, 0, &past).plumes[0].more.z, believes = asked({0, 1, 5}, 0, &past, kBreakSteamWakesOld).plumes[0].more.z;
    expect(remembers == 48 && anew == 1 && believes > 1, text("far away: remembers %.0f frames, after sleeping %.0f; if it believes its old light (850) %.0f", remembers, anew, believes));

    // Somebody who was where it sleeps comes up to it for a second. Is it as good as if it had never slept?
    const auto comes = [&](float from, uint32_t mistake) {
        CpuSteam steam(&lamps.box);
        const FogSettings air = {.forward = 0.6f, .mistake = mistake};
        const std::vector<Plume> there = {{{0.3f, 0.6f, -6.5f}, 0.15f, 1.8f, 6, 0.5f}};
        ViewRays v;
        CpuImage hdr;
        uint32_t frame = 0;
        const auto look = [&](float away) {
            v = view_of({.position = {0.3f, 1.5f, -6.5f + away}, .fov_y = 60}, kPicture);
            CpuGBuffer g = gbuffer_of(lamps, v);
            hdr = filled(kPicture, 0);
            steam.draw(g, hdr, nullptr, lamps.scene(), v, lamps.light, frame++, 1, there, {.amount = 1}, air);
        };
        for (int i = 0; i < 20; ++i) look(1.5f);
        for (int i = 0; i < 5; ++i) look(from);              // it sleeps, or it does not
        for (int i = 0; i < 60; ++i) look(1.5f + static_cast<float>(59 - i) * 0.05f);       // both arrive in the same way
        double wrong = 0, light = 0;
        for (uint32_t y = 0; y < kPicture.height; y += 2) {
            for (uint32_t x = 0; x < kPicture.width; x += 2) {
                const dvec3 ray = ray_of(v, x, y), d = glm::normalize(ray);
                const double right = through_air({.plumes = there, .clock = 1}, dvec3(v.camera), d, seen(lamps, v, ray), lamps_in(lamps, air, d), 400).light.r;
                wrong += std::pow(hdr.pixels[size_t{y} * kPicture.width + x].r - right, 2), light += right * right;
            }
        }
        return std::sqrt(wrong / light);
    };
    const double never_away = comes(1.5f, 0), slept = comes(gone_at + 50, 0);
    expect(slept < 1.1 * never_away, text("far away: back after sleeping %.1f %% off, never away %.1f %%", 100 * slept, 100 * never_away));
}

// ---- Harmless whatever comes ------------------------------------------------------------------

void bounds()
{
    std::vector<Plume> read;
    uint32_t line = 0;
    expect(parse_plumes("# steam\n0 1 2  0.1 1 5 0.4 # a pot\r\n\n-3,1.25,-4,0.2,2,3,0\n", read, line) && read.size() == 2 && read[1].base.x == -3 && read[1].speed == 0,
           "a file with two plumes");
    expect(parse_plumes("0 1 2 0.1 1 5 0.4 0.3 -0.2", read, line) && read.size() == 1 && read[0].lean == glm::vec2(0.3f, -0.2f), "one that leans");
    expect(parse_plumes("", read, line) && read.empty(), "an empty file");
    read = kPot;
    std::string many;
    for (int i = 0; i < 9; ++i) many += "0 0 0 1 1 1 1\n";
    for (const std::string& bad : {std::string("0 1 2 0.1 1 5"), std::string("0 1 2 0.1 1 5 0.4 7"), std::string("0 1 2 0.1 1 5 0.4 0 0 1"), std::string("0 1 2 0.1 1 5 0.4 9 9"), std::string("\n0 1 2 0.1 one 5 0.4"), std::string("0 1 2 0 1 5 0.4"),
                                   std::string("nan 1 2 0.1 1 5 0.4"), std::string("0 1 2 0.1 1 -5 0.4"), std::string("0 1 2 0.1 1 inf 0.4"), std::string("1e9 1 2 0.1 1 5 0.4"), many}) {
        if (!parse_plumes(bad, read, line) && line > 0 && read.size() == 1) continue;
        expect(false, "not noticed: " + bad.substr(0, 40));
    }

    constexpr float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    bool plain = true;
    const Plume shapes[] = {{{0, 1, 0}, 0.01f, 100, 1000, 20}, {{0, -50, 0}, 10, 100, 1000, 0}, {{1e5f, 1e5f, 1e5f}, 1, 1, 1, 1}, {{0, 1.6f, 0}, 10, 0.05f, 5, 1}};
    for (const Plume& shape : shapes) {
        for (const CameraPose& pose : {CameraPose{.position = {0, 1.6f, 0}}, {.position = {0, 1.6f, 0}, .pitch = 90}, {.position = {0, 0, 0}, .pitch = -90}, {.position = {5, 1.62f, 0}, .yaw = 90}}) {
            for (const float amount : {1.0f, inf, nan, -1.0f}) {
                World w;
                w.sky = uniform_sky();
                w.light.sun_light = {5, 5, 5, 1};
                const ViewRays v = view_of(pose, {17, 9});
                CpuGBuffer g = gbuffer_of(w, v);
                CpuSteam steam(&w.box);
                CpuImage hdr = filled({17, 9}, 0.5f);
                steam.draw(g, hdr, nullptr, w.scene(), v, w.light, 0, 1e9, std::vector<Plume>(8, shape), {.amount = amount}, {.lamps = 1000});
                for (const glm::vec4& c : hdr.pixels) plain = plain && c.r >= 0 && c.r < 100 && c.g >= 0 && c.b >= 0;
            }
        }
    }
    expect(plain, "tall, wide, flat, far away, from inside, straight up and down, damaged amounts");
}

}   // namespace

int main()
{
    noise_is_noise();
    hides();
    shines();
    remembers();
    turns();
    far_away();
    const Error stands = walking_past(0), walks = walking_past(1.4), remembers_all = walking_past(1.4, 154);
    expect(walks.rms < 0.15, text("walking past: %.1f %% off (all together %+.1f %%), standing %.1f %%", 100 * walks.rms, 100 * walks.mean, 100 * stands.rms));
    expect(remembers_all.rms > 2 * walks.rms, text("light turned towards where one was (154): %.1f %% off", 100 * remembers_all.rms));
    for (const Change& c : changes(open_sun(), {.forward = 0.3f})) {
        const double left = old_light_left(c, 0), left_171 = old_light_left(c, kBreakOldLight);
        expect(left == 0 && left_171 > 0.5, text("%s: %.0f %% of the old light left, %.0f %% if nobody notices (171)", c.what, 100 * left, 100 * left_171));
    }
    const Plume& pot = kPot[0];
    expect(steam_memory(pot, {0, 1.5f, 2}, {0, 1.5f, 2}, 48) == 48 && steam_memory(pot, {0, 1.5f, 2}, {1, 1.5f, 1}, 48) == 4 &&
               steam_memory(pot, {0, 1.5f, 2}, {0.025f, 1.5f, 2}, 48) < 12 && steam_memory(pot, pot.base, pot.base, 48) >= 4,
           "memory by movement");
    bounds();
    expect(CpuImage::faults == 0, text("%u accesses outside an image", CpuImage::faults.load()));
    std::printf("%s\n", g_failures == 0 ? "steam ok" : "steam WRONG");
    return g_failures == 0 ? 0 : 1;
}
