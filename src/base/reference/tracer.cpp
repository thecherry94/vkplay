#include "base/reference/tracer.h"

#include "base/camera.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <thread>

namespace ref {

namespace {

// SplitMix64 (Steele and others 2014). Every sample of every pixel gets its
// own start, so the order of work does not matter.
struct Random {
    uint64_t state;
    static uint64_t mix(uint64_t z)
    {
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    Random(uint64_t seed, uint64_t pixel, uint64_t sample)
        : state(mix(mix(mix(seed + 0x9E3779B97F4A7C15ull) + pixel + 0x9E3779B97F4A7C15ull) + sample + 0x9E3779B97F4A7C15ull)) {}
    double next()   // [0, 1)
    {
        state += 0x9E3779B97F4A7C15ull;
        return double(mix(state) >> 11) * 0x1p-53;
    }
};

SceneRules scene_rules(Mistake m)
{
    return {.colour_squared = m == Mistake::ColourSquared,
            .back_not_flipped = m == Mistake::BackNotFlipped,
            .normal_map_ignored = m == Mistake::NormalMapIgnored,
            .holes_filled = m == Mistake::HolesFilled,
            .one_face = m == Mistake::PaneOfOneFace,
            .panes_block = m == Mistake::PanesBlockTheSun,
            .straight_on = m == Mistake::StraightThrough,
            .no_absorption = m == Mistake::NoAbsorption,
            .radiance_kept = m == Mistake::RadianceKept,
            .nothing_round = m == Mistake::NothingRound};
}

// What stays the same for all paths.
struct Job {
    const Scene& scene;
    const Settings& settings;
    dvec3 sun;
    MaterialRules material;
    SceneRules rules;
    uint32_t bounces;

    Job(const Scene& s, const Settings& set)
        : scene(s), settings(set), sun(to_sun(set)), material(set.material), rules(scene_rules(set.mistake)), bounces(set.bounces)
    {
        material.pdf_without_masking = set.mistake == Mistake::WrongPdf;
        material.roughness_not_squared = set.mistake == Mistake::RoughnessNotSquared;
        material.leaf_opaque = set.mistake == Mistake::LeafOpaque;
        material.leaf_untinted = set.mistake == Mistake::LeafUntinted;
        if (set.mistake == Mistake::OneBounceTooFew && bounces > 0) --bounces;
        if (set.mistake == Mistake::SixteenBounces) bounces = 16;
    }
};

// The sun, if a path that nobody has aimed happens to meet it: a disc at distance 1,
// everywhere as bright.
dvec3 sun_found(const Job& job, dvec3 direction)
{
    const double size = std::tan(glm::radians(job.settings.sun_size) / 2.0), ahead = glm::dot(direction, job.sun);
    if (size <= 0.0 || ahead <= 0.0 || glm::length(direction / ahead - job.sun) >= size) return dvec3(0.0);
    return job.settings.sun_light / (kPi * size * size * ahead * ahead * ahead);
}

// book-begin: path
// Light arriving at `origin` from `direction`, by one random path.
dvec3 radiance(const Job& job, dvec3 origin, dvec3 direction, Random& random)
{
    const Settings& set = job.settings;
    const bool limited = set.bounces > 0 || set.mistake == Mistake::SixteenBounces;
    uint32_t panes = 0;
    dvec3 light(0.0), throughput(1.0);   // collected; share of what is found next that reaches the eye
    dvec3 clearness(1.0);                // what a centimetre of what is around here leaves of the light
    double index = 1.0;                  // and its index of refraction
    bool bent = false;                   // since the last scattering
    uint32_t faces = 0;
    for (uint32_t scattered = 0;; ++scattered) {
        const Hit hit = closest_hit(job.scene, origin, direction, scattered > 0 || bent, job.rules);     // the way out of glass begins at a back
        if (hit.triangle == kNothing) {
            if (set.mistake == Mistake::SkyFromBelow) direction.y = -direction.y;
            return light + throughput * (surroundings_light(set.surroundings, direction) + (bent ? sun_found(job, direction) : dvec3(0.0)));
        }
        SurfacePoint p = surface_at(job.scene, hit, origin, direction, job.rules);
        if (clearness != dvec3(1.0) && !job.rules.no_absorption) throughput *= glm::pow(clearness, dvec3(hit.t * 100.0));
        if (p.clear > 0.0) {
            // A face between two substances. The ray's own length is 1 here, always.
            if (++faces > 256) return light;
            const double to = p.front ? p.clear : 1.0;
            const double cosine = -glm::dot(p.surface.n, direction);
            const FaceShares face = face_shares(cosine, index, to);
            dvec3 on = glm::reflect(direction, p.surface.n);
            bool passes = face.cosine_on > 0.0 && random.next() >= face.mirrors;
            if (passes) {
                // Along the face the direction shrinks by the ratio of the indices; the rest goes straight down.
                const dvec3 along = (direction + p.surface.n * cosine) * (index / to);
                const dvec3 way = job.rules.straight_on ? direction : along - p.surface.n * face.cosine_on;
                passes = glm::dot(way, p.plane_normal) < 0.0;
                if (passes) on = way;
            }
            if (passes) {
                if (!job.rules.radiance_kept) throughput *= (index / to) * (index / to);
                index = to;
                clearness = p.front ? p.surface.base : dvec3(1.0);
            } else if (glm::dot(on, p.plane_normal) <= 0.0) {
                on = glm::reflect(direction, p.plane_normal);
            }
            origin = p.position;
            direction = glm::normalize(on);
            bent = true;
            --scattered;
            continue;
        }
        if (p.pane > 0.0) {
            // Thin glass: chance decides between its two shares of the light.
            if (random.next() >= pane_mirrors(glm::dot(p.plane_normal, direction), p.pane, job.rules.one_face)) {
                throughput *= p.surface.base;
                origin = p.position;
                --scattered;      // straight on: that was no scattering
                if (++panes > 64) return light;
                continue;
            }
            p.surface.base = dvec3(1.0);        // what comes back does so as from white, smooth metal
            p.surface.metallic = 1.0;
        }
        light += throughput * p.emission;
        if (limited && scattered >= job.bounces) return light;

        const Surface& s = p.surface;
        const dvec3 v = -direction;
        // The sun, or a random point of it. The triangle's plane decides whether it is above the surface.
        dvec3 sun = job.sun;
        if (set.sun_size > 0.0) {
            dvec3 x, y;
            frame_of(sun, x, y);
            const double r = std::sqrt(random.next()) * std::tan(glm::radians(set.sun_size) / 2.0), phi = 2.0 * kPi * random.next();
            sun = glm::normalize(sun + r * (std::cos(phi) * x + std::sin(phi) * y));
        }
        const bool behind = s.leaf > 0.0 && glm::dot(p.plane_normal, sun) < 0.0;      // a leaf is lit from both sides
        dvec3 start;
        if ((sun_start(job.scene, hit, p, sun, job.rules, start) || behind) && (behind ? -1.0 : 1.0) * glm::dot(s.n, sun) > 0.0 && set.sun_light != dvec3(0.0)) {
            const dvec3 arriving = set.mistake == Mistake::SunNotBlocked ? dvec3(1.0) : light_through(job.scene, start, sun, job.rules);
            const double cosine = set.mistake == Mistake::MissingCosine ? 1.0 : std::abs(glm::dot(s.n, sun));
            const double times = set.mistake == Mistake::SunTwice ? 2.0 : 1.0;
            light += throughput * brdf(s, v, sun, job.material) * set.sun_light * arriving * (cosine * times);
        }

        // Onwards in a random direction. Dividing by how likely it was to be
        // chosen makes up for the preference.
        dvec3 next;
        const dvec3 u = {random.next(), random.next(), random.next()};
        double density;
        if (set.uniform_directions) {
            dvec3 x, y;
            const dvec3 up = s.leaf > 0.0 && u.z < 0.5 ? -s.n : s.n;
            frame_of(up, x, y);
            const double r = std::sqrt(1.0 - u.x * u.x);
            next = x * (r * std::cos(2.0 * kPi * u.y)) + y * (r * std::sin(2.0 * kPi * u.y)) + up * u.x;
            density = (s.leaf > 0.0 ? 0.25 : 0.5) / kPi;
        } else {
            if (!sample_direction(s, v, u, job.material, next)) return light;
            density = sample_density(s, v, next, job.material);
        }
        const double next_side = s.leaf > 0.0 && glm::dot(s.n, next) < 0.0 ? -1.0 : 1.0;
        if (next_side * glm::dot(p.plane_normal, next) <= 0.0 || !(density > 0.0)) return light;   // into the triangle
        const double cosine = set.mistake == Mistake::MissingCosine ? 1.0 : std::abs(glm::dot(s.n, next));
        throughput *= brdf(s, v, next, job.material) * (cosine / density);

        // Russian roulette: give up paths that matter little, and let the
        // survivors count for those given up.
        if (scattered >= 2) {
            const double survival = std::min(0.95, std::max({throughput.x, throughput.y, throughput.z}));
            if (!(random.next() < survival)) return light;
            if (set.mistake != Mistake::NoRouletteCompensation) throughput /= survival;
        }
        origin = p.position;
        direction = next;
        bent = false;
    }
}
// book-end: path

struct Sums {
    dvec3 first = dvec3(0.0), second = dvec3(0.0);
    void add(dvec3 v)
    {
        first += v;
        second += v * v;
    }
    Estimate estimate(uint64_t n) const
    {
        const dvec3 mean = first / double(n);
        return {mean, n > 1 ? glm::max(second / double(n) - mean * mean, dvec3(0.0)) * (double(n) / double(n - 1)) : dvec3(0.0)};
    }
};

void in_parallel(uint32_t threads, uint64_t count, const std::function<void(uint64_t)>& work)
{
    std::atomic<uint64_t> next = 0;
    const auto run = [&] {
        for (uint64_t i = next++; i < count; i = next++) work(i);
    };
    std::vector<std::thread> pool;
    for (uint32_t i = 1; i < std::clamp(threads, 1u, 64u); ++i) pool.emplace_back(run);
    run();
    for (std::thread& t : pool) t.join();
}

Estimate pixel(const Job& job, const View& view, uint32_t x, uint32_t y, uint64_t samples)
{
    Sums sums;
    for (uint64_t i = 0; i < samples; ++i) {
        Random random(job.settings.seed, uint64_t{y} << 32 | x, i);
        const dvec2 at = {x + random.next(), y + random.next()};
        sums.add(radiance(job, view.position, view_direction(view, at), random));
    }
    return sums.estimate(samples);
}

}   // namespace

const char* mistake_name(Mistake mistake)
{
    static constexpr const char* kNames[] = {
        "none",           "missing cosine",     "wrong pdf",          "no roulette compensation", "sun twice",
        "colour squared", "one bounce too few", "sky from below",     "back not flipped",         "sun not blocked",
        "no normal map",  "holes filled",       "roughness not squared", "at most 16 bounces",
        "a pane of one face", "panes block the sun", "straight through clear bodies", "no absorption", "radiance kept",
        "leaves let no light through", "and do not colour it", "nothing is round",
    };
    static_assert(std::size(kNames) == size_t(Mistake::Count));
    return kNames[size_t(mistake)];
}

dvec3 surroundings_light(const Surroundings& s, dvec3 d)
{
    if (s.uniform) return s.light;
    // Sharp sky: horizon to zenith with the square root of the height, and a
    // soft step from the ground to it within 0.02 of the horizon.
    const dvec3 above = glm::mix(dvec3(0.80, 0.88, 1.00), dvec3(0.22, 0.42, 0.85), std::sqrt(std::clamp(d.y, 0.0, 1.0)));
    const double x = std::clamp((d.y + 0.02) / 0.04, 0.0, 1.0);
    return glm::mix(dvec3(0.22, 0.20, 0.17), above, x * x * (3.0 - 2.0 * x));
}

dvec3 to_sun(const Settings& s)
{
    const double azimuth = glm::radians(s.sun_azimuth), elevation = glm::radians(s.sun_elevation);
    return {std::sin(azimuth) * std::cos(elevation), std::sin(elevation), std::cos(azimuth) * std::cos(elevation)};
}

Estimate trace_ray(const Scene& scene, const Settings& settings, dvec3 origin, dvec3 direction, uint64_t samples)
{
    const Job job(scene, settings);
    // In blocks of fixed size: which thread takes which must not matter.
    constexpr uint64_t kBlock = 4096;
    std::vector<Sums> blocks((samples + kBlock - 1) / kBlock);
    in_parallel(settings.threads, blocks.size(), [&](uint64_t b) {
        for (uint64_t i = b * kBlock; i < std::min((b + 1) * kBlock, samples); ++i) {
            Random random(settings.seed, ~0ull, i);
            blocks[b].add(radiance(job, origin, direction, random));
        }
    });
    Sums all;
    for (const Sums& b : blocks) {
        all.first += b.first;
        all.second += b.second;
    }
    return all.estimate(samples);
}

bool parse_view(const std::string& text, View& out)
{
    CameraPose pose;
    if (!parse_camera_pose(text, pose)) return false;
    out.position = pose.position;
    out.yaw = pose.yaw;
    out.pitch = pose.pitch;
    out.fov_y = pose.fov_y;
    return true;
}

dvec3 view_direction(const View& view, dvec2 at)
{
    const double yaw = glm::radians(view.yaw), pitch = glm::radians(view.pitch);
    const dvec3 forward = {-std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
    const dvec3 right = {std::cos(yaw), 0.0, -std::sin(yaw)};
    const dvec3 up = glm::cross(right, forward);
    const double half = std::tan(glm::radians(view.fov_y) * 0.5);
    const double x = (2.0 * at.x - view.width) / view.height, y = 1.0 - 2.0 * at.y / view.height;
    return glm::normalize(forward + half * (x * right + y * up));
}

Picture trace_picture(const Scene& scene, const Settings& settings, const View& view, uint64_t samples)
{
    const Job job(scene, settings);
    Picture picture = {view.width, view.height, samples, {}};
    picture.pixels.resize(size_t{view.width} * view.height);
    in_parallel(settings.threads, view.height, [&](uint64_t y) {
        for (uint32_t x = 0; x < view.width; ++x) picture.pixels[y * view.width + x] = pixel(job, view, x, uint32_t(y), samples);
    });
    return picture;
}

Estimate trace_pixel(const Scene& scene, const Settings& settings, const View& view, uint32_t x, uint32_t y, uint64_t samples)
{
    return pixel(Job(scene, settings), view, x, y, samples);
}

}   // namespace ref
