// Tests the fog (base/fog.h) without a GPU, in the world of air_world.h.
// Every deliberate mistake must be noticed by the test it is listed with.
#include "base/tests/air_world.h"

#include <cstdlib>
#include <limits>

namespace {

constexpr VkExtent2D kPicture = {64, 36};

// The fog's picture after `frames` frames of a still camera, the mean of the
// last `averaged`, against the steps.
Error error_of(const World& w, const CameraPose& pose, const FogSettings& s, uint32_t frames, uint32_t averaged, float surface,
               const std::function<std::function<dvec3(dvec3)>(dvec3)>& arriving, VkExtent2D extent = kPicture)
{
    const ViewRays v = view_of(pose, extent);
    CpuGBuffer g = gbuffer_of(w, v);
    CpuFog fog(extent, &w.box);
    std::vector<dvec3> sum(size_t{extent.width} * extent.height, dvec3(0));
    for (uint32_t f = 0; f < frames; ++f) {
        CpuImage hdr = filled(extent, surface);
        fog.draw(g, hdr, w.scene(), v, w.light, f, s);
        if (f + averaged < frames) continue;
        for (size_t i = 0; i < sum.size(); ++i) sum[i] += dvec3(hdr.pixels[i]) / double(averaged);
    }
    Error e;
    dvec3 together(0);
    for (uint32_t y = 0; y < extent.height; ++y) {
        for (uint32_t x = 0; x < extent.width; ++x) {
            const dvec3 ray = ray_of(v, x, y), d = glm::normalize(ray);
            const Seen right = by_steps(s, dvec3(v.camera), d, seen(w, v, ray), arriving(d));
            e.brightest = std::max({e.brightest, right.light.r, right.light.g, right.light.b});
            const dvec3 signed_off = sum[size_t{y} * extent.width + x] - (right.light + right.clear * double(surface)), off = glm::abs(signed_off);
            together += signed_off / double(sum.size());
            const double most = std::max({off.r, off.g, off.b});
            if (!(most <= e.worst)) e.worst = most;     // NaN too
            e.rms += most * most;
        }
    }
    e.rms = std::sqrt(e.rms / double(sum.size()));
    e.mean = std::max({std::abs(together.r), std::abs(together.g), std::abs(together.b)});
    return e;
}

// ---- What hides -----------------------------------------------------------------

double hidden_wrongly(uint32_t mistake)
{
    double worst = 0;
    const FogSettings fogs[] = {{.density = 0.02f, .height = 8}, {.density = 0.5f, .height = 1}, {.density = 0.001f, .height = 1000}, {.density = 0.1f, .height = 0.3f}};
    for (FogSettings s : fogs) {
        s.mistake = mistake;
        for (const float up : {-80.0f, -20.0f, 0.0f, 20.0f, 80.0f}) {
            for (const float height : {0.3f, 2.0f, 40.0f}) {
                World w;
                // A ground at height 0 and a wall 60 m away, 30 m high.
                w.distance = [](dvec3 p, dvec3 d) {
                    const double ground = d.y < 0 ? -p.y / d.y : 1e9, wall = d.z < 0 ? -60 / d.z : 1e9;
                    return std::min(ground, p.y + d.y * wall < 30 ? wall : 1e9);
                };
                const Error e = error_of(w, {.position = {0, height, 0}, .pitch = up}, s, 1, 1, 1.0f, [](dvec3) { return no_light; }, {16, 9});
                if (!(e.worst <= worst)) worst = e.worst;
            }
        }
    }
    return worst;
}

// Fog in a hall and none outside, looked at from in there, from beside it, through its mouth and across its rim. hides: what it hides, exact for each pixel; lit: the light of a sun in it, over the
// whole picture, since at the rim a coarse pixel of the fog stands for four that see more of it or less.
struct InAHall {
    double hides = 0, lit = 0;
};
InAHall wrong_in_a_hall(uint32_t mistake)
{
    const glm::vec3 axis = glm::normalize(glm::vec3(0.4f, 0.1f, -1));
    const FogSettings s = {.density = 0.02f, .height = 5, .forward = 0.3f, .passes = 0, .room = {3, 4, -40, 12}, .room_axis = glm::vec4(axis, 25), .mistake = mistake};
    InAHall wrong;
    const CameraPose poses[] = {{.position = {3, 4, -40}}, {.position = {3, 4, -40}, .yaw = 90, .pitch = 30}, {.position = {0, 2, 20}}, {.position = {60, 10, -40}, .yaw = 90}, {.position = glm::vec3(s.room) - 60.0f * axis, .yaw = -21.8f, .pitch = 5.3f}};
    for (const CameraPose& pose : poses) {
        World w;
        w.distance = [](dvec3 p, dvec3 d) { return d.y < 0 ? (-12 - p.y) / d.y : 300 / std::max(-d.z, 1e-3); };
        wrong.hides = std::max(wrong.hides, error_of(w, pose, s, 1, 1, 1.0f, [](dvec3) { return no_light; }, {16, 9}).worst);
        w.light.to_sun = glm::vec4(glm::normalize(glm::vec3(0.3f, 0.5f, -0.8f)), 0);
        w.light.sun_light = {3, 2, 1, 0};
        wrong.lit = std::max(wrong.lit, error_of(w, pose, s, 3, 1, 0.0f, [&](dvec3 d) { return sun_in(w, s, d); }, {64, 36}).mean);
    }
    return wrong;
}

// ---- What shines ------------------------------------------------------------------

// White fog in white light, in front of white things: nothing to be seen.
double furnace(float forward)
{
    static World w;
    if (w.sky.size.x == 0) w.sky = uniform_sky();
    w.distance = [](dvec3 p, dvec3 d) { return d.y < 0 ? -p.y / d.y : 1e9; };
    const FogSettings s = {.density = 0.05f, .forward = forward, .frames = 1, .passes = 0};
    return error_of(w, {.position = {0, 2, 0}}, s, 400, 400, 1.0f, [](dvec3) { return [](dvec3) { return dvec3(1); }; }, {16, 10}).mean;
}

Error sun_alone(uint32_t mistake)
{
    World w;
    w.light.to_sun = glm::vec4(glm::normalize(glm::vec3(0.3f, 0.5f, -0.8f)), 0);
    w.light.sun_light = {3, 2, 1, 0};
    w.distance = [](dvec3 p, dvec3 d) { return d.y < 0 ? -p.y / d.y : 25 / std::max(-d.z, 1e-3); };
    // Without a blur, which has fewer neighbours to one side at the picture's border.
    const FogSettings s = {.density = 0.03f, .forward = 0.7f, .passes = 0, .mistake = mistake};
    return error_of(w, {.position = {0, 2, 0}, .yaw = -20, .pitch = 25, .fov_y = 11}, s, 3, 1, 0.0f, [&](dvec3 d) { return sun_in(w, s, d); });
}

// The computed sky, seen from below a roof without end, or without a roof.
// The mean over the picture: its pixels are noisy.
double sky_wrong_by(bool roof)
{
    World w;
    if (!environment_build_sky(w.sky)) return 1e9;
    if (roof) w.box = {glm::vec4(-1e6f, 5, -1e6f, 0), glm::vec4(1e6f, 6, 1e6f, 0)};
    w.distance = [](dvec3, dvec3) { return 10.0; };
    const FogSettings s = {.density = 0.1f, .forward = 0.6f, .frames = 1, .passes = 0};
    const VkExtent2D extent = {8, 8};
    const ViewRays v = view_of({.position = {0, 2, 0}, .pitch = -10}, extent);
    CpuGBuffer g = gbuffer_of(w, v);
    CpuFog fog(extent, &w.box);
    dvec3 found(0), right(0);
    constexpr uint32_t kFrames = 20000;
    for (uint32_t f = 0; f < kFrames; ++f) {
        CpuImage hdr = filled(extent, 0);
        fog.draw(g, hdr, w.scene(), v, w.light, f, s);
        for (const glm::vec4& p : hdr.pixels) found += dvec3(p) / double(kFrames) / 64.0;
    }
    for (uint32_t i = 0; i < 64; ++i) {
        const dvec3 d = glm::normalize(ray_of(v, i % 8, i / 8));
        dvec3 arriving(0);
        constexpr int kRows = 180;
        for (int row = roof ? kRows / 2 : 0; row < kRows; ++row) {
            for (int column = 0; column < 2 * kRows; ++column) {
                const double down = kPi * (row + 0.5) / kRows, around = kPi * (column + 0.5) / kRows;
                const dvec3 l(std::sin(down) * std::cos(around), std::cos(down), std::sin(down) * std::sin(around));
                arriving += dvec3(mirror::environment_light(w.sky, glm::vec3(l))) * (phase(0.6, glm::dot(d, l)) * std::sin(down) * kPi * kPi / kRows / kRows);
            }
        }
        const double hidden = 1 - by_steps(s, dvec3(v.camera), d, 10, no_light).clear;
        right += arriving * hidden / 64.0;
    }
    return glm::length(found - right) / glm::length(right);
}

// ---- Beams --------------------------------------------------------------------------

// A roof with an edge: to its left the sun falls in. A thin pillar close to
// the camera, a wall far behind.
World beam_world()
{
    World w;
    w.light.to_sun = glm::vec4(glm::normalize(glm::vec3(-0.5f, 1.0f, 0.2f)), 0);
    w.light.sun_light = {10, 10, 10, 0};
    w.box = {glm::vec4(0, 6, -100, 0), glm::vec4(200, 6.5f, 100, 0)};
    w.distance = [](dvec3 p, dvec3 d) {
        const double pillar = d.z < 0 ? (-3 - p.z) / d.z : 1e9, x = p.x + d.x * pillar;
        if (std::abs(x + 0.4) < 0.3) return pillar;
        const double ground = d.y < 0 ? -p.y / d.y : 1e9, wall = d.z < 0 ? (-30 - p.z) / d.z : 1e9;
        return std::min(ground, wall);
    };
    return w;
}
// Less blur than usual: in so small a picture each step is 15 to 30 times as wide.
constexpr FogSettings kBeamFog = {.density = 0.04f, .height = 12, .forward = 0.3f, .frames = 16, .passes = 2};
const CameraPose kBeamPose = {.position = {1, 1.7f, 4}, .pitch = 4};

Error beams(FogSettings s, uint32_t frames, uint32_t averaged)
{
    const World w = beam_world();
    return error_of(w, kBeamPose, s, frames, averaged, 0.0f, [&](dvec3 d) { return sun_in(w, s, d); });
}

// The camera walks sideways; how wrong is the last picture? With `cut` it
// stands at the end of the walk and has just come from somewhere else.
double walking(uint32_t mistake, float step, uint32_t frames)
{
    const World w = beam_world();
    FogSettings s = kBeamFog;
    s.mistake = mistake;
    CpuFog fog(kPicture, &w.box);
    CameraPose pose = kBeamPose;
    CpuImage hdr;
    ViewRays v;
    for (uint32_t f = 0; f < frames; ++f) {
        pose.position.x = kBeamPose.position.x - step * float(frames - 1 - f);
        pose.yaw = 20 * step * float(frames - 1 - f);
        v = view_of(pose, kPicture);
        CpuGBuffer g = gbuffer_of(w, v);
        hdr = filled(kPicture, 0);
        fog.draw(g, hdr, w.scene(), v, w.light, f, s);
    }
    double rms = 0;
    for (uint32_t y = 0; y < kPicture.height; ++y) {
        for (uint32_t x = 0; x < kPicture.width; ++x) {
            const dvec3 ray = ray_of(v, x, y), d = glm::normalize(ray);
            const double off = hdr.pixels[size_t{y} * kPicture.width + x].r - by_steps(s, dvec3(v.camera), d, seen(w, v, ray), sun_in(w, s, d)).light.r;
            rms += off * off;
        }
    }
    return std::sqrt(rms / (kPicture.width * kPicture.height));
}

// What a mean over many frames shows, as a share of what the same rays show
// without a mean: 1, unless light is lost each time the mean is stored.
double kept_by_the_mean()
{
    const World w = beam_world();
    const ViewRays v = view_of(kBeamPose, kPicture);
    CpuGBuffer g = gbuffer_of(w, v);
    double light[2] = {};
    for (const bool remembers : {false, true}) {
        FogSettings s = kBeamFog;
        s.frames = remembers ? kMaxFogFrames : 1;
        s.passes = 0;
        CpuFog fog(kPicture, &w.box);
        for (uint32_t f = 0; f < 400; ++f) {
            CpuImage hdr = filled(kPicture, 0);
            fog.draw(g, hdr, w.scene(), v, w.light, f, s);
            if (f < 144) continue;                      // until then it still grows
            for (const glm::vec4& p : hdr.pixels) light[remembers] += p.r;
        }
    }
    return light[1] / light[0];
}

// How much a picture that stands still changes from one frame to the next, as
// a share of its light.
double restless(FogSettings s)
{
    const World w = beam_world();
    const ViewRays v = view_of(kBeamPose, kPicture);
    CpuGBuffer g = gbuffer_of(w, v);
    CpuFog fog(kPicture, &w.box);
    CpuImage before, now;
    double change = 0, light = 0;
    for (uint32_t f = 0; f < 72; ++f) {
        before = now;
        now = filled(kPicture, 0);
        fog.draw(g, now, w.scene(), v, w.light, f, s);
        if (f < 64) continue;
        for (size_t i = 0; i < now.pixels.size(); ++i) {
            change += std::pow(double(now.pixels[i].r) - double(before.pixels[i].r), 2);
            light += std::pow(double(now.pixels[i].r), 2);
        }
    }
    return std::sqrt(change / light);
}

// Just after a cut the picture is that of a fresh start.
bool cut_leaves_nothing(uint32_t mistake)
{
    const World w = beam_world();
    FogSettings s = kBeamFog;
    s.mistake = mistake;
    CameraPose elsewhere = kBeamPose;
    elsewhere.yaw = 15;     // sees much of the same
    const ViewRays before = view_of(elsewhere, kPicture), after = view_of(kBeamPose, kPicture);
    CpuGBuffer g_before = gbuffer_of(w, before), g_after = gbuffer_of(w, after);
    CpuFog cut(kPicture, &w.box), fresh(kPicture, &w.box);
    CpuImage a = filled(kPicture, 0.5f), b = a, scrap = a;
    for (uint32_t f = 0; f < 5; ++f) cut.draw(g_before, scrap, w.scene(), before, w.light, f, s);
    cut.draw(g_after, a, w.scene(), after, w.light, 0, s);
    fresh.draw(g_after, b, w.scene(), after, w.light, 0, s);
    return a.pixels == b.pixels;
}

// How much of the light that was there before a switch is left in the frame
// after it: 0 if the picture is that of a fresh start, 1 if it is the old one.
double old_light_left(const Change& c, uint32_t mistake)
{
    FogSettings before = c.air_before, after = c.air_after;
    before.mistake = after.mistake = mistake;
    before.passes = after.passes = 0;
    const ViewRays v = view_of(kBeamPose, kPicture);
    CpuGBuffer g = gbuffer_of(c.before, v);
    CpuFog fog(kPicture, &c.before.box), fresh(kPicture, &c.before.box);
    CpuImage was, now = filled(kPicture, 0), right = now;
    for (uint32_t f = 0; f < 20; ++f) {
        was = filled(kPicture, 0);
        fog.draw(g, was, c.before.scene(), v, c.before.light, f, before);
    }
    fog.draw(g, now, c.after.scene(), v, c.after.light, 20, after);
    fresh.draw(g, right, c.after.scene(), v, c.after.light, 20, after);
    double left = 0, all = 0;
    for (size_t i = 0; i < now.pixels.size(); ++i) {
        left += std::abs(double(now.pixels[i].r) - double(right.pixels[i].r));
        all += std::abs(double(was.pixels[i].r) - double(right.pixels[i].r));
    }
    return left / all;
}

// A sun that travels, or gets weaker step by step, must not make the air restless.
// One lamp of several goes out, as a sign with a loose contact does. How much of what it gave the fog is left in the next
// frame, where one looks past it within a metre? The mean of many tries, since one frame is noisy.
double haze_left(uint32_t mistake)
{
    const World before = lamp_world();
    World after = before;
    after.lamps[0].light = after.lamps[1].light = glm::vec3(0);         // the two halves of the first
    const LightTriangle& lamp = before.lamps[0];
    FogSettings s = {.density = 0.05f, .height = 10, .forward = 0.5f, .frames = 16, .passes = 0, .mistake = mistake}, told = s;
    told.switched = glm::vec4(lamp.corner + 0.5f * (lamp.edge1 + lamp.edge2), 3.0f);
    const ViewRays v = view_of({.position = {0, 1.7f, 2}}, kPicture);
    CpuGBuffer g = gbuffer_of(before, v);
    std::vector<size_t> close;
    for (uint32_t i = 0; i < kPicture.width * kPicture.height; ++i) {
        const dvec3 d = glm::normalize(ray_of(v, i % kPicture.width, i / kPicture.width)), to = dvec3(told.switched) - dvec3(v.camera);
        if (glm::length(to - std::max(glm::dot(to, d), 0.0) * d) < 1) close.push_back(i);
    }
    double was = 0, now = 0, right = 0;
    for (uint32_t i = 0; i < 24; ++i) {
        CpuFog fog(kPicture, &before.box), fresh(kPicture, &before.box);
        const auto add = [&](CpuFog& to, const World& w, uint32_t f, const FogSettings& air, double* sum) {
            CpuImage hdr = filled(kPicture, 0);
            to.draw(g, hdr, w.scene(), v, w.light, f, air);
            for (const size_t p : close) *sum += hdr.pixels[p].r;
        };
        double scrap = 0;
        for (uint32_t f = 0; f < 20; ++f) add(fog, before, 100 * i + f, s, f == 19 ? &was : &scrap);
        add(fog, after, 100 * i + 20, told, &now);
        add(fresh, after, 100 * i + 20, told, &right);
    }
    return (now - right) / (was - right);
}

void slow_light()
{
    const auto lit = [](double degrees, float strength) {
        const double a = glm::radians(degrees);
        return AirLit{.light = {.to_sun = {std::cos(a), std::sin(a), 0, 0}, .sun_light = {strength, strength, strength, 1}}, .forward = 0.6f};
    };
    expect(air_memory(lit(30, 3), lit(30, 3), 32) == 32 && air_memory(lit(30, 0), lit(30, 0), 32) == 32 && air_memory({}, {}, 1) == 1, "nothing changes: everything is remembered");
    const uint32_t day = air_memory(lit(30, 3), lit(30.004, 3), 32), minute = air_memory(lit(30, 3), lit(30.1, 3), 32), drag = air_memory(lit(30, 3), lit(31, 3), 32);
    expect(day == 32 && minute > 4 && minute < 16 && drag <= 2, text("the sun moves by 0.004, 0.1 and 1 degree per frame: %u, %u and %u frames", day, minute, drag));
    const uint32_t dims = air_memory(lit(30, 3), lit(30, 2.99f), 32), off = air_memory(lit(30, 3), lit(30, 0), 32);
    expect(dims > 8 && dims < 32 && off == 1, text("it loses 0.3 %% per frame, or goes out: %u and %u frames", dims, off));

    // Dusk by the clock of the day. The sun has 3 % left in red and next to nothing in blue, and loses a tenth of its
    // blue in a frame; the sky, which gives far more, gets a fiftieth darker in ten.
    const auto dusk = [](glm::vec3 sun, float sky) { return AirLit{.light = {.to_sun = {1, 0, 0, 0}, .sun_light = glm::vec4(sun, 1)}, .forward = 0.6f, .sky = sky}; };
    const AirLit before = dusk({30, 4, 0.10f}, 110), now = dusk({29.7f, 3.9f, 0.09f}, 109.8f);
    const uint32_t both = air_memory(before, now, 32), alone = air_memory(before, now, 32, kBreakColoursAlone);
    expect(both > 16 && alone == 1, text("a sun that hardly shines any more: %u frames, %u if each colour is judged by itself (405)", both, alone));
    // It has set, and only the sky changes: slowly by the clock, or at once by hand.
    const uint32_t darker = air_memory(dusk({0, 0, 0}, 30), dusk({0, 0, 0}, 29.4f), 32), unseen = air_memory(dusk({0, 0, 0}, 30), dusk({0, 0, 0}, 29.4f), 32, kBreakColoursAlone);
    const uint32_t switched = air_memory(dusk({0, 0, 0}, 30), dusk({0, 0, 0}, 20), 32);
    expect(darker > 1 && darker < 8 && unseen == 32 && switched == 1, text("the sky loses 2 %% per frame: %u frames (%u with 405); a third at once: %u", darker, unseen, switched));
}

// Along the edges of the pillar, which stands in front of a bright beam.
double edge_error(uint32_t mistake)
{
    World w = beam_world();
    w.box = {glm::vec4(-100, 6, -8, 0), glm::vec4(200, 6.5f, 100, 0)};      // roof over the camera and the pillar, light behind
    FogSettings s = kBeamFog;
    s.density = 0.1f;
    s.mistake = mistake;
    const ViewRays v = view_of(kBeamPose, kPicture);
    CpuGBuffer g = gbuffer_of(w, v);
    CpuFog fog(kPicture, &w.box);
    CpuImage hdr;
    for (uint32_t f = 0; f < 64; ++f) {
        hdr = filled(kPicture, 0);
        fog.draw(g, hdr, w.scene(), v, w.light, f, s);
    }
    double worst = 0;
    for (uint32_t y = 0; y < kPicture.height; ++y) {
        for (uint32_t x = 1; x + 1 < kPicture.width; ++x) {
            const auto far_away = [&](uint32_t c) { return seen(w, v, ray_of(v, c, y)) > 12; };
            if (far_away(x) || (!far_away(x - 1) && !far_away(x + 1))) continue;    // pixels of the pillar at its edge
            const dvec3 ray = ray_of(v, x, y), d = glm::normalize(ray);
            const double right = by_steps(s, dvec3(v.camera), d, seen(w, v, ray), sun_in(w, s, d)).light.r;
            worst = std::max(worst, std::abs(hdr.pixels[size_t{y} * kPicture.width + x].r - right));
        }
    }
    return worst;
}

// ---- Lamps ----------------------------------------------------------------------------

// Fog lit by those lamps alone. The exact light is calculated once.
class LampPicture {
public:
    static constexpr VkExtent2D kSize = {48, 28};
    static constexpr FogSettings kFog = {.density = 0.05f, .height = 10, .forward = 0.5f, .frames = 1, .passes = 0};
    explicit LampPicture(World lit = lamp_world(), float pitch = 0, int steps = 1000) : world(std::move(lit)), view(view_of({.position = {0, 1.7f, 2}, .pitch = pitch}, kSize))
    {
        for (uint32_t y = 1; y < kSize.height; y += 2) {        // the pixels that the fog looks at
            for (uint32_t x = 1; x < kSize.width; x += 2) {
                const dvec3 ray = ray_of(view, x, y), d = glm::normalize(ray);
                right.push_back(by_steps(kFog, dvec3(view.camera), d, seen(world, view, ray), lamps_in(world, kFog, d), steps).light);
                average += right.back().r / (kSize.width * kSize.height / 4);
            }
        }
    }
    struct Off {
        double together;        // too much or too little in all pixels and frames, as a share of the light
        double one_frame;       // rms of a pixel of one frame, the same
    };
    Off off(FogSettings s, uint32_t frames) const
    {
        CpuGBuffer g = gbuffer_of(world, view);
        CpuFog fog(kSize, &world.box);
        double sum = 0, squares = 0;
        for (uint32_t f = 0; f < frames; ++f) {
            CpuImage hdr = filled(kSize, 0);
            fog.draw(g, hdr, world.scene(), view, world.light, f, s);
            size_t i = 0;
            for (uint32_t y = 1; y < kSize.height; y += 2) {
                for (uint32_t x = 1; x < kSize.width; x += 2) {
                    const double wrong = hdr.pixels[size_t{y} * kSize.width + x].r - right[i++].r;
                    sum += wrong;
                    squares += wrong * wrong;
                }
            }
        }
        const double count = double(right.size()) * frames;
        return {sum / count / average, std::sqrt(squares / count) / average};
    }

    World world;
    ViewRays view;
    std::vector<dvec3> right;
    double average = 0;
};

void lamps()
{
    const LampPicture picture;
    FogSettings s = LampPicture::kFog;
    const auto right = picture.off(s, 1000);
    expect(std::abs(right.together) < 0.01, text("lamps bring %.4f on average, the mean of many frames is off by %.2f %%", picture.average, 100 * right.together));
    s.mistake = 134;
    const auto through = picture.off(s, 200);
    expect(std::abs(through.together) > 0.03, text("lamps shine through a board (134): off by %.1f %%", 100 * through.together));
    s.mistake = 136;
    const auto unpaid = picture.off(s, 200);
    expect(std::abs(unpaid.together) > 0.03, text("places chosen by angle are not paid for (136): off by %.1f %%", 100 * unpaid.together));
    s = {.density = s.density, .lamps = 0};
    s.passes = 0;
    expect(std::abs(picture.off(s, 1).together + 1) < 1e-9, "without candidates no lamp lights the fog");
}

// The same two lamps in a town: 600 others are so far away that they light nothing here. Whoever draws from the list of all
// lamps hardly ever finds the two. With regions the fog does, and what it sees is as bright.
void lamps_of_a_town()
{
    World town = lamp_world();
    const size_t close = town.lamps.size();
    for (int i = 0; i < 600; ++i) {
        const double turn = 0.0105 * i;
        const glm::vec3 corner(4000 * std::cos(turn), 3, 4000 * std::sin(turn));
        town.lamps.push_back({.corner = corner, .density = 0, .edge1 = {1, 0, 0}, .edge2 = {0, 1, 0}, .light = {8, 8, 8}});
    }
    LightListData list = {.lights = town.lamps, .table = town.table};
    for (size_t i = 0; i < town.lamps.size(); ++i) {       // all are chosen equally often
        LightTriangle& l = list.lights[i];
        l.density = 2 / (static_cast<float>(town.lamps.size()) * glm::length(glm::cross(l.edge1, l.edge2)));
    }
    town.lamps = list.lights;
    town.table.assign(town.lamps.size(), {.own = 1, .other = 0});
    list.table = town.table;
    const LampPicture before(town);
    town.regions = light_regions_build(list, {-12, 0, -22}, {12, 8, 4});
    const LampPicture now(town);
    FogSettings s = LampPicture::kFog;
    const auto from_all = before.off(s, 60), from_close = now.off(s, 1000);
    expect(!town.regions.slots.empty() && close == 4, "the town has regions");
    expect(std::abs(from_close.together) < 0.01, text("among 600 other lamps the mean of many frames is off by %.2f %%", 100 * from_close.together));
    expect(from_close.one_frame < 0.25 * from_all.one_frame, text("one frame is off by %.0f %%, without regions by %.0f %%", 100 * from_close.one_frame, 100 * from_all.one_frame));
    town.by_region = 1;
    expect(LampPicture(town).off(s, 20).one_frame == before.off(s, 20).one_frame, "where there are few groups only surfaces ask the regions, the fog does what it did");
    town.by_region = 2;
    s.mistake = 461;
    const auto unpaid = now.off(s, 100);
    // The same where one looks between houses into the sky. The line goes on for kilometres, its fog does not.
    town.distance = [](dvec3 p, dvec3 d) { return d.y < 0 ? -p.y / d.y : 1e9; };
    town.regions = light_regions_build(list, {-4100, 0, -4100}, {4100, 40, 4100});      // as far as the other lamps
    const LampPicture sky(town, 22, 20000);
    s.mistake = 0;
    const auto up = sky.off(s, 1000);
    s.mistake = 462;
    const auto far_off = sky.off(s, 100);
    expect(std::abs(up.together) < 0.02, text("towards the sky the mean is off by %.2f %%", 100 * up.together));
    expect(up.one_frame < 0.5 * far_off.one_frame, text("one frame by %.0f %%, with places evenly along the line (462) by %.0f %%", 100 * up.one_frame, 100 * far_off.one_frame));
    expect(std::abs(unpaid.together) > 0.2, text("lamps drawn more often because they are close are not paid for (461): off by %.0f %%", 100 * unpaid.together));
}

// How much noise more candidates save. No test, for the book: test_fog --lamps <frames>
void compare_candidates(uint32_t frames)
{
    const LampPicture picture;
    for (const uint32_t candidates : {1u, 2u, 4u, 8u, 16u, 32u}) {
        FogSettings s = LampPicture::kFog;
        s.lamps = candidates;
        const auto off = picture.off(s, frames);
        std::printf("%2u candidates: one frame off by %.0f %%, the mean by %.3f %%, by chance about %.3f %%\n", candidates, 100 * off.one_frame,
                    100 * off.together, 100 * off.one_frame / std::sqrt(double(picture.right.size()) * frames));
    }
}

// ---- Harmless whatever comes ----------------------------------------------------------

bool plain_numbers(VkExtent2D extent, const CameraPose& pose, const FogSettings& s)
{
    static World w;
    if (w.sky.size.x == 0 && !environment_build_sky(w.sky)) return false;
    w.light.sun_light = {3, 3, 3, 1};
    w.distance = [](dvec3 p, dvec3 d) { return d.y < 0 && p.y > 0 ? -p.y / d.y : 1e9; };
    const ViewRays v = view_of(pose, extent);
    CpuGBuffer g = gbuffer_of(w, v);
    CpuFog fog(extent, &w.box);
    CpuImage hdr;
    for (uint32_t f = 0; f < 4; ++f) {
        hdr = filled(extent, 1);
        fog.draw(g, hdr, w.scene(), v, w.light, f, s);
    }
    for (const glm::vec4& p : hdr.pixels) {
        for (int i = 0; i < 3; ++i) {
            if (!(p[i] >= 0 && p[i] <= 1000)) return false;
        }
    }
    return true;
}

void bounds()
{
    constexpr float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    for (const float x : {inf, -inf, nan, -1.0f, 1e30f}) {
        const FogSettings s = fog_settings_checked({.density = x, .height = x, .forward = x, .frames = 0, .passes = 1000});
        expect(s.density >= 0 && s.density <= 10 && s.height >= 0.1f && s.height <= 1e5f && std::abs(s.forward) <= 0.9f && s.frames == 1 && s.passes == kMaxFogPasses,
               text("settings of %g come within bounds", double(x)));
    }
    // Where the fog asks regions for its lamps, their light is blurred once more.
    const auto passes = [](uint32_t by_region, uint32_t candidates, uint32_t asked, uint32_t mistake = 0) {
        return fog_passes(fog_settings_checked({.passes = asked, .mistake = mistake}), LightListRef{.candidates = candidates, .by_region = by_region});
    };
    expect(passes(1, 8, 3) == 3 && passes(2, 8, 3) == 4 && passes(2, 8, 3, kBreakFogAsInALane) == 3, "among very many lamps the blur has one more pass");
    expect(passes(2, 0, 3) == 3 && passes(2, 8, 0) == 0 && passes(2, 8, kMaxFogPasses) == kMaxFogPasses, "but not without lamps, nor where nobody wants a blur");
    for (const VkExtent2D e : {VkExtent2D{1, 1}, {960, 540}, {1921, 1081}, {7680, 4320}, {16384, 16384}}) {
        for (const bool lamps : {false, true}) {
        const VkExtent2D fog = fog_size(e);
        uint32_t row = 0;
        uint64_t most = 0;
        for (const PathBand& b : fog_bands(fog, lamps)) {
            if (b.first_row != row || b.row_count == 0) row = 0xffffffff;
            else row += b.row_count;
            most = std::max(most, uint64_t{b.row_count} * fog.width * (lamps ? 3 : 2));
        }
        expect(row == fog.height && most <= kMaxPathSegmentsPerDispatch, text("%ux%u: every row once, at most %llu rays at a time", e.width, e.height, static_cast<unsigned long long>(most)));
        }
    }
    bool plain = true;
    for (const VkExtent2D e : {VkExtent2D{1, 1}, {2, 1}, {3, 7}, {17, 9}}) plain = plain && plain_numbers(e, {.position = {0, 2, 0}}, {.density = 0.05f});
    expect(plain, "odd sizes");
    plain = true;
    for (const float height : {-500.0f, 0.0f, 3.0f, 5000.0f}) {
        for (const float up : {-90.0f, -1.0f, 0.0f, 90.0f}) {
            for (const FogSettings s : {FogSettings{.density = 1e-6f, .height = 0.1f}, {.density = 10, .height = 0.1f}, {.density = 10, .height = 1e5f, .forward = 0.9f}, {.density = 0.01f, .forward = -0.9f}}) {
                plain = plain && plain_numbers({16, 9}, {.position = {0, height, 0}, .pitch = up}, s);
            }
        }
    }
    expect(plain, "high up, below the ground, straight up and down, thin and thick");
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc > 2 && std::string(argv[1]) == "--lamps") {
        compare_candidates(static_cast<uint32_t>(std::clamp(std::atoi(argv[2]), 1, 1000000)));
        return 0;
    }
    const double hides = hidden_wrongly(0), hides_130 = hidden_wrongly(130);
    expect(hides < 0.002, text("hides what it must, wrong by %.5f at most", hides));
    expect(hides_130 > 0.05, text("as dense everywhere (130): %.3f", hides_130));

    const InAHall hall = wrong_in_a_hall(0), hall_137 = wrong_in_a_hall(137);
    expect(hall.hides < 0.004, text("fog in a hall and none outside hides what it must, wrong by %.5f at most", hall.hides));
    expect(hall.lit < 0.002, text("and is lit as it must be, wrong by %.5f in the mean", hall.lit));
    expect(hall_137.hides > 0.3 && hall_137.lit > 0.02, text("fog that leaves its hall (137): %.3f, %.4f", hall_137.hides, hall_137.lit));

    for (const float forward : {0.0f, 0.6f, -0.6f}) {
        const double off = furnace(forward);
        expect(off < 0.004, text("white fog in white light is invisible, forward %.1f: off by %.4f", double(forward), off));
    }
    const Error sun = sun_alone(0), sun_131 = sun_alone(131);
    expect(sun.worst < 0.02, text("the sun in open fog, wrong by %.5f at most", sun.worst));
    expect(sun_131.worst > 0.05, text("light turned the wrong way (131): %.3f", sun_131.worst));
    for (const bool roof : {false, true}) {
        const double off = sky_wrong_by(roof);
        expect(off < 0.015, text("the sky%s: %.4f", roof ? " below a roof" : "", off));
    }

    FogSettings raw = kBeamFog;
    raw.frames = 1;
    raw.passes = 0;
    const Error mean = beams(raw, 256, 256), one = beams(raw, 1, 1), calm = beams(kBeamFog, 64, 1);
    expect(mean.rms < 0.005 && mean.mean < 0.001, text("beams of up to %.2f, the mean of many frames: %.4f, all pixels together %.5f", mean.brightest, mean.rms, mean.mean));
    expect(calm.rms < 0.25 * one.rms, text("beams, one frame %.4f, with memory and blur %.4f", one.rms, calm.rms));
    const double kept = kept_by_the_mean();
    expect(std::abs(kept - 1) < 0.003, text("a mean of %u frames keeps %.2f %% of the light", kMaxFogFrames, 100 * kept));
    const double calm_change = restless(kBeamFog), raw_change = restless(raw);
    expect(calm_change < 0.02, text("a still picture changes by %.4f of its light per frame, unfiltered by %.4f", calm_change, raw_change));
    raw.mistake = 134;
    const Error no_shadows = beams(raw, 100, 100);
    expect(no_shadows.rms > 5 * mean.rms, text("nothing throws a shadow (134): %.4f", no_shadows.rms));

    const double walk = walking(0, 0.05f, 40), walk_132 = walking(132, 0.05f, 40);
    expect(walk < 2 * calm.rms, text("walking: %.4f, standing %.4f", walk, calm.rms));
    expect(walk_132 > 1.5 * walk, text("memory that stays where it was (132): %.4f", walk_132));
    const double edges = edge_error(0), edges_133 = edge_error(133);
    expect(edges_133 > 2 * edges, text("edges: %.4f, neighbours with other fog taken for equal (133): %.4f", edges, edges_133));
    expect(cut_leaves_nothing(0), "nothing is left of what was seen before a cut");
    expect(!cut_leaves_nothing(135), "a cut that is not noticed (135) leaves something");

    for (const Change& c : changes(beam_world(), kBeamFog)) {
        const double left = old_light_left(c, 0), left_171 = old_light_left(c, kBreakOldLight);
        expect(left == 0 && left_171 > 0.5, text("%s: %.0f %% of the old light left, %.0f %% if nobody notices (171)", c.what, 100 * left, 100 * left_171));
    }
    slow_light();
    const double haze = haze_left(0), haze_431 = haze_left(kBreakFogNotTold);
    expect(haze < 0.5 * haze_431 && haze_431 > 0.8, text("a lamp goes out: %.0f %% of its haze left in the next frame, %.0f %% if the fog is not told (431)", 100 * haze, 100 * haze_431));

    lamps();
    lamps_of_a_town();
    bounds();
    expect(CpuImage::faults == 0, text("%u accesses outside an image", CpuImage::faults.load()));
    std::printf("%s\n", g_failures == 0 ? "fog ok" : "fog WRONG");
    return g_failures == 0 ? 0 : 1;
}
