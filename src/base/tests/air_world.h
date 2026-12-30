// The world in which test_fog and test_steam check light in the air: one box
// that throws a shadow, whatever one likes to see, and two lamps. What the
// shaders must find there is calculated in another way, by adding up the
// light along the way in small steps, in double precision.
#pragma once

#include "base/camera.h"
#include "base/environment.h"
#include "base/fog.h"
#include "base/tests/environment_mirror.h"
#include "base/tests/fog_on_cpu.h"

#include <cstdio>
#include <functional>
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
    LightRegionsData regions;               // empty: the same table everywhere
    uint32_t by_region = 2;                 // LightListRef::by_region, where there are any

    PathScene scene() const
    {
        const auto at = [](const auto& table) { return reinterpret_cast<VkDeviceAddress>(table.data()); };
        PathScene s;
        if (sky.size.x > 0) s.environment = {at(sky.texels), at(sky.rows), at(sky.columns), sky.size, sky.params};
        if (!lamps.empty()) s.lights = {.lights = at(lamps), .table = at(table), .count = uint32_t(lamps.size())};
        if (!regions.slots.empty()) {
            regions_ref = light_regions_ref(regions, at(regions.groups), at(regions.group_of), at(regions.members), at(regions.slots), at(regions.arrives));
            s.lights.regions = reinterpret_cast<VkDeviceAddress>(&regions_ref), s.lights.by_region = by_region;
        }
        return s;
    }

private:
    mutable LightRegionsRef regions_ref;    // for shaders, who follow an address to it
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
    if (s.room.w > 0) steps *= 8;           // where a hall ends, a step is in it or not
    // The steps get longer with distance: 10 km of haze begin with the first metre.
    const auto at = [&](double u) { return length * u * u; };
    for (int i = 0; i < steps; ++i) {
        const double a = at(double(i) / steps), b = at((i + 1.0) / steps);
        const dvec3 p = from + d * (0.5 * (a + b));
        const dvec3 off = p - dvec3(s.room), axis = dvec3(s.room_axis);
        const bool air = !(s.room.w > 0) || (std::abs(glm::dot(off, axis)) < s.room_axis.w && glm::length(off - glm::dot(off, axis) * axis) < s.room.w);
        const double here = !air ? 0.0 : s.density * (s.room.w > 0 ? 1.0 : std::exp(-p.y / s.height)) * (b - a);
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

EnvironmentData uniform_sky()
{
    static const EnvironmentData white = [] {
        EnvironmentData e;
        expect(environment_build("white", 64, 32, std::vector<glm::vec3>(64 * 32, glm::vec3(1)), e), "a white sky can be built");
        return e;
    }();
    return white;
}

struct Error {
    double worst = 0, rms = 0;
    double mean = 0;            // of all pixels together, in which noise averages out
    double brightest = 0;       // light there is to be found
};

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
// small pieces of them. lens: how much more of it if it comes from straight ahead.
std::function<dvec3(dvec3)> lamps_in(const World& w, const FogSettings& s, dvec3 d, double lens = 0)
{
    return [&w, s, d, lens](dvec3 p) {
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
                sum += q.light * (std::abs(glm::dot(to, n)) / (r * r2) * phase(s.forward, glm::dot(d, to) / r) * (1 + lens * glm::dot(d, to) / r));
            }
        }
        return sum;
    };
}

// The light changes between two frames in every way a switch can change it:
// how, and the world and settings before and after.
struct Change {
    const char* what;
    World before, after;
    FogSettings air_before, air_after;
};
std::vector<Change> changes(const World& w, const FogSettings& s)
{
    std::vector<Change> all;
    const auto add = [&](const char* what) -> Change& { return all.emplace_back(Change{what, w, w, s, s}); };
    add("the sun goes out").after.light.sun_light = {0, 0, 0, 1};
    add("the sun jumps").after.light.to_sun = glm::vec4(glm::normalize(glm::vec3(1, 1, -1)), 0);
    add("the sky is another one").after.sky = uniform_sky();
    add("the sky gets darker").before.sky = uniform_sky();
    all.back().after = all.back().before;
    all.back().after.light.sun_light.w = 0.2f;
    add("the lamps go out").before.lamps = lamp_world().lamps;
    all.back().before.table = lamp_world().table;
    all.back().after = all.back().before;
    all.back().air_after.lamps = 0;
    add("light keeps its direction less").air_after.forward = -0.5f;
    return all;
}

}   // namespace
