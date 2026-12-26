// A path tracer on the CPU, to judge the one on the GPU by. Double
// precision, no tricks, no speed: every shortcut would be one more thing the
// two could get wrong together.
//
// Light: a sun without size, whose light is added at every surface it
// reaches; everything else (surroundings, glowing surfaces) is found by the
// path itself running into it.
#pragma once

#include "base/reference/scene.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ref {

// Mistakes made on purpose, to prove that the comparison notices them.
enum class Mistake {
    None,
    MissingCosine,
    WrongPdf,                 // masking left out of the density of the boundary's directions
    NoRouletteCompensation,
    SunTwice,
    ColourSquared,
    OneBounceTooFew,
    SkyFromBelow,
    BackNotFlipped,           // the normal of a sheet seen from behind
    SunNotBlocked,
    NormalMapIgnored,
    HolesFilled,
    RoughnessNotSquared,
    SixteenBounces,           // not a mistake but the limit planned for the GPU
    PaneOfOneFace,            // thin glass mirrors as little as one face of it
    PanesBlockTheSun,
    StraightThrough,          // clear bodies do not bend light
    NoAbsorption,             // and take none, however thick they are
    RadianceKept,             // light is as dense inside of them as outside
    LeafOpaque,               // no light goes through leaves
    LeafUntinted,             // and what does has the colour of what comes back
    NothingRound,             // the sun sees coarse meshes as their triangles are
    Count,
};
const char* mistake_name(Mistake mistake);

// Light from far away by direction, without the sun.
struct Surroundings {
    bool uniform = false;
    dvec3 light = dvec3(0.0);    // when uniform; otherwise the sky of shaders/sky.slang
};
dvec3 surroundings_light(const Surroundings& s, dvec3 direction);

struct Settings {
    // The renderer's defaults.
    double sun_azimuth = 47.49, sun_elevation = 36.39;   // degrees
    dvec3 sun_light = dvec3(3.0, 2.88, 2.7);             // on a surface facing it
    double sun_size = 0.0;                               // across, degrees; 0: a point. Behind glass and water only a sun of a size is ever found
    Surroundings surroundings;
    // How often light may be scattered between its source and the eye; 0: no
    // limit. With 1, surfaces show direct light only. Light arriving after
    // the last scattering counts, whatever it comes from.
    uint32_t bounces = 0;
    MaterialRules material;
    bool uniform_directions = false;   // choose directions evenly: noisy, but nothing to get wrong
    Mistake mistake = Mistake::None;
    uint64_t seed = 1;
    uint32_t threads = 8;
};
dvec3 to_sun(const Settings& settings);

// The mean of many samples, and how much single ones vary.
struct Estimate {
    dvec3 mean = dvec3(0.0);
    dvec3 variance = dvec3(0.0);   // of one sample; divide by their number for that of the mean
};
// Light arriving at `origin` from `direction`.
Estimate trace_ray(const Scene& scene, const Settings& settings, dvec3 origin, dvec3 direction, uint64_t samples);

struct View {
    dvec3 position = dvec3(0.0);
    double yaw = 0.0, pitch = 0.0, fov_y = 60.0;   // degrees, as in base/camera.h
    uint32_t width = 128, height = 128;
};
bool parse_view(const std::string& pose, View& out);   // "x,y,z,yaw,pitch"
// Through a point of the picture in pixels, (0, 0) being the top left corner.
dvec3 view_direction(const View& view, dvec2 pixel);

struct Picture {
    uint32_t width = 0, height = 0;
    uint64_t samples = 0;
    std::vector<Estimate> pixels;   // top row first
};
// Every sample goes through a random point of its pixel. The result depends
// on the seed only, not on the number of threads.
Picture trace_picture(const Scene& scene, const Settings& settings, const View& view, uint64_t samples);
// One pixel of the same picture.
Estimate trace_pixel(const Scene& scene, const Settings& settings, const View& view, uint32_t x, uint32_t y, uint64_t samples);

}   // namespace ref
