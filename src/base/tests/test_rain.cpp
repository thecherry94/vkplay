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

// All drops that a line of sight meets, the nearest first, and how much of each it sees.
constexpr double kHides = 0.12, kShines = 1.1;
struct Drop {
    double distance, share;
};
// How wide a drop is drawn: at least as wide as a pixel, and blurred by a lens of 6 mm if it is closer than 4 m.
double drop_width(double pixel, double t) { return std::max(pixel * t, 0.003 + 0.006 * std::max(1 - t / 4, 0.0)); }
std::vector<Drop> drops_along(const RainMap& map, double amount, double clock, dvec3 o, dvec3 way, double seen, double pixel, dvec2 lean = {0.045, -0.02})
{
    const dvec2 from = dvec2(o.x, o.z) - lean * o.y, along = dvec2(way.x, way.z) - lean * way.y;
    const int64_t mx = static_cast<int64_t>(std::floor(from.x / 0.25)), mz = static_cast<int64_t>(std::floor(from.y / 0.25));
    std::vector<Drop> found;
    for (int64_t z = mz - 52; z <= mz + 52; ++z) {
        for (int64_t x = mx - 52; x <= mx + 52; ++x) {
            const dvec3 r = rain_random(x, z, 0);
            if (r.z >= amount) continue;
            const dvec2 line = (dvec2(x, z) + 0.1 + 0.8 * dvec2(r)) * 0.25;
            const double t = glm::dot(line - from, along) / glm::dot(along, along);
            const double first = 7 * r.x + 3 * r.y, reach = 7 + 5 * (first - std::floor(first));       // each row fades out in a distance of its own
            if (t <= 0.4 || t >= std::min(seen, reach)) continue;
            const double y = o.y + t * way.y, row = 3 * (y + 8 * std::fmod(clock, 256.0)) + first, falling = (row - std::floor(row)) * 2;    // 1/3 m apart, 1/6 m long
            const dvec3 own = rain_random(x, z, 1 + static_cast<uint32_t>(static_cast<int64_t>(std::floor(row)) & 1023));
            const double width = drop_width(pixel, t), miss = std::abs(((line - from).x * along.y - (line - from).y * along.x) / glm::length(along) + 0.008 * (own.y - 0.5) * (falling - 0.5));
            if (miss >= width) continue;
            if (falling >= 1 || !open_to_sky(map, glm::vec3(line.x + lean.x * y, y, line.y + lean.y * y))) continue;
            const double clear = std::clamp((t - 0.4) / 1.1, 0.0, 1.0);
            found.push_back({t, 0.003 / width * (1 - miss / width) * 4 * falling * (1 - falling) * (0.15 + 0.85 * own.x * own.x) * clear * clear * (3 - 2 * clear) * (1 - t * t / (reach * reach))});
        }
    }
    std::sort(found.begin(), found.end(), [](const Drop& a, const Drop& b) { return a.distance < b.distance; });
    return found;
}
double clear_through(const std::vector<Drop>& drops)
{
    double clear = 1;
    for (const Drop& d : drops) clear *= 1 - kHides * d.share;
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
    dvec3 from, to;             // where it flies while the picture is taken, seen from there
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
                    const double angle = 6.283185307 * r.x, outwards = 0.1 + 0.3 * r.y, up = 0.5 + 0.75 * r.z;
                    const auto place = [&](double s) { return dvec3(std::cos(angle) * outwards * s, up * s - 4.905 * s * s, std::sin(angle) * outwards * s); };
                    if (place(t).y >= 0) one.push_back({{at.x, ground, at.y}, place(std::max(t - 1.0 / 48, 0.0)), place(t)});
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
                    const auto seen_from_here = [&](dvec3 p) {               // beside the line of sight
                        const dvec3 off = to + p - way * distance;
                        return off - way * glm::dot(off, way);
                    };
                    const dvec3 a = seen_from_here(d.from), b = seen_from_here(d.to), flies = b - a;
                    const double metres = glm::length(flies), miss = glm::length(a + flies * std::clamp(-glm::dot(a, flies) / std::max(metres * metres, 1e-12), 0.0, 1.0));
                    if (miss < width) share += 0.003 * 0.003 / (width * (width + metres)) * 1.5 * (1 - miss / width);
                }
                clear *= 1 - 0.3 * std::min(share, 1.0) * (1 - distance * distance / 64);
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
    const double roofs = wrong({.world = dark(), .pose = to_roof, .roof = true}, 200), stands = wrong({.world = dark()}, 201), thick = wrong({.world = dark()}, 202), walls = wrong({.world = dark(1.5)}, 203), sharp = wrong({.world = dark(1.5), .pose = {.position = {0.3f, 1.6f, 0.2f}, .yaw = 20, .fov_y = 8}}, 682);
    expect(roofs > 5 * rms, text("falls through roofs (200): %.4f", roofs));
    expect(stands > 5 * rms, text("stands still (201): %.4f", stands));
    expect(thick > 20 * rms, text("as bright however thin (202): %.4f", thick));
    expect(walls > 5 * rms, text("seen through walls (203): %.4f", walls));
    expect(sharp > 5 * rms, text("close drops as sharp as distant ones (682): %.4f", sharp));
    // In a gust they slant (rain_leans in base/wind.h).
    const glm::vec2 gust = rain_leans({0.6f, -1.8f}), against = rain_leans({0.6f, -1.8f}, 429);
    const Off slanting = off({.world = dark(), .roof = true, .leans = gust, .right_leans = gust}), other_way = off({.world = dark(), .leans = against, .right_leans = gust});
    expect(slanting.rms < 0.002, text("in a gust they slant, and are where they should be: %.5f off", slanting.rms));
    expect(other_way.rms > 5 * rms, text("they lean against the wind (429): %.4f", other_way.rms));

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
        for (uint32_t i = 0; i < kRainDirections; ++i) {
            sum += some.rows_in(i);
            most = std::max(most, some.rows_in(i));
        }
        expect(most <= kRainRows && (height < 1000 || sum / kRainDirections < 8), text("a picture %u pixels high: %.1f rows of drops for each pixel instead of 70 squares, at most %u", height, sum / kRainDirections, most));
    }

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
            const double lets_go = (static_cast<double>(n) + 0.5 * r.x - first) / d.rate, since = now - lets_go - arrives, lasts = 1.0 / 48 + 0.0048 / std::max(speed, 0.1);
            if (r.y >= amount || since <= 0 || since >= lasts) continue;
            const double drop = 0.0048 * (0.8 + 0.4 * r.z), width = std::max(pixel * distance, drop);
            const double close = std::clamp((distance - 0.2) / 0.6, 0.0, 1.0);
            if (miss < width) clear *= 1 - 0.3 * 4 * since / lasts * (1 - since / lasts) * drop / width * (1 - miss / width) * close * close * (3 - 2 * close) * (1 - distance * distance / 196);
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
    expect(rms < 0.004 && worst < 0.04 && covered > 0.0002, text("every drop of a string where it should be: %.4f off (rms), %.3f at most; they hide %.2f %% of the picture", rms, worst, 100 * covered));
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
            double right = clear_through(drops), through = 1;
            for (const Drop& drop : drops) {
                right += through * kShines * drop.share;
                through *= 1 - kHides * drop.share;
            }
            worst = std::max(worst, std::abs(over_white.pixels[size_t{y} * kPicture.width + x].r - right));
        }
    }
    expect(worst < 0.05, text("in white light each drop adds what it should: off by %.4f", worst));

    // By the light of two lamps: the mean of the picture against the exact
    // light at every drop. Cells of 0.7 metres cannot do better than about, and in a picture as coarse as this one a
    // pixel meets a dozen drops, but asks for the light of the brightest alone.
    static const World lamps = lamp_world();
    Shot neon = {.world = lamps, .pose = {.position = {0, 1.7f, 2}, .fov_y = 50}, .surface = 0, .frames = 300};
    const ViewRays v = view_of(neon.pose, kPicture);
    const double pixel = 2 * glm::length(dvec3(v.down)) / kPicture.height;
    double right = 0;
    for (uint32_t y = 0; y < kPicture.height; ++y) {
        for (uint32_t x = 0; x < kPicture.width; ++x) {
            const dvec3 ray = ray_of(v, x, y), d = glm::normalize(ray);
            const auto arriving = lamps_in(lamps, {.forward = 0.0f}, d), seen_in_drop = lamps_in(lamps, {.forward = 0.0f}, d, 1.5);
            const auto bright = [](dvec3 light) { return glm::dot(light, dvec3(0.2126, 0.7152, 0.0722)); };
            double through = 1;
            for (const Drop& drop : drops_along(yard(false), 1, neon.clock, dvec3(v.camera), d, seen(lamps, v, ray), pixel)) {
                const dvec3 at = dvec3(v.camera) + d * drop.distance, all = arriving(at);
                right += kShines * through * drop.share * all.r * std::max(bright(seen_in_drop(at)) / std::max(bright(all), 1e-9), 0.1);
                through *= 1 - kHides * drop.share;
            }
        }
    }
    const auto all_light = [](const CpuImage& picture) {
        double sum = 0;
        for (const glm::vec4& p : picture.pixels) sum += p.r;
        return sum;
    };
    const auto off_by = [&](uint32_t mistake) {
        CpuRain lit(yard(false), &lamps.box);
        neon.mistake = mistake;
        return all_light(draw(neon, lit)) / right - 1;
    };
    const double off = off_by(0), scattered = off_by(681);
    expect(std::abs(off) < 0.2, text("lit by two lamps behind the rain: %+.1f %% of the exact light", 100 * off));
    expect(scattered < 2 * off, text("as if drops threw light to all sides (681): %+.1f %%", 100 * scattered));

    // Somebody walks 16 metres to the same place: cells come into reach, others are left behind.
    const auto after_a_walk = [&](uint32_t mistake) {
        CpuRain lit(yard(false), &lamps.box);
        CpuImage picture;
        for (int i = 64 + 16; i >= 0; --i) {
            CameraPose pose = neon.pose;
            pose.position.z += 0.25f * static_cast<float>(std::max(i - 16, 0));
            const ViewRays way = view_of(pose, kPicture);
            CpuGBuffer g = gbuffer_of(lamps, way);
            picture = filled(kPicture, 0);
            RainData falls = lit.data(1, neon.clock, mistake);
            falls.parts = kStreaks;
            lit.draw(g, picture, lamps.scene(), way, lamps.light, neon.lamps, falls);
        }
        return all_light(picture) / right - 1;
    };
    const double walked = after_a_walk(0), left_behind = after_a_walk(680);
    expect(std::abs(walked - off) < 0.05, text("the same after a walk: %+.1f %%", 100 * walked));
    expect(std::abs(left_behind - off) > 0.2, text("with the light of cells that were left behind (680): %+.1f %%", 100 * left_behind));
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
    expect(nowhere.data(1, 0, 0).amount == 0, "without a map there is no rain");
    // Where things move, lamps may: old light is gone after about two seconds.
    for (const bool moves : {false, true}) {
        PathScene scene;
        scene.moves = moves;
        RainPast past;
        RainFrame frame;
        uint32_t turns = 0;
        for (int i = 0; i < 1000; ++i) frame = rain_frame(rain_data(yard(false), 1, 1, 0, 0), {}, {16, 16}, {}, scene, 0, past, turns);
        const float seconds = static_cast<float>(frame.options.y) * static_cast<float>(kRainCellCount) / static_cast<float>(turns) / 60.0f;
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
    bounds();
    expect(CpuImage::faults == 0, text("%u accesses outside an image", CpuImage::faults.load()));
    std::printf("%s\n", g_failures == 0 ? "rain ok" : "rain WRONG");
    return g_failures == 0 ? 0 : 1;
}
