// Tests the denoiser's shaders, translated to C++, on a small world that is
// worked out here: a floor that mirrors a little, a wall behind it, a post in
// front. The right light of every pixel is known, noise is added to it, and
// depths, normals and motion are exact: what is wrong afterwards is the fault
// of the filter. Each deliberate mistake must be noticed by the limit it is
// listed with. Needs no GPU.
#include "base/camera.h"
#include "base/motion.h"
#include "base/tests/denoiser_on_cpu.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <limits>
#include <string>
#include <vector>

namespace {

constexpr VkExtent2D kSize = {160, 90};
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

float luminance(glm::vec3 c) { return glm::dot(c, glm::vec3(0.2126f, 0.7152f, 0.0722f)); }

// ---- The world ------------------------------------------------------------------
enum class Thing { Sky, Floor, Wall, Post, Ball };
struct Seen {
    Thing thing = Thing::Sky;
    glm::vec3 position = {}, normal = {};
    float ahead = 0, roughness = 0;
    glm::vec3 diffuse = {}, specular = {};      // the right light
    float mirrored = 0;                         // distance to what is mirrored
    float sun = 0, shade_from = 1;     // share of it that is seen; metres to what hides the rest
    glm::vec3 there = {};              // the place that is mirrored
};

constexpr float kWall = -6, kPost = -1.5f;
constexpr float kBall = 0.7f;                                   // radius; it shows a wall behind the camera, at z = -kWall
const glm::vec3 kBallAt = {0.5f, 1.0f, 0.5f};
constexpr float kSunRadius = 0.0046f, kHalfShadow = 0.8f;       // of the sun, a tangent; of the shadow on the floor, metres

glm::vec3 wall_light(float x, float y)          // stripes, a metre wide, brighter upwards
{
    return glm::vec3(1.0f, 0.9f, 0.7f) * ((std::sin(x * 3.14f) > 0 ? 0.8f : 0.2f) + 0.1f * y);
}

// Two of them can move by themselves.
struct Places {
    float post = kPost, floor = 0;              // z, y
    bool water = false;                         // the floor is so smooth that the denoiser looks through it,
                                                //   and shows stripes that lie: it moves across them
    float slide = 0;                            // how far those stripes have come upwards
    bool rim = false;                           // the wall is seen at a flat angle and shines: its stripes stay, although it slides
    bool ball = false;                          // a polished ball, looked through like the water
    bool operator==(const Places&) const = default;
};

Seen look(glm::vec3 eye, glm::vec3 ray, const Places& places)   // ray advances by 1 along the viewing direction
{
    Seen s;
    float nearest = 1e30f;
    const auto nearer = [&](float t) { return t > 0.1f && t < nearest; };
    if (const float t = (places.floor - eye.y) / ray.y; nearer(t)) {
        const glm::vec3 p = eye + ray * t;
        if (p.z > kWall && std::abs(p.x) < 8) {
            nearest = t;
            // A soft gradient, and what stands behind, mirrored.
            s = {Thing::Floor, p, {0, 1, 0}, t, places.water ? 0.05f : 0.15f, glm::vec3(0.4f + 0.25f * std::sin(p.x) * std::cos(p.z * 0.7f))};
            const float to_wall = (kWall - p.z) / ray.z;
            const glm::vec3 there = p + glm::vec3(ray.x, -ray.y, ray.z) * to_wall;      // the post is left out
            s.specular = there.y < 3 ? wall_light(places.water ? there.y - (places.rim ? 0 : places.slide) : there.x, there.y) : glm::vec3(0.3f, 0.4f, 0.6f);
            s.mirrored = to_wall * glm::length(ray);
            s.there = there;
            s.sun = std::clamp((p.x + 1) / kHalfShadow, 0.0f, 1.0f);
            s.shade_from = kHalfShadow / (2 * kSunRadius);
        }
    }
    if (const float t = (kWall - eye.z) / ray.z; nearer(t)) {
        const glm::vec3 p = eye + ray * t;
        if (p.y < 3 && p.y > 0 && std::abs(p.x) < 8) {
            nearest = t;
            s = {Thing::Wall, p, {0, 0, 1}, t, 0.9f, wall_light(p.x, p.y), glm::vec3(0.3f), 4.0f, 0.0f, 0.1f};
            s.sun = std::fmod(p.x + 100, 0.5f) < 0.25f ? 1.0f : 0.0f;       // bars close in front of it
        }
    }
    if (const float t = (places.post - eye.z) / ray.z; nearer(t)) {
        const glm::vec3 p = eye + ray * t;
        if (std::abs(p.x) < 0.25f && p.y > 0 && p.y < 2) s = {Thing::Post, p, {0, 0, 1}, t, 0.6f, glm::vec3(9.0f, 1.2f, 0.3f), glm::vec3(1.5f), 2.0f, 0.0f};
    }
    if (places.ball) {
        const glm::vec3 from = eye - kBallAt;
        const float a = glm::dot(ray, ray), b = glm::dot(from, ray), c = glm::dot(from, from) - kBall * kBall, root = b * b - a * c;
        if (const float t = root > 0 ? (-b - std::sqrt(root)) / a : 0; nearer(t)) {
            const glm::vec3 p = eye + ray * t, n = (p - kBallAt) / kBall, out = glm::reflect(glm::normalize(ray), n);
            const float way = out.z > 0.05f ? (-kWall - p.z) / out.z : 1e9f;
            s = {Thing::Ball, p, n, t, 0.05f, glm::vec3(0.1f)};
            s.there = p + out * way;
            s.mirrored = way;
            // Wider stripes: a ball shows things small.
            const bool wall = way < 40 && std::abs(s.there.y) < 20;
            s.specular = wall ? wall_light((s.there.y - places.slide) * 0.25f, 0) : glm::vec3(0.3f, 0.4f, 0.6f);
            if (!wall) s.mirrored = 60000;
        }
    }
    return s;
}

struct Frame {
    ViewRays view;
    CpuGBuffer gbuffer{kSize};
    CpuImage diffuse{kSize, CpuFormat::Half}, specular{kSize, CpuFormat::Half}, sun{kSize};
    CpuImage mirror_place{kSize, CpuFormat::Half}, mirror_normals{kSize, CpuFormat::Half};  // as cs_mirrors leaves them; only for water and the ball
    CpuImage mirror_came{kSize, CpuFormat::Half};
    std::vector<Seen> seen;
    glm::vec2 jitter = {};
};

uint32_t g_random = 1;
float random_number()       // PCG, as random.slang
{
    g_random = g_random * 747796405u + 2891336453u;
    const uint32_t word = ((g_random >> ((g_random >> 28) + 4)) ^ g_random) * 277803737u;
    return static_cast<float>(((word >> 22) ^ word) >> 8) / 16777216.0f;
}

// One quarter of the paths find four times the light, the others nothing.
Frame render(const CameraPose& pose, const CameraPose& before, uint32_t number, bool noisy, float strength = 1, bool jittered = false,
             const Places& places = {}, const Places& places_before = {})
{
    const float aspect = static_cast<float>(kSize.width) / static_cast<float>(kSize.height);
    const CameraState now = {camera_view(pose), camera_projection(pose.fov_y, aspect), pose.position};
    const CameraState then = {camera_view(before), camera_projection(before.fov_y, aspect), before.position};
    Frame f;
    if (jittered) f.jitter = jitter_at(number, 1.0f);
    f.view = view_rays(now.view, jittered_projection(now.proj, f.jitter, kSize), now.position, kSize);
    const MotionCamera motion = motion_camera(now, then, kSize);
    g_random = number * 7919 + 17;
    const auto noise = [&] { return !noisy ? 1.0f : random_number() < 0.25f ? 4.0f : 0.0f; };
    for (uint32_t y = 0; y < kSize.height; ++y) {
        for (uint32_t x = 0; x < kSize.width; ++x) {
            const size_t i = size_t{y} * kSize.width + x;
            const glm::vec2 at = (glm::vec2(x, y) + 0.5f) / glm::vec2(kSize.width, kSize.height) * 2.0f - 1.0f;
            const glm::vec3 ray = glm::vec3(f.view.forward) + at.x * glm::vec3(f.view.right) + at.y * glm::vec3(f.view.down);
            const Seen s = look(pose.position, ray, places);
            f.seen.push_back(s);
            const float diffuse_noise = noise() * strength, specular_noise = noise() * strength, sun_number = random_number();
            if (s.thing == Thing::Sky) continue;
            const glm::vec3 n = s.normal;       // octahedral, for normals of the upper half
            const glm::vec2 oct = glm::vec2(n) / (std::abs(n.x) + std::abs(n.y) + std::abs(n.z));
            f.gbuffer.depth.pixels[i].x = f.view.camera.w / s.ahead;
            f.gbuffer.normal.pixels[i] = f.gbuffer.geometric_normal.pixels[i] = glm::vec4(oct, 0, 0);
            f.gbuffer.base_metal.pixels[i] = glm::vec4(0.5f, 0.5f, 0.5f, 0);
            f.gbuffer.rough_occlusion.pixels[i] = {s.roughness, 1, 0, 0};
            const glm::vec4 a = motion.view_proj * glm::vec4(s.position - pose.position, 0);
            const glm::vec3 came = s.thing == Thing::Post    ? glm::vec3(0, 0, places.post - places_before.post)
                                   : s.thing == Thing::Floor ? glm::vec3(0, places.floor - places_before.floor, 0)
                                                             : glm::vec3(0);
            f.gbuffer.moved.pixels[i] = glm::vec4(came, 1);
            const glm::vec4 b = motion.previous_view_proj * glm::vec4(s.position - came - before.position, 0);
            f.gbuffer.motion.pixels[i] = glm::vec4((glm::vec2(b) / b.w - glm::vec2(a) / a.w) * 0.5f * glm::vec2(kSize.width, kSize.height), 0, 0);
            f.diffuse.pixels[i] = glm::vec4(s.diffuse * diffuse_noise, 2);
            f.specular.pixels[i] = glm::vec4(s.specular * specular_noise, s.mirrored);
            if (places.water && s.thing == Thing::Floor) {
                // The wall, which faces +z: (0, 0) in both octahedral normals. Or the sky.
                f.mirror_place.pixels[i] = s.there.y < 3 ? glm::vec4(s.there - pose.position, s.mirrored) : glm::vec4(0, 60000, 0, 60000);
                f.mirror_came.pixels[i] = glm::vec4(0, s.there.y < 3 ? places.slide - places_before.slide : 0, 0, 0);
                if (places.rim) {       // as at the edge of something round: turned across the ray, but for 6 degrees
                    const glm::vec3 to = glm::normalize(s.position - s.there), n = glm::normalize(glm::cross(glm::vec3(0, 1, 0), to) + 0.1f * to);
                    const glm::vec2 flat = glm::vec2(n) / (std::abs(n.x) + std::abs(n.y) + std::abs(n.z)), sides = {n.x < 0 ? -1 : 1, n.y < 0 ? -1 : 1};
                    f.mirror_normals.pixels[i] = glm::vec4(n.z >= 0 ? flat : (1.0f - glm::abs(glm::vec2(flat.y, flat.x))) * sides, 0, 0);
                }
            }
            if (s.thing == Thing::Ball) {
                // The wall behind the camera faces -z: the corners of the octahedral square.
                const bool wall = s.mirrored < 50000;
                f.mirror_place.pixels[i] = wall ? glm::vec4(s.there - pose.position, s.mirrored) : glm::vec4(0, 60000, 0, 60000);
                f.mirror_normals.pixels[i] = glm::vec4(1);
                f.mirror_came.pixels[i] = glm::vec4(0, wall ? places.slide - places_before.slide : 0, 0, 0);
            }
            f.sun.pixels[i].x = noisy ? (sun_number < s.sun ? 1.0f : -s.shade_from) : s.sun > 0 ? s.sun : -s.shade_from;
        }
    }
    f.gbuffer.motion.store();
    f.gbuffer.moved.store();
    f.diffuse.store();
    f.specular.store();
    f.mirror_place.store();
    f.mirror_came.store();
    return f;
}

// ---- Errors -----------------------------------------------------------------------
using Region = std::function<bool(const Seen&, uint32_t x, uint32_t y)>;
const Region kEverywhere = [](const Seen&, uint32_t, uint32_t) { return true; };
const Region kPostItself = [](const Seen& s, uint32_t, uint32_t) { return s.thing == Thing::Post; };
const Region kFloor = [](const Seen& s, uint32_t, uint32_t) { return s.thing == Thing::Floor; };
const Region kWallInFloor = [](const Seen& s, uint32_t, uint32_t) { return s.thing == Thing::Floor && s.there.y < 3; };

struct Error {
    double rms = 0;     // of the brightness, relative to its mean
    double mean = 0;    // of the light, relative to the right one, minus 1
};
Error error_of(const CpuImage& image, const Frame& f, glm::vec3 Seen::*right, const Region& region = kEverywhere, float strength = 1)
{
    double square = 0, sum = 0, right_sum = 0, count = 0;
    for (size_t i = 0; i < f.seen.size(); ++i) {
        if (f.seen[i].thing == Thing::Sky || !region(f.seen[i], uint32_t(i % kSize.width), uint32_t(i / kSize.width))) continue;
        const double is = luminance(image.pixels[i]), should = luminance(f.seen[i].*right * strength);
        square += (is - should) * (is - should);
        sum += is;
        right_sum += should;
        ++count;
    }
    return {std::sqrt(square / count) / (right_sum / count), sum / right_sum - 1};
}

struct Film {
    CpuDenoiser denoiser{kSize};
    Frame last;
    CpuDenoiser::Result result = {};
};
using Path = std::function<CameraPose(uint32_t)>;
const CameraPose kStart = {.position = {0.6f, 1.5f, 2.5f}, .yaw = 8, .pitch = -12};
const Path kStill = [](uint32_t) { return kStart; };
const Path kSideways = [](uint32_t n) {
    CameraPose p = kStart;
    p.position.x += 0.04f * float(n) - 1.0f;
    return p;
};
// change(n): how much light there is in frame n.
void play(Film& film, const Path& path, uint32_t frames, const DenoiserSettings& settings, bool noisy = true,
          const std::function<float(uint32_t)>& change = [](uint32_t) { return 1.0f; }, bool jittered = false,
          const std::function<Places(uint32_t)>& places = nullptr)
{
    for (uint32_t n = 0; n < frames; ++n) {
        const Places now = places ? places(n) : Places{}, then = places ? places(n > 0 ? n - 1 : 0) : Places{};
        CpuImage past_place = std::move(film.last.mirror_place), past_normals = std::move(film.last.mirror_normals);
        film.last = render(path(n), path(n > 0 ? n - 1 : 0), n, noisy, change(n), jittered, now, then);
        film.result = film.denoiser.denoise({.gbuffer = &film.last.gbuffer, .diffuse = &film.last.diffuse, .specular = &film.last.specular,
                                             .sun = &film.last.sun,
                                             .now = {.frame = n, .view = film.last.view, .jitter = film.last.jitter, .mirrors = now.water || now.ball, .sun_radius = kSunRadius, .reset = n == 0},
                                             .things_move = places != nullptr,
                                             .mirror_place = now.water || now.ball ? &film.last.mirror_place : nullptr, .mirror_normals = &film.last.mirror_normals,
                                             .past_mirror_place = &past_place, .past_mirror_normals = &past_normals, .mirror_came = &film.last.mirror_came}, settings);
    }
}

bool plain(const CpuImage& image, float most = 65504)
{
    for (const glm::vec4& p : image.pixels) {
        for (int c = 0; c < 4; ++c) {
            if (!(p[c] >= 0 && p[c] <= most)) return false;
        }
    }
    return true;
}

// ---- The tests ----------------------------------------------------------------------
// book-begin: still
void test_still()
{
    Film film;
    play(film, kStill, 32, {});
    const Error before = error_of(film.last.diffuse, film.last, &Seen::diffuse), diffuse = error_of(*film.result.diffuse, film.last, &Seen::diffuse);
    const Error specular = error_of(*film.result.specular, film.last, &Seen::specular);
    expect(diffuse.rms < before.rms / 15, text("still: diffuse error %.3f -> %.3f", before.rms, diffuse.rms));
    expect(specular.rms < before.rms / 6, text("still: specular error %.3f", specular.rms));
    expect(std::abs(diffuse.mean) < 0.01 && std::abs(specular.mean) < 0.01, text("still: mean light kept, %+.4f %+.4f", diffuse.mean, specular.mean));
    double sun_error = 0;
    for (size_t i = 0; i < film.last.seen.size(); ++i) sun_error += std::pow(film.result.sun->pixels[i].x - film.last.seen[i].sun, 2);
    sun_error = std::sqrt(sun_error / double(film.last.seen.size()));
    expect(sun_error < 0.06, text("still: half-shadow of the sun, error %.4f", sun_error));

    Film first;
    play(first, kStill, 1, {});
    const Error one = error_of(*first.result.diffuse, first.last, &Seen::diffuse);
    expect(one.rms < before.rms / 3, text("still: after the first frame %.3f", one.rms));
}
// book-end: still

// book-begin: energy
// Without noise there is nothing to do, and nothing may happen: light is
// neither made nor lost, and edges stay where they are.
void test_energy()
{
    Film film;
    play(film, kStill, 8, {}, false);
    const Error diffuse = error_of(*film.result.diffuse, film.last, &Seen::diffuse), specular = error_of(*film.result.specular, film.last, &Seen::specular);
    expect(diffuse.rms < 0.005 && std::abs(diffuse.mean) < 0.0005, text("no noise: diffuse error %.5f, mean %+.5f", diffuse.rms, diffuse.mean));
    expect(specular.rms < 0.02 && std::abs(specular.mean) < 0.002, text("no noise: specular error %.5f, mean %+.5f", specular.rms, specular.mean));
}
// book-end: energy

// Shadows of bars right in front of the wall, seen by a moving camera, must
// not be smeared by the filter that the wide half-shadow on the floor needs.
double bars_error(uint32_t mistake)
{
    Film film;
    play(film, kSideways, 25, {.mistake = mistake}, true);
    double sum = 0, count = 0;
    for (size_t i = 0; i < film.last.seen.size(); ++i) {
        if (film.last.seen[i].thing != Thing::Wall) continue;
        sum += std::pow(film.result.sun->pixels[i].x - film.last.seen[i].sun, 2);
        ++count;
    }
    return std::sqrt(sum / count);
}

void test_sharp_shadows()
{
    const double error = bars_error(0), smeared = bars_error(70);
    expect(error < 0.1, text("moving: sharp shadows, error %.3f", error));
    expect(smeared > 0.3, text("mistake 70, the width of the edge unknown: %.3f", smeared));
}

double moving_error(DenoiserSettings settings, glm::vec3 Seen::*right, bool jittered = false)
{
    Film film;
    play(film, kSideways, 25, settings, true, [](uint32_t) { return 1.0f; }, jittered);
    CpuImage* image = right == &Seen::diffuse ? film.result.diffuse : film.result.specular;
    return error_of(*image, film.last, right, right == &Seen::diffuse ? kEverywhere : kFloor).rms;
}

void test_moving()
{
    const double diffuse = moving_error({}, &Seen::diffuse), jittered = moving_error({}, &Seen::diffuse, true);
    const double followed = moving_error({}, &Seen::specular), stuck = moving_error({.stages = kAllDenoiseStages & ~kMirrorMotion}, &Seen::specular);
    // 0.15 if history is read with straight lines (without kSharpPast): the
    // blur that costs the picture its edges also takes some noise away.
    expect(diffuse < 0.21, text("moving: diffuse error %.3f", diffuse));
    expect(jittered < 0.18, text("moving with jitter: diffuse error %.3f", jittered));
    expect(followed < 0.8 * stuck, text("moving: mirrored stripes %.3f, followed with the floor %.3f", followed, stuck));
}

// book-begin: moving-things
// Things that move by themselves. The post goes away from the camera by 6 cm
// per frame, more than the filter forgives (1 % of the distance): it has to
// know that this is the same post. Without help from neighbours, which would
// hide the difference.
double receding_error(uint32_t mistake)
{
    Film film;
    play(film, kStill, 24, {.stages = kMirrorMotion, .mistake = mistake}, true, [](uint32_t) { return 1.0f; }, false,
         [](uint32_t n) { return Places{.post = 0.8f - 0.06f * float(n)}; });
    return error_of(*film.result.diffuse, film.last, &Seen::diffuse, kPostItself).rms;
}

// The floor sinks by 2 cm per frame, and what it mirrors by twice that. In
// water, the denoiser follows the wall, not the floor. There the filter hides
// most of the difference, so: no noise, and no help from neighbours.
double sinking_mirror_error(uint32_t mistake, bool water)
{
    Film film;
    const DenoiserSettings all = {.mistake = mistake}, alone = {.stages = kMirrorMotion | kSharpPast, .mistake = mistake};
    play(film, kStill, 24, water ? alone : all, !water, [](uint32_t) { return 1.0f; }, false,
         [&](uint32_t n) { return Places{.floor = -0.02f * float(n), .water = water}; });
    return error_of(*film.result.specular, film.last, &Seen::specular, water ? kWallInFloor : kFloor).rms;
}

// The mirror rests, and what it shows moves: a wall whose stripes rise by 3 cm
// per frame. Without noise and neighbours, as above. In the ball the wall looks
// ten times smaller, and so does the way it has come.
double seen_moving_error(uint32_t mistake, bool ball, float walks = 0, bool rim = false)
{
    Film film;
    play(film, [&](uint32_t n) {
             CameraPose p = kStart;
             p.position.x += walks * (float(n) - 23);
             return p;
         }, 24, {.stages = kMirrorMotion | kSharpPast, .mistake = mistake}, false, [](uint32_t) { return 1.0f; }, false,
         [&](uint32_t n) { return Places{.post = kWall - 1, .water = !ball, .slide = 0.03f * float(n), .rim = rim, .ball = ball}; });
    const Region in_ball = [](const Seen& s, uint32_t, uint32_t) { return s.thing == Thing::Ball && s.mirrored < 50000; };
    return error_of(*film.result.specular, film.last, &Seen::specular, ball ? in_ball : kWallInFloor).rms;
}

void test_seen_moving()
{
    for (const float walks : {0.0f, 0.02f}) {
        const char* how = walks > 0 ? "walking past" : "standing";
        const double water = seen_moving_error(0, false, walks), water_still = seen_moving_error(172, false, walks);
        const double ball = seen_moving_error(0, true, walks), ball_still = seen_moving_error(172, true, walks), ball_flat = seen_moving_error(173, true, walks);
        expect(water < 0.7 * water_still, text("%s, a moving wall seen in water: error %.3f, 172, taken for still: %.3f", how, water, water_still));
        expect(ball < ball_still, text("%s, seen in a ball: error %.3f, 172, taken for still: %.3f", how, ball, ball_still));
        const double rim = seen_moving_error(0, false, walks, true), rim_followed = seen_moving_error(175, false, walks, true);
        expect(rim < 0.7 * rim_followed, text("%s, light at the rim, which stays: error %.3f, 175, taken along: %.3f", how, rim, rim_followed));
        expect(ball_flat > ball_still && ball_flat > 1.2 * ball, text("%s, 173, the ball taken for flat: %.3f", how, ball_flat));
    }
}

void test_moving_things()
{
    const double post = receding_error(0), new_every_time = receding_error(106);
    expect(new_every_time > 1.5 * post, text("mistake 106, movement ignored: receding post %.3f instead of %.3f", new_every_time, post));
    for (const bool water : {false, true}) {
        const double floor = sinking_mirror_error(0, water), left_behind = sinking_mirror_error(106, water);
        expect(left_behind > 1.15 * floor, text("mistake 106, movement ignored: in the sinking %s %.3f instead of %.3f", water ? "water" : "mirror", left_behind, floor));
    }
    // Nothing has moved, but it could have: exactly the same picture. (For six
    // frames. Later, changes of light are met earlier where things can move.)
    Film with, without;
    play(with, kSideways, 6, {}, true, [](uint32_t) { return 1.0f; }, false, [](uint32_t) { return Places{}; });
    play(without, kSideways, 6, {});
    expect(with.result.diffuse->pixels == without.result.diffuse->pixels && with.result.specular->pixels == without.result.specular->pixels,
           "what could move but does not: the same picture, bit for bit");
}
// book-end: moving-things

// What the post has just uncovered has no past; what stands in its place in
// the previous picture must not be taken for it. Without noise, so that
// nothing but such a mix-up can show, and without help from neighbours.
double uncovered_error(uint32_t mistake)
{
    const Path quickly = [](uint32_t n) {
        CameraPose p = kStart;
        p.position.x += 0.3f * float(n) - 1.2f;
        return p;
    };
    Film film;
    play(film, quickly, 5, {.stages = kMirrorMotion, .mistake = mistake}, false);
    const glm::vec3 eye = quickly(3).position;
    return error_of(*film.result.diffuse, film.last, &Seen::diffuse, [&](const Seen& s, uint32_t, uint32_t) {
        const glm::vec3 to = s.position - eye;
        const glm::vec3 passing = eye + to * ((kPost - eye.z) / to.z);
        return s.position.z < kPost && std::abs(passing.x) < 0.25f && passing.y < 2;
    }).rms;
}

double lag(const DenoiserSettings& settings)
{
    Film film;
    play(film, kStill, 40, settings, true, [](uint32_t n) { return n < 32 ? 1.0f : 0.25f; });
    return error_of(*film.result.diffuse, film.last, &Seen::diffuse, kEverywhere, 0.25f).rms;
}

// Light that fades slowly: 1 % of it per frame. `off`: the mean light at the
// end, compared with the truth.
double late(uint32_t mistake)
{
    Film film;
    const auto light = [](uint32_t n) { return std::pow(0.99f, float(n)); };
    play(film, kStill, 80, {.mistake = mistake}, true, light, false, [](uint32_t) { return Places{}; });
    return error_of(*film.result.diffuse, film.last, &Seen::diffuse, kEverywhere, light(79)).rms / light(79);
}

void test_change()
{
    const double slowly = late(0), unaware = late(106);
    expect(slowly < 0.7 * unaware, text("light fades by 1 %% per frame where things move: error %.3f, 106: unaware of that %.3f", slowly, unaware));
    const double with = lag({}), without = lag({.stages = kAllDenoiseStages & ~kAntiLag});
    expect(with < 0.7 * without, text("8 frames after the light fell to a quarter: error %.3f, without anti-lag %.3f", with, without));
}

// After a cut the picture is that of a denoiser which has seen nothing. The
// same if it did not see the frame before (it was switched off for a while), or
// if that frame's light was split in another way. gap: frames it has missed.
bool cut_is_clean(bool reset, uint32_t gap = 0, bool other_mirrors = false)
{
    const CameraPose elsewhere = {.position = {0.6f, 1.5f, 2.5f}, .yaw = 14, .pitch = -12};
    CpuImage no_mirrors(kSize);     // none in sight, all zero
    Film film, fresh;
    play(film, kStill, 6, {});
    const auto once = [&](Film& f, bool with_reset) {
        f.last = render(elsewhere, elsewhere, 0, true);
        f.result = f.denoiser.denoise({.gbuffer = &f.last.gbuffer, .diffuse = &f.last.diffuse, .specular = &f.last.specular, .sun = &f.last.sun,
                                       .now = {.frame = 6 + gap, .view = f.last.view, .mirrors = other_mirrors, .sun_radius = kSunRadius, .reset = with_reset},
                                       .mirror_place = other_mirrors ? &no_mirrors : nullptr, .mirror_normals = &no_mirrors,
                                       .past_mirror_place = &no_mirrors, .past_mirror_normals = &no_mirrors}, {});
    };
    once(film, reset);
    once(fresh, true);
    return film.result.diffuse->pixels == fresh.result.diffuse->pixels && film.result.specular->pixels == fresh.result.specular->pixels &&
           film.result.sun->pixels == fresh.result.sun->pixels;
}

// book-begin: hostile
// Numbers no light has must not spread, whatever produced them.
void test_hostile()
{
    const float nan = std::numeric_limits<float>::quiet_NaN(), infinite = std::numeric_limits<float>::infinity();
    Film film;
    for (uint32_t n = 0; n < 8; ++n) {
        film.last = render(kStart, kStart, n, true);
        for (size_t i = n; i < film.last.seen.size(); i += 97) {
            const float bad[] = {nan, infinite, -infinite, -5.0f, 65504.0f, 1e-7f};
            film.last.diffuse.pixels[i] = glm::vec4(bad[(i + n) % 6]);
            film.last.specular.pixels[i] = glm::vec4(bad[(i + n + 1) % 6]);
            film.last.gbuffer.motion.pixels[i] = glm::vec4(bad[(i + n + 2) % 6]);
        }
        film.result = film.denoiser.denoise({.gbuffer = &film.last.gbuffer, .diffuse = &film.last.diffuse, .specular = &film.last.specular,
                                             .sun = &film.last.sun, .now = {.frame = n, .view = film.last.view, .sun_radius = kSunRadius, .reset = n == 0}}, {});
        if (!plain(*film.result.diffuse) || !plain(*film.result.specular) || !plain(*film.result.sun, 1)) return expect(false, "NaN, infinity or negative light");
    }
    expect(true, "NaN, infinite, negative and huge input: only plain numbers come out");

    for (const VkExtent2D size : {VkExtent2D{1, 1}, VkExtent2D{7, 5}, VkExtent2D{9, 17}}) {
        CpuDenoiser small(size);
        CpuGBuffer g(size);
        CpuImage light(size, CpuFormat::Half), sun(size);
        for (size_t i = 0; i < light.pixels.size(); ++i) {
            g.depth.pixels[i].x = i % 3 == 0 ? 0.0f : i % 3 == 1 ? 1.0f : 1e-6f;    // sky, right at the camera, 100 km away
            g.rough_occlusion.pixels[i] = glm::vec4(i % 2 == 0 ? 0.0f : 1.0f);
            light.pixels[i] = glm::vec4(65504);
            sun.pixels[i].x = 1;
        }
        const CameraState c = {camera_view(kStart), camera_projection(60, 1), kStart.position};
        for (uint32_t n = 0; n < 3; ++n) {
            const CpuDenoiser::Result r = small.denoise({.gbuffer = &g, .diffuse = &light, .specular = &light, .sun = &sun,
                                                         .now = {.frame = n, .view = view_rays(c.view, c.proj, c.position, size), .sun_radius = kSunRadius}}, {});
            if (!plain(*r.diffuse) || !plain(*r.specular) || !plain(*r.sun, 1.001f)) return expect(false, text("extremes at %ux%u", size.width, size.height));
        }
    }
    expect(true, "extreme depths, roughness and sizes");
}
// book-end: hostile

double first_frames_error(uint32_t mistake)
{
    Film film;
    play(film, kStill, 3, {.mistake = mistake});
    return error_of(*film.result.diffuse, film.last, &Seen::diffuse).rms;
}

// Of the third frame, within four pixels of where one thing hides another.
double edge_error(uint32_t mistake)
{
    Film film;
    play(film, kStill, 3, {.mistake = mistake});
    return error_of(*film.result.diffuse, film.last, &Seen::diffuse, [&](const Seen& s, uint32_t x, uint32_t y) {
        for (uint32_t near_x = x - std::min(x, 4u); near_x <= std::min(x + 4, kSize.width - 1); ++near_x) {
            if (film.last.seen[size_t{y} * kSize.width + near_x].thing != s.thing) return true;
        }
        return false;
    }).rms;
}

}   // namespace

int main(int argc, char** argv)
{
    // For trying out numbers: test_denoiser <difference> <old light> <passes>
    if (argc == 4) {
        const DenoiserSettings s = {.passes = uint32_t(std::atoi(argv[3])), .difference = float(std::atof(argv[1])), .old_light = float(std::atof(argv[2]))};
        Film still;
        play(still, kStill, 32, s);
        const Error diffuse = error_of(*still.result.diffuse, still.last, &Seen::diffuse), specular = error_of(*still.result.specular, still.last, &Seen::specular);
        std::printf("still %.3f (mean %+.4f), specular %.3f (mean %+.4f), moving %.3f, mirrored %.3f, after a change %.3f\n", diffuse.rms, diffuse.mean,
                    specular.rms, specular.mean, moving_error(s, &Seen::diffuse), moving_error(s, &Seen::specular), lag(s));
        return 0;
    }
    test_still();
    test_energy();
    test_sharp_shadows();
    test_moving();
    test_moving_things();
    test_seen_moving();
    test_change();
    test_hostile();
    expect(uncovered_error(0) < 0.1, text("uncovered: error %.4f", uncovered_error(0)));
    expect(cut_is_clean(true), "nothing survives a cut");
    expect(cut_is_clean(false, 10), "nor being switched off for ten frames");
    expect(cut_is_clean(false, 0, true), "nor looking through mirrors from one frame to the next");

    // Deliberate mistakes.
    const double right = moving_error({}, &Seen::diffuse), backwards = moving_error({.mistake = 64}, &Seen::diffuse);
    expect(backwards > 1.25 * right, text("mistake 64, motion backwards: %.3f instead of %.3f", backwards, right));
    expect(uncovered_error(65) > 0.3, text("mistake 65, the past never refused: %.4f", uncovered_error(65)));
    expect(!cut_is_clean(false), "mistake 66, a forgotten cut");
    Film dim;
    play(dim, kStill, 4, {.mistake = 67}, false);
    const double lost = error_of(*dim.result.diffuse, dim.last, &Seen::diffuse).mean;
    expect(std::abs(lost) > 0.0005, text("mistake 67, weights not divided by their sum: mean light %+.3f", lost));
    expect(edge_error(68) > 1.5 * edge_error(0), text("mistake 68, edges ignored: %.3f instead of %.3f", edge_error(68), edge_error(0)));
    const double slow = first_frames_error(69), quick = first_frames_error(0);
    expect(slow > 1.25 * quick, text("mistake 69, fixed share from the start: %.3f instead of %.3f", slow, quick));

    expect(CpuImage::faults == 0, "nothing outside a picture is read or written");
    std::printf(g_failures == 0 ? "denoiser tests passed\n" : "%d denoiser tests FAILED\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
