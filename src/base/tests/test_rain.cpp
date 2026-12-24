// Tests the falling rain (base/rain.h) without a GPU, in the world of
// air_world.h. Every drop is worked out a second time, in double precision,
// by asking all squares of the ground instead of walking from one to the next.
// Every deliberate mistake must be noticed by the test it is listed with.
#include "base/tests/air_world.h"
#include "base/tests/rain_on_cpu.h"
#include "base/wind.h"

#include <algorithm>
#include <bit>
#include <limits>
#include <random>

namespace {

constexpr VkExtent2D kPicture = {96, 54};

dvec3 rain_random(int64_t x, int64_t z, uint32_t number)
{
    uint32_t h = static_cast<uint32_t>(x) * 0x8da6b343u ^ static_cast<uint32_t>(z) * 0xd8163841u ^ number * 0xcb1ab31fu;
    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12)) * 0x297a2d39u;
    h ^= h >> 15;
    return {(h & 2047) / 2048.0, (h >> 11 & 2047) / 2048.0, (h >> 22) / 1024.0};
}

// Ground at height 0, 40 m wide, with a roof 3 m up over x > 1.
RainMap yard(bool roof)
{
    RainMap map = {.corner = {-20, -20}, .per_metre = 10, .size = {400, 400}, .squares = std::vector<RainSquare>(160000, {0})};
    for (size_t i = 0; roof && i < map.squares.size(); ++i) map.squares[i].height = i % 400 >= 210 ? 3.0f : 0.0f;
    return map;
}

// All drops that a line of sight meets, the nearest first.
struct Drop {
    double distance, hides;
};
std::vector<Drop> drops_along(const RainMap& map, double amount, double clock, dvec3 o, dvec3 way, double seen, double pixel, dvec2 lean = {0.045, -0.02})
{
    const dvec2 from = dvec2(o.x, o.z) - lean * o.y, along = dvec2(way.x, way.z) - lean * way.y;
    const int64_t mx = static_cast<int64_t>(std::floor(from.x / 0.3)), mz = static_cast<int64_t>(std::floor(from.y / 0.3));
    std::vector<Drop> found;
    for (int64_t z = mz - 43; z <= mz + 43; ++z) {
        for (int64_t x = mx - 43; x <= mx + 43; ++x) {
            const dvec3 r = rain_random(x, z, 0);
            if (r.z >= amount) continue;
            const dvec2 line = (dvec2(x, z) + 0.1 + 0.8 * dvec2(r)) * 0.3;
            const double t = glm::dot(line - from, along) / glm::dot(along, along);
            if (t <= 0.4 || t >= std::min(seen, 12.0)) continue;
            const double width = std::max(pixel * t, 0.003), miss = glm::length(from + t * along - line);
            if (miss >= width) continue;
            const double y = o.y + t * way.y, row = y + 8 * std::fmod(clock, 256.0) + 7 * r.x + 3 * r.y, falling = (row - std::floor(row)) / 0.22;
            if (falling >= 1 || !open_to_sky(map, glm::vec3(line.x + lean.x * y, y, line.y + lean.y * y))) continue;
            const double each = rain_random(x, z, 1 + static_cast<uint32_t>(static_cast<int64_t>(std::floor(row)) & 1023)).x;
            const double clear = std::clamp((t - 0.4) / 1.1, 0.0, 1.0);
            found.push_back({t, 0.8 * 0.003 / width * (1 - miss / width) * 4 * falling * (1 - falling) * (0.35 + 0.65 * each) * clear * clear * (3 - 2 * clear) * (1 - t * t / 144)});
        }
    }
    std::sort(found.begin(), found.end(), [](const Drop& a, const Drop& b) { return a.distance < b.distance; });
    return found;
}
double clear_through(const std::vector<Drop>& drops)
{
    double clear = 1;
    for (const Drop& d : drops) clear *= 1 - d.hides;
    return clear;
}

struct Shot {
    World world;
    CameraPose pose = {.position = {0.3f, 1.6f, 0.2f}, .yaw = 20, .fov_y = 60};
    bool roof = false;
    float amount = 1, surface = 1;
    double clock = 12.34;
    uint32_t mistake = 0, frames = 1, lamps = 8;
    uint32_t parts = kStreaks;
    std::vector<Drip> drips = {};
    glm::vec2 leans = {0.045f, -0.02f}, right_leans = leans;   // what the shader is told, and what is right
};
CpuImage draw(const Shot& s, CpuRain& rain)
{
    const ViewRays v = view_of(s.pose, kPicture);
    CpuGBuffer g = gbuffer_of(s.world, v);
    CpuImage picture;
    for (uint32_t f = 0; f < s.frames; ++f) {
        picture = filled(kPicture, s.surface);
        RainData falls = rain.data(s.amount, s.clock, s.mistake);
        falls.parts = s.parts;
        rain.draw(g, picture, s.world.scene(), v, s.world.light, s.lamps, falls, drips_near(s.drips, s.pose.position, v.ahead), s.leans);
    }
    return picture;
}

// In a dark world the drops only hide. Off: the mean error of the pixels with
// drops; and how much of the picture they cover.
struct Off {
    double rms = 0, worst = 0, covered = 0;
};
Off off(const Shot& s)
{
    CpuRain rain(yard(s.roof), &s.world.box);
    const CpuImage picture = draw(s, rain);
    const ViewRays v = view_of(s.pose, kPicture);
    const double pixel = 2 * glm::length(dvec3(v.down)) / kPicture.height;
    Off o;
    double drops = 0;
    for (uint32_t y = 0; y < kPicture.height; ++y) {
        for (uint32_t x = 0; x < kPicture.width; ++x) {
            const dvec3 ray = ray_of(v, x, y);
            const double right = clear_through(drops_along(rain.map(), s.amount, s.clock, dvec3(v.camera), glm::normalize(ray), seen(s.world, v, ray), pixel, s.right_leans)) * s.surface;
            const double got = picture.pixels[size_t{y} * kPicture.width + x].r, wrong = std::abs(got - right);
            if (!(wrong <= o.worst)) o.worst = wrong;
            o.covered += (s.surface - right) / (kPicture.width * kPicture.height);
            if (right == s.surface && got == s.surface) continue;
            o.rms += wrong * wrong;
            drops += 1;
        }
    }
    o.rms = std::sqrt(o.rms / std::max(drops, 1.0));
    return o;
}
// Black surroundings, and what is seen are walls 6 m away on all sides.
World dark(double wall = 6)
{
    World w;
    w.light.sun_light = {0, 0, 0, 0};
    w.distance = [wall](dvec3 p, dvec3 d) { return std::min({(d.x > 0 ? wall - p.x : -wall - p.x) / d.x, (d.z > 0 ? wall - p.z : -wall - p.z) / d.z, d.y < 0 ? -p.y / d.y : 1e9}); };
    return w;
}

// ---- Splashes ------------------------------------------------------------------
// All droplets in the air, from all drops within reach of the camera, and what
// a pixel sees of them.
struct Droplet {
    dvec3 middle;               // of its splash
    dvec3 place;                // from there
};
std::vector<std::vector<Droplet>> droplets(const RainMap& map, double amount, double clock, dvec3 eye)
{
    std::vector<std::vector<Droplet>> out;
    for (int64_t z = static_cast<int64_t>(std::floor(eye.z / 0.42)) - 22; z <= std::floor(eye.z / 0.42) + 22; ++z) {
        for (int64_t x = static_cast<int64_t>(std::floor(eye.x / 0.42)) - 22; x <= std::floor(eye.x / 0.42) + 22; ++x) {
            for (uint32_t which = 0; which < 3; ++which) {
                const double turn = std::fmod(clock, 256.0) + rain_random(x, z, 5000 + which).x, t = turn - std::floor(turn);
                const dvec3 drop = rain_random(x, z, 6000 + 256 * which + (static_cast<uint32_t>(std::floor(turn)) & 255));
                if (t >= 0.26 || drop.z >= amount) continue;
                const dvec2 at = (dvec2(x, z) + dvec2(drop)) * 0.42;
                const auto square = [&](double p) { return static_cast<int64_t>(std::floor((p + 20) * 10)); };
                if (square(at.x) < 0 || square(at.y) < 0 || square(at.x) >= 400 || square(at.y) >= 400) continue;
                const double ground = map.squares[static_cast<size_t>(square(at.y) * 400 + square(at.x))].height;
                const int own = (static_cast<int>(std::floor(static_cast<float>(at.x) * 977) + std::floor(static_cast<float>(at.y) * 1409))) & 255;
                std::vector<Droplet> one;
                for (int i = 0; i < 7; ++i) {
                    const dvec3 r = rain_random(own, i, 70000);
                    const double angle = 6.283185307 * r.x, outwards = 0.1 + 0.3 * r.y, up = 0.5 + 0.75 * r.z, height = up * t - 4.905 * t * t;
                    if (height >= 0) one.push_back({{at.x, ground, at.y}, {std::cos(angle) * outwards * t, height, std::sin(angle) * outwards * t}});
                }
                if (!one.empty()) out.push_back(one);
            }
        }
    }
    return out;
}
Off splashes_off(const Shot& s)
{
    CpuRain rain(yard(s.roof), &s.world.box);
    const CpuImage picture = draw(s, rain);
    const ViewRays v = view_of(s.pose, kPicture);
    const double pixel = 2 * glm::length(dvec3(v.down)) / kPicture.height;
    const dvec3 eye(v.camera);
    std::vector<std::vector<Droplet>> flying = droplets(rain.map(), s.amount, s.clock, eye);
    // Only splashes whose middle is seen: straight ahead of the camera, in the picture, nothing before it.
    std::erase_if(flying, [&](const std::vector<Droplet>& one) {
        const dvec3 to = one[0].middle - eye;
        const double ahead = glm::dot(to, dvec3(v.ahead));
        if (ahead <= 0.1) return true;
        const dvec3 across = to / ahead - dvec3(v.forward);
        const double x = glm::dot(across, dvec3(v.right)) / glm::dot(dvec3(v.right), dvec3(v.right)), y = glm::dot(across, dvec3(v.down)) / glm::dot(dvec3(v.down), dvec3(v.down));
        return std::abs(x) >= 1 || std::abs(y) >= 1 || seen(s.world, v, to) < glm::length(to) * 0.96 - 0.05;
    });
    Off o;
    double touched = 0;
    for (uint32_t y = 0; y < kPicture.height; ++y) {
        for (uint32_t x = 0; x < kPicture.width; ++x) {
            const dvec3 ray = ray_of(v, x, y), way = glm::normalize(ray);
            const double until = seen(s.world, v, ray);
            double clear = 1;
            for (const std::vector<Droplet>& one : flying) {
                const dvec3 to = one[0].middle - eye;
                const double distance = glm::dot(to, way);
                if (distance <= 0.4 || distance >= 8 || distance >= until + 0.03) continue;
                const double width = std::max(pixel * distance, 0.003);
                double share = 0;
                for (const Droplet& d : one) {
                    const dvec3 off = to + d.place - way * distance;        // seen along the line of sight
                    const double miss = glm::length(off - way * glm::dot(off, way));
                    if (miss < width) share += 0.003 * 0.003 / (width * width) * 1.5 * (1 - miss / width);
                }
                clear *= 1 - 0.8 * std::min(share, 1.0) * (1 - distance * distance / 64);
            }
            const double got = picture.pixels[size_t{y} * kPicture.width + x].r, wrong = std::abs(got - clear);
            if (!(wrong <= o.worst)) o.worst = wrong;
            o.covered += (1 - clear) / (kPicture.width * kPicture.height);
            if (clear == 1 && got == 1) continue;
            o.rms += wrong * wrong;
            touched += 1;
        }
    }
    o.rms = std::sqrt(o.rms / std::max(touched, 1.0));
    return o;
}
void splashes()
{
    double worst = 0, rms = 0, covered = 0;
    for (const CameraPose& pose : {CameraPose{.position = {0.3f, 0.5f, 0.2f}, .yaw = 20, .pitch = -25, .fov_y = 25}, {.position = {-2, 0.4f, 3}, .yaw = -130, .pitch = -20, .fov_y = 30}, {.position = {-3.3f, 1.4f, 0}, .yaw = 90, .pitch = -50, .fov_y = 40}}) {
        for (const double clock : {0.0, 12.34, 255.9, 1e6 + 0.21}) {
            const Off o = splashes_off({.world = dark(), .pose = pose, .clock = clock, .parts = kSplashes});
            worst = std::max(worst, o.worst);
            rms = std::max(rms, o.rms);
            covered += o.covered / 12;
        }
    }
    expect(rms < 0.01 && covered > 1e-4, text("every droplet of a splash where it should be: %.4f off (rms), %.3f at most; they hide %.3f %% of a view close to the ground", rms, worst, 100 * covered));
    const Shot close = {.world = dark(), .pose = {.position = {0.3f, 0.5f, 0.2f}, .yaw = 20, .pitch = -25, .fov_y = 25}, .parts = kSplashes};
    const auto wrong = [&](Shot s, uint32_t mistake) {
        s.mistake = mistake;
        return splashes_off(s).rms;
    };
    const double hangs = wrong(close, 217);
    expect(hangs > 3 * rms, text("droplets that do not fall back (217): %.4f", hangs));
    // A stage half a metre high was here when the map was made, and has been moved away since.
    Shot gone = close;
    gone.world.distance = [](dvec3 p, dvec3 d) { return d.y < 0 ? -(p.y + 0.5) / d.y : 6.0; };
    const auto spoiled = [&](uint32_t mistake) {
        gone.mistake = mistake;
        CpuRain rain(yard(false), &gone.world.box);
        const CpuImage picture = draw(gone, rain);
        return std::count_if(picture.pixels.begin(), picture.pixels.end(), [](const glm::vec4& p) { return p.r != 1; });
    };
    expect(spoiled(0) == 0 && spoiled(218) > 20, text("no splashes on what is not there any more; else (218) %d pixels", static_cast<int>(spoiled(218))));
    // Under a roof the drops hit the roof.
    Shot under = {.world = dark(), .pose = {.position = {3, 0.5f, 0.2f}, .yaw = -90, .pitch = -25, .fov_y = 25}, .roof = true, .parts = kSplashes};
    CpuRain rain(yard(true), &under.world.box);
    const CpuImage picture = draw(under, rain);
    expect(std::all_of(picture.pixels.begin(), picture.pixels.end(), [](const glm::vec4& p) { return p.r == 1; }), "no splashes on the ground below a roof");
}

// Whatever a pixel looks for in the rows of drops has been worked out: the shader's way to a direction, for cameras that look anywhere.
void directions()
{
    std::mt19937 random(3);
    const auto dice = [&](double least, double most) { return least + (most - least) * (random() % 100001) / 100000.0; };
    const auto direction_of = [](dvec2 d) {     // as `compass` in rain.slang
        const double share = std::abs(d.y) / (std::abs(d.x) + std::abs(d.y));
        const double turn = d.y >= 0 ? (d.x > 0 ? share : 2 - share) : d.x < 0 ? 2 + share : 4 - share;
        return std::min(static_cast<uint32_t>(turn * (kRainDirections / 4)), kRainDirections - 1);
    };
    int missing = 0, all = 0, too_few = 0;
    double groups = 0, level = 0;
    for (int i = 0; i < 4000; ++i) {
        const CameraPose pose = {.position = {}, .yaw = static_cast<float>(dice(-180, 180)), .pitch = static_cast<float>(i % 4 == 0 ? dice(-89, 89) : dice(-20, 20)), .fov_y = static_cast<float>(i % 3 == 0 ? dice(10, 100) : 60)};
        const ViewRays v = view_of(pose, {192, 108});
        const glm::vec2 leans = {static_cast<float>(dice(-0.4, 0.4)), static_cast<float>(dice(-0.4, 0.4))};
        const RainDirections some = rain_directions(v, leans);
        all += some.groups == kRainDirections / 64;
        groups += some.groups;
        if (i % 4 && i % 3) level = std::max(level, double(some.groups));
        for (int k = 0; k < 400; ++k) {
            const double x = k % 4 == 0 ? -1 : k % 4 == 1 ? 1 : dice(-1, 1), y = k % 5 == 0 ? -1 : k % 5 == 1 ? 1 : dice(-1, 1);
            const glm::dvec3 way = glm::dvec3(v.forward) + x * glm::dvec3(v.right) + y * glm::dvec3(v.down);
            const dvec2 flat = {way.x, way.z};
            for (const uint32_t direction : {direction_of(flat), direction_of(flat - dvec2(leans) * way.y)}) {
                const uint32_t group = (direction / 64 + kRainDirections / 64 - some.first) % (kRainDirections / 64);
                missing += group >= some.groups;
                too_few += group >= some.groups / 2;
            }
        }
    }
    expect(missing == 0 && too_few > 0, text("directions of the compass: %d missing (with only half of them %d); %.0f of 64 groups on average, all of them %d times in 4000; %.0f at most when one looks nearly level", missing, too_few, groups / 4000, all, level));
    // And a mistake shows in the picture.
    const Shot s = {.world = dark(), .mistake = kBreakNarrowCompass};
    const Off narrow = off(s);
    expect(narrow.rms > 0.004, text("only the middle of the picture has its drops (564): %.4f", narrow.rms));
}

void falls()
{
    double worst = 0, rms = 0;
    for (const CameraPose& pose : {CameraPose{.position = {0.3f, 1.6f, 0.2f}, .yaw = 20}, {.position = {-2, 0.4f, 3}, .yaw = -130, .pitch = 25}, {.position = {-3.3f, 4, 0}, .yaw = 90, .pitch = -50, .fov_y = 90}}) {
        for (const double clock : {0.0, 12.34, 255.9, 1e6 + 0.21}) {
            for (const bool roof : {false, true}) {
                const Off o = off({.world = dark(), .pose = pose, .roof = roof, .clock = clock});
                worst = std::max(worst, o.worst);
                rms = std::max(rms, o.rms);
            }
        }
    }
    expect(rms < 0.002 && worst < 0.1, text("every drop where it should be: %.5f off (rms), %.3f at most", rms, worst));
    const CameraPose to_roof = {.position = {0.3f, 1.6f, 0.2f}, .yaw = -75, .fov_y = 60};
    const Off heavy = off({.world = dark()}), light = off({.world = dark(), .amount = 0.3f}), sheltered = off({.world = dark(), .pose = to_roof, .roof = true}), open = off({.world = dark(), .pose = to_roof});
    expect(heavy.covered > 0.0005 && std::abs(light.covered / heavy.covered - 0.3) < 0.12,
           text("heavy rain hides %.2f %% of the picture, light rain (0.3) %.2f %%", 100 * heavy.covered, 100 * light.covered));
    expect(sheltered.covered < 0.6 * open.covered, text("towards the roof %.2f %%, without the roof %.2f %%", 100 * sheltered.covered, 100 * open.covered));
    const auto wrong = [&](Shot s, uint32_t mistake) {
        s.mistake = mistake;
        return off(s).rms;
    };
    const double roofs = wrong({.world = dark(), .pose = to_roof, .roof = true}, 200), stands = wrong({.world = dark()}, 201), thick = wrong({.world = dark()}, 202), walls = wrong({.world = dark(1.5)}, 203);
    expect(roofs > 5 * rms, text("falls through roofs (200): %.4f", roofs));
    expect(stands > 20 * rms, text("stands still (201): %.4f", stands));
    expect(thick > 20 * rms, text("as bright however thin (202): %.4f", thick));
    expect(walls > 5 * rms, text("seen through walls (203): %.4f", walls));
    // In a gust they slant (rain_leans in base/wind.h).
    const glm::vec2 gust = rain_leans({0.6f, -1.8f}), against = rain_leans({0.6f, -1.8f}, 429);
    const Off slanting = off({.world = dark(), .roof = true, .leans = gust, .right_leans = gust}), other_way = off({.world = dark(), .leans = against, .right_leans = gust});
    expect(slanting.rms < 0.002, text("in a gust they slant, and are where they should be: %.5f off", slanting.rms));
    expect(other_way.rms > 20 * rms, text("they lean against the wind (429): %.4f", other_way.rms));

    // What it costs: for each pixel only the rows close to its direction.
    for (const uint32_t height : {54u, 360u, 1080u}) {
        const Shot s = {.world = dark()};
        const VkExtent2D size = {height * 16 / 9, height};
        const ViewRays v = view_of(s.pose, size);
        CpuGBuffer g({8, 8});
        CpuImage strip({8, 8});
        CpuRain some(yard(false), &s.world.box);
        some.draw(g, strip, s.world.scene(), v, s.world.light, 0, some.data(1, 1, 0));
        double sum = 0;
        uint32_t most = 0;
        const uint32_t looked = some.looked().groups * 64;
        for (uint32_t i = 0; i < looked; ++i) {
            const uint32_t rows = some.rows_in((some.looked().first * 64 + i) % kRainDirections);
            sum += rows;
            most = std::max(most, rows);
        }
        expect(most <= kRainRows && (height < 1000 || sum / looked < 8), text("a picture %u pixels high: %.1f rows of drops for each pixel instead of 60 squares, at most %u; %u directions of %u", height, sum / looked, most, looked, kRainDirections));
    }
    directions();

    // Nothing falls: bit for bit the picture without rain.
    Shot none = {.world = dark(), .amount = 0};
    CpuRain rain(yard(false), &none.world.box);
    expect(draw(none, rain).pixels == filled(kPicture, 1).pixels, "no rain, no difference");
}

// ---- Strings of drops from edges ----------------------------------------------------------
// Every drop that has let go in the last three seconds, asked one after the other.
double hidden_by(const std::vector<Drip>& drips, double amount, double clock, dvec3 eye, dvec3 way, double seen, double pixel)
{
    double clear = 1;
    for (const Drip& d : drips) {
        const dvec2 along = {way.x, way.z}, line = dvec2(d.from.x, d.from.z) - dvec2(eye.x, eye.z);
        const double distance = glm::dot(line, along) / glm::dot(along, along), miss = glm::length(distance * along - line);
        if (distance <= 0.2 || distance >= std::min(seen, 14.0)) continue;
        const double y = eye.y + distance * way.y, fallen = d.from.y - y;
        if (fallen < 0 || y < d.lands) continue;
        const double arrives = std::sqrt(2 * fallen / 9.81), speed = 9.81 * arrives;
        const double before = 256 * d.rate, first = rain_random(d.own, 0, 80000).x;     // drops are numbered from 256 s before the clock's start
        const double now = std::fmod(clock, 256.0) + 256;
        for (int64_t n = static_cast<int64_t>((now - 3) * d.rate); n <= static_cast<int64_t>(now * d.rate) + 1; ++n) {
            const dvec3 r = rain_random(d.own, 1 + n % static_cast<int64_t>(before), 80001);
            const double lets_go = (static_cast<double>(n) + 0.5 * r.x - first) / d.rate, since = now - lets_go - arrives, lasts = 1.0 / 36 + 0.0048 / std::max(speed, 0.1);
            if (r.y >= amount || since <= 0 || since >= lasts) continue;
            const double drop = 0.0048 * (0.8 + 0.4 * r.z), width = std::max(pixel * distance, drop);
            const double close = std::clamp((distance - 0.2) / 0.6, 0.0, 1.0);
            if (miss < width) clear *= 1 - 0.8 * 4 * since / lasts * (1 - since / lasts) * drop / width * (1 - miss / width) * close * close * (3 - 2 * close) * (1 - distance * distance / 196);
        }
    }
    return 1 - clear;
}
Off strings_off(const Shot& s)
{
    CpuRain rain(yard(false), &s.world.box);
    const CpuImage picture = draw(s, rain);
    const ViewRays v = view_of(s.pose, kPicture);
    const double pixel = 2 * glm::length(dvec3(v.down)) / kPicture.height;
    Off o;
    double touched = 0;
    for (uint32_t y = 0; y < kPicture.height; ++y) {
        for (uint32_t x = 0; x < kPicture.width; ++x) {
            const dvec3 ray = ray_of(v, x, y);
            const double hides = hidden_by(s.drips, s.amount, s.clock, dvec3(v.camera), glm::normalize(ray), seen(s.world, v, ray), pixel);
            const double got = 1 - picture.pixels[size_t{y} * kPicture.width + x].r, wrong = std::abs(got - hides);
            o.worst = std::max(o.worst, wrong);
            o.covered += hides / (kPicture.width * kPicture.height);
            if (hides == 0 && got == 0) continue;
            o.rms += wrong * wrong;
            touched += 1;
        }
    }
    o.rms = std::sqrt(o.rms / std::max(touched, 1.0));
    return o;
}
void strings()
{
    // The edge of an awning 2 m before the camera, 2.4 m up; under a part of it something 0.8 m high.
    std::vector<Drip> edge;
    for (uint32_t i = 0; i < 16; ++i) edge.push_back({.from = {-1.2f + 0.15f * static_cast<float>(i), 2.4f, -2}, .lands = i < 6 ? 0.8f : 0.0f, .rate = i % 3 == 0 ? 2.5f : 11.0625f, .own = i});
    Shot s = {.world = dark(), .pose = {.position = {0, 1.4f, 0}, .fov_y = 60}, .parts = kDrips, .drips = edge};
    s.world.distance = [](dvec3 p, dvec3 d) { return std::min(d.z < 0 ? (-6 - p.z) / d.z : 1e9, d.y < 0 ? -p.y / d.y : 1e9); };
    double worst = 0, rms = 0, covered = 0;
    for (const float pitch : {0.0f, 25.0f}) {               // without the ground, where splashes are
        for (const double clock : {0.0, 12.34, 255.97, 1e6 + 0.21}) {
            s.pose.pitch = pitch;
            s.clock = clock;
            const Off o = strings_off(s);
            worst = std::max(worst, o.worst);
            rms = std::max(rms, o.rms);
            covered += o.covered / 8;
        }
    }
    expect(rms < 0.004 && worst < 0.04 && covered > 0.0005, text("every drop of a string where it should be: %.4f off (rms), %.3f at most; they hide %.2f %% of the picture", rms, worst, 100 * covered));
    s.pose.pitch = 0;
    s.clock = 12.34;
    const auto wrong = [&](uint32_t mistake) {
        Shot other = s;
        other.mistake = mistake;
        return strings_off(other).rms;
    };
    const double floats = wrong(312), falls_on = wrong(313), in_step = wrong(314);
    expect(floats > 5 * rms, text("drops that do not get faster (312): %.4f", floats));
    expect(falls_on > 5 * rms, text("drops that fall through what is below (313): %.4f", falls_on));
    expect(in_step > 5 * rms, text("all strings in step (314): %.4f", in_step));
    Shot light = s;
    light.amount = 0.3f;
    const double some = strings_off(light).covered / strings_off(s).covered;
    expect(some > 0.1 && some < 0.5 && strings_off(light).rms < 0.004, text("in light rain (0.3) %.2f times as many", some));

    // Where they land they splash, on the ground and not at 0.8 m, where nothing is seen.
    Shot down = s;
    down.pose.pitch = -38;
    down.drips.erase(down.drips.begin(), down.drips.begin() + 6);
    for (Drip& d : down.drips) d.from.y = 0.001f, d.rate = 11;     // the drops themselves out of sight
    CpuRain rain(yard(false), &down.world.box);
    const auto splashed = [&](const Shot& shot) {
        const CpuImage picture = draw(shot, rain);
        return std::count_if(picture.pixels.begin(), picture.pixels.end(), [](const glm::vec4& p) { return p.r < 0.999f; });
    };
    Shot above = down;
    for (Drip& d : above.drips) d.lands = 0.8f, d.from.y = 0.801f;
    const auto on_ground = splashed(down), in_the_air = splashed(above);
    expect(on_ground > 30 && in_the_air < on_ground / 4, text("they splash: %d pixels; where nothing is there %d", static_cast<int>(on_ground), static_cast<int>(in_the_air)));
    Shot none = s;
    none.drips.clear();
    none.parts = kStreaks | kDrips;
    Shot streaks = s;
    streaks.parts = kStreaks;
    expect(draw(none, rain).pixels == draw(streaks, rain).pixels, "without edges the rain is as it was, bit for bit");
}

// ---- Light ----------------------------------------------------------------------------

void shines()
{
    Shot white = {.world = dark(), .frames = 60};
    white.world.sky = uniform_sky();
    white.world.light.sun_light = {0, 0, 0, 1};
    CpuRain rain(yard(false), &white.world.box);
    const CpuImage over_white = draw(white, rain);
    const ViewRays from = view_of(white.pose, kPicture);
    double worst = 0;
    for (uint32_t y = 0; y < kPicture.height; ++y) {
        for (uint32_t x = 0; x < kPicture.width; ++x) {
            const dvec3 ray = ray_of(from, x, y);
            const auto drops = drops_along(rain.map(), 1, white.clock, dvec3(from.camera), glm::normalize(ray), seen(white.world, from, ray), 2 * glm::length(dvec3(from.down)) / kPicture.height);
            worst = std::max(worst, std::abs(over_white.pixels[size_t{y} * kPicture.width + x].r - (3 - 2 * clear_through(drops))));
        }
    }
    expect(worst < 0.03, text("in white light each drop is three times as bright as what it hides: off by %.4f", worst));

    // By the light of two lamps: the mean of the picture against the exact
    // light at every drop. Cells of half a metre cannot do better than about.
    static const World lamps = lamp_world();
    Shot neon = {.world = lamps, .pose = {.position = {0, 1.7f, 2}, .fov_y = 50}, .surface = 0, .frames = 300};
    CpuRain lit(yard(false), &lamps.box);
    const CpuImage picture = draw(neon, lit);
    const ViewRays v = view_of(neon.pose, kPicture);
    const double pixel = 2 * glm::length(dvec3(v.down)) / kPicture.height;
    const auto arriving = lamps_in(lamps, {.forward = 0.0f}, {0, 0, 1});
    double got = 0, right = 0;
    for (uint32_t y = 0; y < kPicture.height; ++y) {
        for (uint32_t x = 0; x < kPicture.width; ++x) {
            const dvec3 ray = ray_of(v, x, y), d = glm::normalize(ray);
            got += picture.pixels[size_t{y} * kPicture.width + x].r;
            double through = 1;
            for (const Drop& drop : drops_along(lit.map(), 1, neon.clock, dvec3(v.camera), d, seen(lamps, v, ray), pixel)) {
                right += 3 * through * drop.hides * arriving(dvec3(v.camera) + d * drop.distance).r;
                through *= 1 - drop.hides;
            }
        }
    }
    expect(std::abs(got / right - 1) < 0.15, text("lit by two lamps: %+.1f %% of the exact light", 100 * (got / right - 1)));
}

// In a map of 120 by 150 metres only the cells around the camera get new light: all from which drops may be lit that one can see,
// each as often as before, and also when the camera walks on.
void lit_around()
{
    RainMap town = {.corner = {-60, -75}, .per_metre = 4, .size = {480, 600}};
    town.squares.assign(size_t{480} * 600, {.height = 0});
    const World open = dark();
    struct Told {
        int missed = 0, uneven = 0;
        double share = 0;
    };
    const auto walk = [&](uint32_t mistake) {
        CpuRain rain(town, &open.box);
        const RainGrid& grid = rain.grid();
        const uint32_t all = grid.cells.x * grid.cells.y * grid.cells.z;
        CpuGBuffer g({4, 4});
        std::vector<float> before(all);
        std::vector<uint8_t> was_near(all);
        std::mt19937 random(9);
        Told told;
        uint32_t every = 0, threads = 0;
        for (uint32_t frame = 0; frame < 8 + 40 * 8; ++frame) {
            CpuImage picture = filled({4, 4}, 0);
            const glm::vec3 eye = {-30 + 0.15f * static_cast<float>(frame), 1.6f, 20 - 0.1f * static_cast<float>(frame)};
            rain.draw(g, picture, open.scene(), view_of({.position = eye}, {4, 4}), open.light, 0, rain.data(1, 1, mistake));
            if (frame < 8) continue;
            const RainTurns now = rain_turns(grid, eye, frame);
            every = now.every, threads = now.threads();
            if ((frame - 7) % every != 0) continue;
            // Once in so many frames everybody near has had one turn; whoever was near all the time exactly one.
            for (int i = 0; i < 300; ++i) {
                const auto dice = [&] { return static_cast<float>(random() % 2001) / 1000 - 1; };
                glm::vec3 way = {dice(), dice(), dice()};
                if (glm::length(way) > 1 || glm::length(way) < 0.01f) continue;
                const glm::vec3 at = glm::max(eye + way * 14.0f, glm::vec3(-1e9f, 0.01f, -1e9f));
                const glm::vec3 place = glm::clamp((at - glm::vec3(grid.corner)) * grid.corner.w - 0.5f, glm::vec3(0), glm::vec3(grid.cells) - 1.001f);
                for (uint32_t corner = 0; corner < 8; ++corner) {
                    const glm::uvec3 c = glm::min(glm::uvec3(place) + glm::uvec3(corner & 1, corner >> 1 & 1, corner >> 2), grid.cells - 1u);
                    const uint32_t number = (c.y * grid.cells.z + c.z) * grid.cells.x + c.x;
                    told.missed += rain.cells()[number].w <= 8;
                }
            }
            for (uint32_t number = 0; number < all; ++number) {
                const glm::uvec3 c = {number % grid.cells.x, number / (grid.cells.x * grid.cells.z), number / grid.cells.x % grid.cells.z};
                const bool near_now = glm::all(glm::greaterThanEqual(c, now.first)) && glm::all(glm::lessThan(c, now.first + now.count));
                if (near_now && was_near[number] && rain.cells()[number].w < kRainMemory) told.uneven += std::abs(rain.cells()[number].w - before[number] - 1) > 1.01f;
                was_near[number] = near_now;
                before[number] = rain.cells()[number].w;
            }
        }
        told.share = static_cast<double>(threads) / kRainCellsPerFrame;
        return told;
    };
    const Told right = walk(0), stands = walk(kBreakRainLitWhereItBegan);
    expect(right.missed == 0 && right.uneven == 0 && right.share < 0.1, text("in a town %.1f %% of the threads: %d cells missed, %d with too few or too many turns", 100 * right.share, right.missed, right.uneven));
    expect(stands.missed > 100, text("only where the camera was at first (565): %d cells missed", stands.missed));
}

// ---- Harmless whatever comes ------------------------------------------------------------

void bounds()
{
    constexpr float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    bool plain = true;
    for (const CameraPose& pose : {CameraPose{.position = {0, 1, 0}, .pitch = 90}, {.position = {0, 1, 0}, .pitch = -90}, {.position = {1e6f, 2, -1e6f}}, {.position = {0, -300, 0}, .pitch = 45}, {.position = {19.99f, 1, 19.99f}, .yaw = -135}}) {
        for (const float amount : {1.0f, 50.0f, inf, nan, -1.0f}) {
            Shot s = {.world = dark(), .pose = pose, .amount = amount, .surface = 0.5f, .lamps = 1000};
            s.world.sky = uniform_sky();
            s.world.light.sun_light = {3, 3, 3, 1};
            s.world.distance = [](dvec3, dvec3) { return 1e9; };
            CpuRain rain(yard(true), &s.world.box);
            for (const glm::vec4& p : draw(s, rain).pixels) plain = plain && p.r >= 0 && p.r < 10;
        }
    }
    expect(plain, "straight up and down, far away, below the ground, at the map's edge, damaged amounts");
    CpuRain nowhere({}, nullptr);
    expect(nowhere.data(1, 0, 0).amount == 0 && nowhere.grid().cells.x == 0, "without a map there is no rain");
    for (const glm::uvec2 size : {glm::uvec2(1, 1), glm::uvec2(1024, 1), glm::uvec2(1024, 1024)}) {
        const RainGrid grid = rain_grid({.corner = {0, 0}, .per_metre = 5, .size = size, .squares = std::vector<RainSquare>(size_t{size.x} * size.y, {1.0f})});
        expect(uint64_t{grid.cells.x} * grid.cells.y * grid.cells.z <= kMaxRainCells && grid.cells.x * grid.cells.y * grid.cells.z > 0,
               text("light for %u x %u squares: %u x %u x %u cells", size.x, size.y, grid.cells.x, grid.cells.y, grid.cells.z));
    }
    // A shaft of one square metre beside the yard: the light belongs over the yard.
    RainMap shaft = yard(true);
    for (size_t i = 0; i < 100; ++i) shaft.squares[i].height = -20.0f;
    expect(rain_grid(yard(true)).corner.y == 0 && rain_grid(shaft).corner.y == 0, text("a shaft does not pull the light down: it begins at %.1f m", rain_grid(shaft).corner.y));
    // Where things move, lamps may: old light is gone after about two seconds.
    for (const bool moves : {false, true}) {
        const RainGrid grid = rain_grid(yard(false));
        const uint32_t count = grid.cells.x * grid.cells.y * grid.cells.z;
        PathScene scene;
        scene.moves = moves;
        RainPast past;
        RainFrame frame;
        uint32_t turns = 0;
        for (int i = 0; i < 1000; ++i) frame = rain_frame(grid, rain_data(yard(false), 1, 1, 0, 0), {}, {16, 16}, {}, scene, 0, past, turns);
        const float seconds = static_cast<float>(frame.options.y * frame.near_first.w) / 60.0f;
        expect(turns > 0 && turns <= count / frame.near_first.w + grid.cells.y * grid.cells.z, text("of %u cells %u have a turn in one frame", count, turns));
        expect(moves ? seconds > 0.5f && seconds < 2.5f : frame.options.y == kRainMemory, text("light is kept for %u turns, %.1f s, if things %s", frame.options.y, seconds, moves ? "move" : "rest"));
    }
}

}   // namespace

int main()
{
    falls();
    splashes();
    strings();
    shines();
    lit_around();
    bounds();
    expect(CpuImage::faults == 0, text("%u accesses outside an image", CpuImage::faults.load()));
    std::printf("%s\n", g_failures == 0 ? "rain ok" : "rain WRONG");
    return g_failures == 0 ? 0 : 1;
}
