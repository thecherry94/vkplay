// Tests the fog (base/fog.h) without a GPU. The world is a single box, so
// that everything can also be calculated in another way: by adding up the
// light along the way in small steps, in double precision.
// Every deliberate mistake must be noticed by the test it is listed with.
#include "base/camera.h"
#include "base/environment.h"
#include "base/fog.h"
#include "base/tests/environment_mirror.h"
#include "base/tests/fog_on_cpu.h"

#include <cstdio>
#include <functional>
#include <limits>
#include <string>
#include <vector>

namespace {

using glm::dvec2;
using glm::dvec3;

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

constexpr VkExtent2D kPicture = {64, 36};
constexpr double kPi = 3.14159265358979323846, kHorizon = 10000;   // kFarthest in fog.slang

struct Box {
    glm::vec4 lo = glm::vec4(1e9f), hi = glm::vec4(1e9f);   // nothing
};

bool blocked(const Box& box, dvec3 p, dvec3 d)
{
    double in = 0, out = 1e30;
    for (int i = 0; i < 3; ++i) {
        const double a = (box.lo[i] - p[i]) / d[i], b = (box.hi[i] - p[i]) / d[i];
        in = std::max(in, std::min(a, b));
        out = std::min(out, std::max(a, b));
    }
    return in < out;
}

struct World {
    Box box;
    EnvironmentData sky;                    // empty: black
    PathLight light = {.to_sun = {0, 1, 0, 0}, .sun_light = {0, 0, 0, 1}};
    // How far one sees along a ray, in metres; kHorizon or more: the sky.
    std::function<double(dvec3 from, dvec3 direction)> distance = [](dvec3, dvec3) { return 1e9; };
    std::vector<LightTriangle> lamps;       // all chosen equally often
    std::vector<LightSlot> table;

    PathScene scene() const
    {
        const auto at = [](const auto& table) { return reinterpret_cast<VkDeviceAddress>(table.data()); };
        PathScene s;
        if (sky.size.x > 0) s.environment = {at(sky.texels), at(sky.rows), at(sky.columns), sky.size, sky.params};
        if (!lamps.empty()) s.lights = {.lights = at(lamps), .table = at(table), .count = uint32_t(lamps.size())};
        return s;
    }
};

ViewRays view_of(const CameraPose& pose, VkExtent2D extent)
{
    return view_rays(camera_view(pose), camera_projection(pose.fov_y, float(extent.width) / float(extent.height)), pose.position, extent);
}

// Through the centre of a pixel, not of length 1.
dvec3 ray_of(const ViewRays& v, uint32_t x, uint32_t y)
{
    const dvec2 at = {2 * (x + 0.5) / v.size.x - 1, 2 * (y + 0.5) / v.size.y - 1};
    return dvec3(v.forward) + at.x * dvec3(v.right) + at.y * dvec3(v.down);
}

double seen(const World& w, const ViewRays& v, dvec3 ray) { return std::min(w.distance(dvec3(v.camera), glm::normalize(ray)), kHorizon); }

CpuGBuffer gbuffer_of(const World& w, const ViewRays& v)
{
    CpuGBuffer g({v.size.x, v.size.y});
    for (uint32_t y = 0; y < v.size.y; ++y) {
        for (uint32_t x = 0; x < v.size.x; ++x) {
            const dvec3 ray = ray_of(v, x, y);
            const double t = seen(w, v, ray);
            g.depth.pixels[y * v.size.x + x] = glm::vec4(t >= kHorizon ? 0.0f : float(v.camera.w * glm::length(ray) / t));
        }
    }
    return g;
}

double phase(double g, double cosine) { return (1 - g * g) / (4 * kPi * std::pow(1 + g * g - 2 * g * cosine, 1.5)); }

// What a pixel must show in front of a surface of brightness 1, in small
// steps. `arriving`: the light turned towards the camera at a place.
struct Seen {
    double clear = 1;                       // of the surface
    dvec3 light = dvec3(0);
};
Seen by_steps(const FogSettings& s, dvec3 from, dvec3 d, double length, const std::function<dvec3(dvec3)>& arriving, int steps = 1000)
{
    Seen out;
    double depth = 0;
    // The steps get longer with distance: 10 km of haze begin with the first metre.
    const auto at = [&](double u) { return length * u * u; };
    for (int i = 0; i < steps; ++i) {
        const double a = at(double(i) / steps), b = at((i + 1.0) / steps);
        const dvec3 p = from + d * (0.5 * (a + b));
        const double here = s.density * std::exp(-p.y / s.height) * (b - a);
        out.light += arriving(p) * (std::exp(-depth) * (1 - std::exp(-here)));
        depth += here;
        if (depth > 40) break;
    }
    out.clear = std::exp(-depth);
    return out;
}
dvec3 no_light(dvec3) { return dvec3(0); }

// The sun alone: exact at every place.
std::function<dvec3(dvec3)> sun_in(const World& w, const FogSettings& s, dvec3 d)
{
    return [&w, s, d](dvec3 p) {
        const dvec3 to_sun(w.light.to_sun);
        return blocked(w.box, p, to_sun) ? dvec3(0) : dvec3(w.light.sun_light) * phase(s.forward, glm::dot(d, to_sun));
    };
}

CpuImage filled(VkExtent2D extent, float value)
{
    CpuImage image(extent, CpuFormat::Half);
    for (glm::vec4& p : image.pixels) p = glm::vec4(value, value, value, 1);
    return image;
}

struct Error {
    double worst = 0, rms = 0;
    double mean = 0;            // of all pixels together, in which noise averages out
    double brightest = 0;       // light there is to be found
};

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

// ---- What shines ------------------------------------------------------------------

EnvironmentData uniform_sky()
{
    EnvironmentData e;
    expect(environment_build("white", 64, 32, std::vector<glm::vec3>(64 * 32, glm::vec3(1)), e), "a white sky can be built");
    return e;
}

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

// A square lamp of even light, as two triangles.
struct Square {
    dvec3 corner, a, b, light;
};
const Square kSquares[] = {
    {{-2.6, 3.0, -9.0}, {0.6, 0, 0}, {0, 0.1, 0.6}, {8, 8, 6}},             // below a ceiling
    {{2.6, 0.8, -6.0}, {0, 1.6, 0}, {0.05, 0, 0.25}, {12, 1, 4}},           // an upright neon sign
};

// The two lamps, and a board that throws the shadow of the sign.
World lamp_world()
{
    World w;
    w.box = {glm::vec4(0.8f, 0, -9, 0), glm::vec4(1.0f, 2.6f, -4, 0)};
    for (const Square& q : kSquares) {
        const float density = float(1 / (std::size(kSquares) * glm::length(glm::cross(q.a, q.b))));
        const glm::vec3 far_corner = q.corner + q.a + q.b;
        w.lamps.push_back({.corner = q.corner, .density = density, .edge1 = q.a, .edge2 = q.b, .light = q.light});
        w.lamps.push_back({.corner = far_corner, .density = density, .edge1 = -q.a, .edge2 = -q.b, .light = q.light});
    }
    w.table.assign(w.lamps.size(), {.own = 1, .other = 0});
    w.distance = [](dvec3 p, dvec3 d) {
        double t = std::min(d.y < 0 ? -p.y / d.y : 1e9, d.z < 0 ? (-20 - p.z) / d.z : 1e9);
        for (const Square& q : kSquares) {                                  // they are seen, too
            const dvec3 n = glm::cross(q.a, q.b);
            const double s = glm::dot(q.corner - p, n) / glm::dot(d, n);
            const dvec3 at = p + s * d - q.corner;
            const double u = glm::dot(at, q.a) / glm::dot(q.a, q.a), v = glm::dot(at, q.b) / glm::dot(q.b, q.b);
            if (s > 0 && u >= 0 && u <= 1 && v >= 0 && v <= 1) t = std::min(t, s);
        }
        return t;
    };
    return w;
}

// The light of all lamps at a place, turned towards the camera: added up over
// small pieces of them.
std::function<dvec3(dvec3)> lamps_in(const World& w, const FogSettings& s, dvec3 d)
{
    return [&w, s, d](dvec3 p) {
        constexpr int kPieces = 8;
        dvec3 sum(0);
        for (const Square& q : kSquares) {
            const dvec3 n = glm::cross(q.a, q.b) / double(kPieces * kPieces);   // as long as a piece is large
            for (int i = 0; i < kPieces * kPieces; ++i) {
                const dvec3 to = q.corner + q.a * ((i % kPieces + 0.5) / kPieces) + q.b * ((i / kPieces + 0.5) / kPieces) - p;
                double in = 0, out = 1;
                for (int k = 0; k < 3; ++k) {
                    const double a = (w.box.lo[k] - p[k]) / to[k], b = (w.box.hi[k] - p[k]) / to[k];
                    in = std::max(in, std::min(a, b));
                    out = std::min(out, std::max(a, b));
                }
                if (in < out) continue;
                const double r2 = glm::dot(to, to), r = std::sqrt(r2);
                sum += q.light * (std::abs(glm::dot(to, n)) / (r * r2) * phase(s.forward, glm::dot(d, to) / r));
            }
        }
        return sum;
    };
}

// Fog lit by those lamps alone. The exact light is calculated once.
class LampPicture {
public:
    static constexpr VkExtent2D kSize = {48, 28};
    static constexpr FogSettings kFog = {.density = 0.05f, .height = 10, .forward = 0.5f, .frames = 1, .passes = 0};
    LampPicture() : world(lamp_world()), view(view_of({.position = {0, 1.7f, 2}}, kSize))
    {
        for (uint32_t y = 1; y < kSize.height; y += 2) {        // the pixels that the fog looks at
            for (uint32_t x = 1; x < kSize.width; x += 2) {
                const dvec3 ray = ray_of(view, x, y), d = glm::normalize(ray);
                right.push_back(by_steps(kFog, dvec3(view.camera), d, seen(world, view, ray), lamps_in(world, kFog, d)).light);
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

    lamps();
    bounds();
    expect(CpuImage::faults == 0, text("%u accesses outside an image", CpuImage::faults.load()));
    std::printf("%s\n", g_failures == 0 ? "fog ok" : "fog WRONG");
    return g_failures == 0 ? 0 : 1;
}
