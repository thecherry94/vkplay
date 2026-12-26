// The beams of lamps that travel and vanish in the fog (shaders/beams.slang), without a GPU: against the light along each line of sight added up in small
// steps. How bright they are, whether they turn when the lamp does, and what stands in their way.
#include "base/tests/air_world.h"
#include "base/tests/free_lamps_on_cpu.h"

#include <random>

namespace {

constexpr VkExtent2D kSize = {64, 36};
constexpr FogSettings kFog = {.density = 0.04f, .height = 12, .forward = 0.5f, .passes = 0};
const CameraPose kPose = {.position = {0, 1.7f, 2}};

// A street without lamps: ground, and a wall 25 m ahead. The box, a board, throws a shadow, if it is wanted.
World street(bool box)
{
    World w;
    w.light.sun_light = {};
    if (box) w.box = {glm::vec4(-2.2f, 0, -5, 0), glm::vec4(-0.2f, 2.8f, -4.7f, 0)};
    w.distance = [](dvec3 p, dvec3 d) { return std::min(d.y < 0 ? -p.y / d.y : 1e9, d.z < 0 ? (-25 - p.z) / d.z : 1e9); };
    return w;
}

// Everybody's light at a place, turned towards the camera. The lamps are small, so their middles are enough.
std::function<dvec3(dvec3)> lamps_in(const World& w, const std::vector<FreeLamp>& lamps, dvec3 d)
{
    return [&w, &lamps, d](dvec3 p) {
        dvec3 sum(0);
        for (const FreeLamp& l : lamps) {
            const dvec3 to = dvec3(l.place) - p;
            const double r = glm::length(to);
            double cone = 1;
            if (l.cone > 0) {
                const double outer = std::cos(glm::radians(double(l.cone))), inner = std::cos(glm::radians(double(l.edge)));
                cone = std::clamp((-glm::dot(to / r, glm::normalize(dvec3(l.ahead))) - outer) / (inner - outer), 0.0, 1.0);
                cone *= cone;
            }
            if (cone == 0) continue;
            double in = 0, out = 1;
            for (int k = 0; k < 3; ++k) {
                const double a = (w.box.lo[k] - p[k]) / to[k], b = (w.box.hi[k] - p[k]) / to[k];
                in = std::max(in, std::min(a, b));
                out = std::min(out, std::max(a, b));
            }
            if (in < out) continue;
            sum += dvec3(l.light) * (cone * phase(kFog.forward, glm::dot(d, to) / r) / (r * r));
        }
        return sum;
    };
}

struct Picture {
    std::vector<dvec3> light;
    double mean = 0;                // of the green
};
Picture picture_of(const CpuImage& hdr)
{
    Picture p;
    for (const glm::vec4& pixel : hdr.pixels) p.light.push_back(dvec3(pixel)), p.mean += pixel.g / double(hdr.pixels.size());
    return p;
}
Picture right_picture(const World& w, const std::vector<FreeLamp>& lamps, const CameraPose& pose)
{
    const ViewRays v = view_of(pose, kSize);
    Picture p;
    for (uint32_t i = 0; i < kSize.width * kSize.height; ++i) {
        const dvec3 ray = ray_of(v, i % kSize.width, i / kSize.width), d = glm::normalize(ray);
        p.light.push_back(by_steps(kFog, dvec3(v.camera), d, seen(w, v, ray), lamps_in(w, lamps, d), 2000).light);
        p.mean += p.light.back().g / double(kSize.width * kSize.height);
    }
    return p;
}
// Root mean square, as a share of the mean light. Right beside a lamp light grows without end, and a picture whose fog is found for one pixel in four
// cannot say how bright one of them is there: what is more than four times the mean counts as that.
double apart(const Picture& a, const Picture& right)
{
    const double most = 4 * right.mean;
    double sum = 0;
    for (size_t i = 0; i < a.light.size(); ++i) sum += std::pow(std::min(a.light[i].g, most) - std::min(right.light[i].g, most), 2);
    return std::sqrt(sum / double(a.light.size())) / right.mean;
}

// How much too bright the picture is as a whole, likewise.
double brighter(const Picture& a, const Picture& right)
{
    const double most = 4 * right.mean;
    double sum = 0, all = 0;
    for (size_t i = 0; i < a.light.size(); ++i) sum += std::min(a.light[i].g, most), all += std::min(right.light[i].g, most);
    return sum / all - 1;
}

// Lamps whose place depends on the frame, and the camera as well.
struct Film {
    const World& world;
    std::function<std::vector<FreeLamp>(uint32_t)> lamps;
    std::function<CameraPose(uint32_t)> camera = [](uint32_t) { return kPose; };
    uint32_t mistake = 0;
    bool apart = false;         // Fog::beams_apart

    // The last picture of so many, and the mean of the last `averaged`.
    std::pair<Picture, Picture> last(uint32_t frames, uint32_t averaged = 1) const
    {
        CpuFog fog(kSize, &world.box);
        fog.beams_apart = apart;
        CpuFreeLamps card;
        FogSettings s = kFog;
        s.mistake = mistake;
        Picture mean, now;
        mean.light.resize(size_t{kSize.width} * kSize.height);
        for (uint32_t f = 0; f < frames; ++f) {
            const std::vector<FreeLamp> all = lamps(f);
            const ViewRays v = view_of(camera(f), kSize);
            CpuGBuffer g = gbuffer_of(world, v);
            PathScene scene = world.scene();
            scene.lights.free = card.draw(all, glm::vec3(v.camera), mistake);
            CpuImage hdr = filled(kSize, 0);
            fog.draw(g, hdr, scene, v, world.light, f, s);
            if (f + averaged < frames) continue;
            now = picture_of(hdr);
            for (size_t i = 0; i < mean.light.size(); ++i) mean.light[i] += now.light[i] / double(averaged);
            mean.mean += now.mean / averaged;
        }
        return {now, mean};
    }
};

FreeLamp torch(float yaw)
{
    const float a = glm::radians(yaw);
    return {.place = {0.25f, 1.4f, 1.7f}, .radius = 0.02f, .light = {90, 80, 60}, .ahead = {-std::sin(a), 0.02f, -std::cos(a)}, .cone = 25, .edge = 6};
}
std::vector<FreeLamp> few()
{
    return {torch(8), {.place = {3, 0.8f, -9}, .radius = 0.05f, .light = {40, 60, 80}, .ahead = {-1, 0.05f, 0.3f}, .cone = 30, .edge = 12}, {.place = {-2.5f, 2.6f, -7}, .radius = 0.04f, .light = {4, 5, 3}}};
}
std::vector<FreeLamp> many()
{
    std::mt19937 random(4);
    const auto next = [&] { return static_cast<float>(random() >> 8) / 16777216.0f; };
    std::vector<FreeLamp> all;
    for (int i = 0; i < 40; ++i) {
        const float x = 16 * next() - 8, y = 0.5f + 3 * next(), z = 2 - 26 * next(), power = 1 + 4 * next(), yaw = 6.28f * next();
        all.push_back({.place = {x, y, z}, .radius = 0.05f, .light = power * glm::vec3(1, 0.8f, 0.5f), .ahead = {std::sin(yaw), -0.4f, std::cos(yaw)}, .cone = i % 2 ? 40.0f : 0.0f, .edge = 10});
    }
    return all;
}

void brightness()
{
    for (const bool box : {false, true}) {
        const World w = street(box);
        const Picture right = right_picture(w, few(), kPose);
        const Film film = {w, [](uint32_t) { return few(); }};
        const auto [one, mean] = film.last(40, 30);
        expect(std::abs(brighter(mean, right)) < 0.02 && apart(mean, right) < 0.15 && apart(one, mean) < 0.12,
               text("three lamps%s: light %+.1f %%, pixels %.1f %% apart, and one frame %.1f %% from the mean", box ? " and a board" : "", 100 * brighter(mean, right), 100 * apart(mean, right), 100 * apart(one, mean)));
    }
    // Past the denoiser nothing may wander from frame to frame, and the steps are off by a little instead.
    {
        const World open = street(false);
        const Picture right = right_picture(open, few(), kPose);
        const auto [one, mean] = Film{.world = open, .lamps = [](uint32_t) { return few(); }, .apart = true}.last(12, 4);
        expect(std::abs(brighter(mean, right)) < 0.03 && apart(mean, right) < 0.15 && apart(one, mean) < 0.002, text("the same past the denoiser: light %+.1f %%, pixels %.1f %% apart, and one frame %.2f %% from the mean", 100 * brighter(mean, right), 100 * apart(mean, right), 100 * apart(one, mean)));
    }
    const World w = street(false), post = street(true);
    const Picture all = right_picture(w, many(), kPose);
    const auto [one, mean] = Film{w, [](uint32_t) { return many(); }}.last(40, 30);
    // Each piece of a line knows its eight strongest, and they stand for the others: that is not exact.
    expect(std::abs(brighter(mean, all)) < 0.1 && apart(mean, all) < 0.2 && apart(one, mean) < 0.22, text("40 lamps: light %+.1f %%, pixels %.1f %% apart, one frame %.1f %% from the mean", 100 * brighter(mean, all), 100 * apart(mean, all), 100 * apart(one, mean)));

    const Picture right = right_picture(w, few(), kPose), behind = right_picture(post, few(), kPose);
    const struct {
        uint32_t number;
        const char* what;
    } wrong[] = {{960, "no lamp has a cone"}, {970, "each step gets as much light, however far from the lamp"}};
    for (const auto& m : wrong) {
        const Picture got = Film{w, [](uint32_t) { return few(); }, [](uint32_t) { return kPose; }, m.number}.last(12, 4).second;
        expect(std::abs(got.mean / right.mean - 1) > 0.05, text("mistake %u, %s, is noticed: light off by %+.0f %%", m.number, m.what, 100 * (got.mean / right.mean - 1)));
    }
    const Picture pieces = Film{w, [](uint32_t) { return many(); }, [](uint32_t) { return kPose; }, 971}.last(12, 4).second;
    expect(pieces.mean / all.mean > 1.2, text("mistake 971, pieces of a line overlap, is noticed: light off by %+.0f %%", 100 * (pieces.mean / all.mean - 1)));
    const Picture through = Film{post, [](uint32_t) { return few(); }, [](uint32_t) { return kPose; }, 973}.last(12, 4).second;
    expect(std::abs(through.mean / behind.mean - 1) > 0.02, text("mistake 973, beams go through walls, is noticed: light off by %+.1f %%", 100 * (through.mean / behind.mean - 1)));
}

// A torch that turns by 3 degrees per frame, 180 in a second: what is left of its beam where it was?
void turning()
{
    const World w = street(false);
    const auto yaw = [](uint32_t f) { return 3.0f * static_cast<float>(f) - 40.0f; };
    constexpr uint32_t kLast = 24;
    const Picture right = right_picture(w, {torch(yaw(kLast))}, kPose), before = right_picture(w, {torch(yaw(kLast - 1))}, kPose);
    const Picture got = Film{w, [&](uint32_t f) { return std::vector<FreeLamp>{torch(yaw(f))}; }}.last(kLast + 1).first;
    // 0: as it should be; 1: as it was a frame ago.
    double late = 0, change = 0;
    for (size_t i = 0; i < got.light.size(); ++i) {
        const double step = before.light[i].g - right.light[i].g;
        late += (got.light[i].g - right.light[i].g) * step;
        change += step * step;
    }
    expect(std::abs(late / change) < 0.25 && apart(got, right) < 0.15, text("a torch that turns by 180 degrees in a second: its beam is %.2f frames late, pixels %.1f %% off", late / change, 100 * apart(got, right)));
    // It goes out, and nothing is left; it comes on, and is there.
    const Picture gone = Film{w, [&](uint32_t f) { return f < 20 ? std::vector<FreeLamp>{torch(0)} : std::vector<FreeLamp>{}; }}.last(21).first;
    const Picture there = Film{w, [&](uint32_t f) { return f < 20 ? std::vector<FreeLamp>{} : std::vector<FreeLamp>{torch(0)}; }}.last(21).first;
    expect(gone.mean == 0 && std::abs(there.mean / right_picture(w, {torch(0)}, kPose).mean - 1) < 0.03, text("switched off, %.4f is left in the next frame; switched on, all is there", gone.mean));
}

// Somebody walks past the board, which stands in the light of a lamp behind it.
void shadows()
{
    const World w = street(true);
    const std::vector<FreeLamp> lamp = {{.place = {-0.7f, 1.6f, -8}, .radius = 0.03f, .light = {60, 60, 60}}};
    constexpr uint32_t kFrames = 30;
    const auto walks = [](uint32_t f) { return CameraPose{.position = {-1.5f + 0.05f * static_cast<float>(f), 1.7f, 1}, .yaw = 2.0f * (static_cast<float>(f) - 25)}; };
    const Picture right = right_picture(w, lamp, walks(kFrames - 1));
    double off[2];
    for (const uint32_t mistake : {0u, 974u}) off[mistake != 0] = apart(Film{w, [&](uint32_t) { return lamp; }, walks, mistake}.last(kFrames).first, right);
    expect(off[0] < 0.35 && off[1] > 1.15 * off[0], text("past a board with a lamp behind it: pixels %.0f %% off, and %.0f %% if what was seen stays where it was (974)", 100 * off[0], 100 * off[1]));
}

}   // namespace

int main()
{
    brightness();
    turning();
    shadows();
    std::printf("%d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
