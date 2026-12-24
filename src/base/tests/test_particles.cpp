// Tests fire and sparks (base/particles.h) without a GPU: their file, when they glow, where
// each spark is, and what a line of sight collects in the flames. The flames are written down here a
// second time, in double precision, and added up in small steps; the shader takes 24. Every
// deliberate mistake must be noticed by the test it is listed with.
#include "base/particles.h"
#include "base/tests/tone_curves.h"
#include "base/wind.h"
#include "base/tests/cpu_shader.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

extern "C" void cs_sparks(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_flames(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_shown(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

using glm::dvec2, glm::dvec3, glm::vec3, glm::vec4;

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
constexpr double kPi = 3.14159265358979323846;
constexpr uint32_t kNobody = 0xffffffff;

// ---- The file ----------------------------------------------------------------------

void files()
{
    ParticleLines lines;
    uint32_t line = 0;
    expect(parse_particles("# nothing but words\n\nflames 1 2 3  0.5 0.1 0.4 0.05  # a ring\nsparks 0 1 0, 0.2 12 2.5\r\ncontact 0 3 0 0.1 -0.3 0 14\n"
                           "glow fire old embers  # in the hearth\nglow contact tube\nwater -0.25\nwind 0.5 -2\n", lines, line) && line == 0,
           "a file with one line of each kind is understood");
    expect(lines.flames.size() == 1 && lines.flames[0].middle == vec3(1, 2, 3) && lines.flames[0].lean == 0.05f && lines.sparks.size() == 2 &&
               lines.sparks[0].towards.y == 2.5f && lines.sparks[1].kind == SparkKind::Contact && lines.sparks[1].every == 14 && lines.glows.size() == 2 &&
               lines.glows[0].material == "old embers" && lines.waters.size() == 1 && lines.waters[0] == -0.25f && lines.wind == glm::vec2(0.5f, -2.0f),
           "and every number is where it belongs");
    const std::pair<const char*, const char*> wrong[] = {
        {"flames 1 2 3 0.5 0.1 0.4\n", "a number is missing"}, {"flames 1 2 3 0.5 0.1 0.4 0 7\n", "one too many"}, {"flames 1 2 3 0.5 0 0.4 0\n", "a fire without a width"},
        {"flames 1 2 nan 0.5 0.1 0.4 0\n", "no number"}, {"flames 1 2 3x 0.5 0.1 0.4 0\n", "a letter behind a number"}, {"fire 1 2 3 0.5 0.1 0.4 0\n", "an unknown word"},
        {"sparks 0 0 0 0.1 1e9 2\n", "far too many sparks"}, {"contact 0 0 0 0 0 0 1\n", "a contact that never rests"}, {"glow fire \n", "nobody glows"}, {"glow sun x\n", "follows nobody"}, {"wind 40 0\n", "a hurricane"},
        {"flames 0 0 0 1 1 1 0\nflames 0 0 0 1 1 1 0\nflames 0 0 0 1 1 1 0\nflames 0 0 0 1 1 1 0\nflames 0 0 0 1 1 1 0\n", "a fifth fire"},
        {"sparks 0 0 0 1 200 1\nsparks 0 0 0 1 200 1\nsparks 0 0 0 1 200 1\n", "more sparks than there are numbers for"},
    };
    for (const auto& [file, why] : wrong) {
        ParticleLines kept = lines;
        expect(!parse_particles(file, kept, line) && line > 0 && kept.flames.size() == lines.flames.size(), text("refused: %s (line %u)", why, line));
    }
}

// ---- When it glows -------------------------------------------------------------------

void levels()
{
    double sum = 0, least = 10, most = 0, before = fire_level(0), turns = 0, rises = 1;
    constexpr int kSteps = 120 * 600;
    for (int i = 1; i <= kSteps; ++i) {
        const double now = fire_level(i / 120.0);
        sum += now / kSteps;
        least = std::min(least, now);
        most = std::max(most, now);
        if ((now - before) * rises < 0) {
            rises = -rises;
            ++turns;
        }
        before = now;
    }
    const double each_second = turns / 2 / 600;
    expect(std::abs(sum - 1) < 0.03 && least > 0.5 && most < 1.5, text("a fire is as bright as the file says, on average (%.3f), from %.2f to %.2f", sum, least, most));
    expect(each_second > 1 && each_second < 10, text("it goes up and down %.1f times a second", each_second));
    expect(fire_level(123456.5) == fire_level(123456.5) && fire_level(86400 * 30.0) != fire_level(86400 * 30.0 + 0.05), "it burns on after a month");

    // The loose contact: seldom, unevenly, and no strobe.
    constexpr double kEvery = 14;
    double last = -1, shortest = 1e9, longest = 0, dark = 0;
    int flashes = 0, worst = 0;
    std::vector<double> changes;
    float was = 1;
    for (int i = 0; i < 120 * 3600; ++i) {
        const double clock = i / 120.0;
        const float now = contact_level(clock, kEvery);
        if (now < 1) dark += 1 / 120.0;
        if (now != was) changes.push_back(clock);
        if (was == 1 && now < 1) {
            if (last >= 0) shortest = std::min(shortest, clock - last), longest = std::max(longest, clock - last);
            last = clock;
            ++flashes;
        }
        was = now;
    }
    for (size_t i = 0; i < changes.size(); ++i) {
        int within = 0;
        for (size_t k = i; k < changes.size() && changes[k] < changes[i] + 1; ++k) ++within;
        worst = std::max(worst, within);
    }
    expect(shortest > 9 && longest < 20 && flashes > 200, text("a contact fails every %.1f to %.1f seconds, %d times in an hour", shortest, longest, flashes));
    expect(worst <= 5, text("the light changes at most %d times within a second: fewer than three flashes", worst));
    expect(dark / flashes > 0.6 && dark / flashes < 2, text("and is gone or weak for %.2f s each time", dark / flashes));
}

// ---- Sparks ---------------------------------------------------------------------------

// A floor of 20 m at height 0, and if wanted a slanted board above it, one instance.
struct Stage {
    std::vector<uint32_t> vertices, indices;
    GpuInstance instance = {.world = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};

    void square(vec3 a, vec3 b, vec3 c, vec3 d)
    {
        const auto first = static_cast<uint32_t>(vertices.size() / 3);
        for (const vec3 p : {a, b, c, d}) {
            for (int i = 0; i < 3; ++i) vertices.push_back(std::bit_cast<uint32_t>(p[i]));
        }
        for (const uint32_t i : {0, 1, 2, 0, 2, 3}) indices.push_back(first + i);
    }
    explicit Stage(bool board)
    {
        square({-10, 0, -10}, {-10, 0, 10}, {10, 0, 10}, {10, 0, -10});
        if (board) square({-1, 1.2f, -1}, {-1, 1.2f, 1}, {1, 0.9f, 1}, {1, 0.9f, -1});
    }
};

struct Flight {
    ParticleLines lines;
    Stage stage{false};
    ParticleSettings settings;
    std::vector<SparkState> states = std::vector<SparkState>(kMostSparks, SparkState{vec3(NAN), kNobody, vec3(NAN), kNobody});
    ParticlesFrame data;

    // As particles_trace.
    void follow(double clock)
    {
        const ViewRays view = view_rays(glm::mat4(1), glm::mat4(1), {}, {16, 16});
        data = particles_frame(lines, settings, view, glm::mat4(1), view, clock, {});
        data.vertices = reinterpret_cast<VkDeviceAddress>(stage.vertices.data());
        data.indices = reinterpret_cast<VkDeviceAddress>(stage.indices.data());
        data.instances = reinterpret_cast<VkDeviceAddress>(&stage.instance);
        data.sparks = reinterpret_cast<VkDeviceAddress>(states.data());
        struct World {
            uint32_t triangles;
        } world = {static_cast<uint32_t>(stage.indices.size() / 3)};
        struct {
            const void* frame;
            void* unused[8];            // the structure for rays, and pictures that this shader does not touch
            const World* world;
        } globals = {&data, {}, &world};
        CpuGroups groups = {{0, 0, 0}, {(data.options.w + 63) / 64, 1, 1}};
        cs_sparks(&groups, nullptr, &globals);
    }
    uint32_t count() const { return data.options.w; }
    dvec3 place(uint32_t i) const { return dvec3(states[i].place) + dvec3(states[i].speed) * double(data.clock.y); }
};

ParticleLines one_fire() { return {.sparks = {{.from = {0, 0.3f, 0}, .radius = 0.25f, .rate = 20, .towards = {0, 2.4f, 0}}}}; }
ParticleLines one_contact() { return {.sparks = {{.kind = SparkKind::Contact, .from = {0, 3, 0}, .radius = 0.01f, .towards = {0.3f, -0.3f, 0.5f}, .every = 14}}}; }

// Followed picture by picture, or asked once: how many sparks are not in the same place, to the bit.
int elsewhere(const ParticleLines& lines, double from, double to, double pictures, uint32_t mistake)
{
    Flight film{lines, Stage(true)}, once{lines, Stage(true)};
    film.settings.mistake = mistake;
    for (double t = from; t < to; t += 1 / pictures) film.follow(t);
    film.follow(to);
    once.follow(to);
    int wrong = 0;
    for (uint32_t i = 0; i < once.count(); ++i) {
        const SparkState &a = film.states[i], &b = once.states[i];
        if (a.turn != b.turn || (b.turn != kNobody && (a.place != b.place || a.speed != b.speed))) ++wrong;
    }
    return wrong;
}

void sparks()
{
    for (const auto& [name, lines, to] : {std::tuple("a fire", one_fire(), 7.123), std::tuple("a contact", one_contact(), 3.25 + 0.9)}) {
        int flying = 0;
        Flight now{lines, Stage(true)};
        now.follow(to);
        for (uint32_t i = 0; i < now.count(); ++i) flying += now.states[i].turn != kNobody;
        int wrong = 0;
        for (const double pictures : {24.0, 60.0, 144.0, 7.0}) wrong += elsewhere(lines, to - 4, to, pictures, 0);
        expect(flying > 8 && wrong == 0, text("%s: %d sparks fly, each at the same place however many pictures are made in a second", name, flying));
    }
    const int kept = elsewhere(one_fire(), 3, 7.123, 60, 422);
    expect(kept > 5, text("422, a new spark goes on where the last one ended: noticed (%d)", kept));

    // Without air to push it, a spark's way has a formula: it falls the faster the longer, up to 7 m/s.
    const auto off = [](uint32_t mistake) {
        Flight f{one_contact()};
        f.settings.mistake = mistake;
        std::vector<dvec3> place(kMostSparks), speed(kMostSparks);
        std::vector<double> born(kMostSparks, -1);
        double worst = 0;
        for (int i = 0; i < 80; ++i) {
            const double clock = 3.2 + i / 120.0 + 1e-6;
            f.follow(clock);
            for (uint32_t k = 0; k < f.count(); ++k) {
                if (f.states[k].turn == kNobody) continue;
                if (born[k] < 0) {
                    born[k] = clock - f.states[k].age / 120.0;
                    if (f.states[k].age != 0) return 1e9;       // born between two pictures: the test asks at every step
                    place[k] = f.states[k].place;
                    speed[k] = f.states[k].speed;
                }
                const double t = clock - born[k], lag = 7.0 / 9.81, still = 1 - std::exp(-t / lag);
                const dvec3 at_last = {0, -7, 0}, right = place[k] + at_last * t + (speed[k] - at_last) * lag * still;
                if (right.y > 0.1) worst = std::max(worst, glm::length(right - dvec3(f.states[k].place)));
            }
        }
        return worst;
    };
    const double still_air = off(421), moving_air = off(0);
    expect(still_air < 0.001, text("in still air (421) a spark flies as the formula says, %.2f mm off at most", still_air * 1000));
    expect(moving_air > 0.02, text("and air that moves pushes it %.0f mm aside", moving_air * 1000));

    const auto lowest = [](uint32_t mistake, double& bounced) {
        Flight f{one_contact(), Stage(true)};
        f.settings.mistake = mistake;
        double low = 1e9;
        bounced = 0;
        for (int i = 0; i < 260; ++i) {
            f.follow(3.2 + i / 120.0);
            for (uint32_t k = 0; k < f.count(); ++k) {
                if (f.states[k].turn == kNobody) continue;
                low = std::min(low, double(f.states[k].place.y));
                if (f.states[k].place.y < 0.8 && f.states[k].speed.y > 0.3) bounced += 1;
            }
        }
        return low;
    };
    double bounced = 0, none = 0;
    const double low = lowest(0, bounced), through = lowest(420, none);
    expect(low > -1e-3 && bounced > 20, text("no spark gets below the floor (%.4f m), and they jump off it (%.0f times seen)", low, bounced));
    expect(through < -0.5, text("420, nothing stops them: noticed, %.1f m below the floor", through));

    // How many a fire throws, and that they rise.
    const auto thrown = [](uint32_t mistake, double& high) {
        Flight f{one_fire()};
        f.settings.mistake = mistake;
        std::vector<uint32_t> before(kMostSparks, kNobody);
        int count = 0;
        std::vector<double> heights;
        for (int i = 0; i < 60 * 60; ++i) {
            f.follow(i / 60.0);
            for (uint32_t k = 0; k < f.count(); ++k) {
                if (f.states[k].turn != kNobody && f.states[k].turn != before[k]) ++count;
                before[k] = f.states[k].turn;
                if (f.states[k].turn != kNobody && f.states[k].age >= 118 && f.states[k].age <= 122) heights.push_back(f.states[k].place.y);
            }
        }
        std::sort(heights.begin(), heights.end());
        high = heights.empty() ? 0 : heights[heights.size() / 2];
        return count / 60.0;
    };
    double high = 0, fallen = 0;
    const double rate = thrown(0, high);
    thrown(421, fallen);
    expect(std::abs(rate / 20 - 1) < 0.15, text("20 sparks a second are wanted, %.1f come", rate));
    expect(high > 0.6 && fallen < 0.2, text("after a second half of them are higher than %.2f m; without air (421) %.2f m", high, fallen));

    // Contact and lamp fail together: the first sparks fly within 5 steps after the light has gone.
    Flight f{one_contact()};
    int first = -1, gone = -1;
    for (int i = 0; i < 14 * 120 && (first < 0 || gone < 0); ++i) {
        const double clock = (i + 0.5) / 120;
        f.follow(clock);
        if (gone < 0 && contact_level(clock, 14) < 1) gone = i;
        for (uint32_t k = 0; k < f.count(); ++k) {
            if (first < 0 && f.states[k].turn != kNobody) first = i;
        }
    }
    expect(gone > 0 && first >= gone - 1 && first <= gone + 5, text("the light goes at step %d, the first spark flies at step %d", gone, first));
}

// ---- Wind ------------------------------------------------------------------------------

void wind()
{
    const glm::vec2 strongest = {0.5f, -2.0f};
    double calm = 0, most = 0, off = 0;
    for (int i = 0; i < 2400; ++i) {
        const double t = i / 100.0;
        const float now = glm::length(wind_at(strongest, t, 0));
        calm += now < 0.01f ? 1 / 2400.0 : 0;
        most = std::max(most, double(now));
        off = std::max({off, double(glm::length(wind_at(strongest, t, 0) - wind_at(strongest, t + 1, -kGustWalks))), double(glm::length(wind_at(strongest, t, 3) - wind_at(strongest, t + 2400, 3)))});
    }
    expect(calm > 0.5 && calm < 0.9 && std::abs(most - glm::length(strongest)) < 0.01, text("it is calm for %.0f %% of the time, and the hardest gust is as hard as wanted (%.2f m/s)", 100 * calm, most));
    expect(off < 1e-4, "a gust walks down the lane, and comes again after 24 seconds");

    // Sparks from the contact's second turn, 0.6 s after it has failed, in the gust and without.
    const auto middle = [&](bool blows) {
        ParticleLines lines = one_contact();
        lines.wind = strongest;
        Flight f{lines};
        f.settings.wind = blows;
        f.follow(contact_turn(17, 14).begins + contact_turn(17, 14).fails + 0.6);
        dvec3 sum(0);
        int count = 0;
        for (uint32_t k = 0; k < f.count(); ++k) {
            if (f.states[k].turn == kNobody) continue;
            sum += dvec3(f.states[k].place);
            ++count;
        }
        return sum / double(std::max(count, 1));
    };
    const dvec3 carried = middle(true) - middle(false);
    expect(carried.z < -0.1 && carried.x > 0.02, text("a gust carries sparks %.0f cm with it", 100 * glm::length(carried)));

    // One plume in the open and one below a roof.
    RainMap map = {.corner = {-5, -5}, .per_metre = 1, .size = {10, 10}, .squares = std::vector<RainSquare>(100, RainSquare{0})};
    for (size_t i = 0; i < 100; ++i) map.squares[i].height = i % 10 >= 5 ? 3.0f : 0.0f;
    std::vector<Plume> plumes = {{.base = {-2.5f, 0, 0}, .height = 2, .lean = {0.1f, 0}}, {.base = {2.5f, 0, 0}, .height = 2, .lean = {0.1f, 0}}};
    plumes_find_wind(plumes, map);
    const std::vector<Plume> blown = plumes_blown(plumes, strongest, 18), all = plumes_blown(plumes, strongest, 18, 428);
    expect(blown[0].lean.y < -0.5f && blown[1].lean == plumes[1].lean, text("steam in the open is blown %.1f m aside, below a roof it is not", glm::length(blown[0].lean - plumes[0].lean)));
    expect(all[1].lean != plumes[1].lean, "428, it blows indoors as well: noticed");
}

// ---- Flames ---------------------------------------------------------------------------

double corner(int64_t x, int64_t y, int64_t z)
{
    const auto stirred = [](int64_t at, uint32_t factor) {
        const uint32_t h = static_cast<uint32_t>(at) * factor;
        return h ^ (h >> 15);
    };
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
double fine_noise(dvec3 p) { return 0.6 * noise(p) + 0.28 * noise(2.0 * p + dvec3(5.1, 0, 3.3)) + 0.12 * noise(4.0 * p + dvec3(9.7, 0, 1.9)); }
double share(double x) { return std::clamp(x, 0.0, 1.0); }

// Light that a metre of flame sends out at a place.
dvec3 glows(const FlameLine& f, double own, dvec3 p, double t, double strength)
{
    const dvec3 d = p - dvec3(f.middle);
    const double burns = share(1.9 * noise({d.x * 6 + own, t * 0.8, d.z * 6 + 2 * own}) - 0.3), high = f.height * strength * 1.3 * (0.27 + 0.73 * burns);
    if (d.y <= 0 || d.y >= high || burns <= 0) return dvec3(0);
    const double up = d.y / high, rising = 6 * d.y - 9 * t, pushed = 0.17 * smooth(std::min(d.y / 0.2, 1.0));
    const dvec2 at = {d.x + pushed * (noise({6 * d.x + own, rising, 6 * d.z}) - 0.5), d.z + pushed * (noise({6 * d.x + 31, rising, 6 * d.z + own}) - 0.5)};
    const double beside = (glm::length(at) - f.radius - f.lean * up * up) / (f.width * (1 - 0.55 * up));
    const double torn = fine_noise({15 * at.x + own, 7 * d.y - 10.5 * t, 15 * at.y}) - 0.5;
    const double body = 1 - beside * beside - 0.95 * up + 2.2 * torn * share(0.2 + 1.6 * up) - 0.9 * (1 - burns) * (1 - burns);
    const double heat = share(body) * share(6 * (1 - up)) * share(d.y / 0.03);
    if (heat <= 0) return dvec3(0);
    const double kelvin = 1450 + 750 * heat * (1 - 0.6 * up);
    const auto planck = [&](double wave) { return std::pow(wave / 610e-9, -5) / (std::exp(0.014388 / (wave * kelvin)) - 1); };
    return dvec3(1, planck(550e-9) / planck(610e-9), planck(465e-9) / planck(610e-9)) * (12 * heat * heat * (1.6 - up));
}

const dvec3 kLuminance = {0.2126, 0.7152, 0.0722};

struct Line {
    vec4 from, way, ends;
};
struct Look {
    FlameLine flame;
    double seconds = 5.3, strength = 1;
    uint32_t mistake = 0;
};
std::vector<vec4> ask(const Look& look, const std::vector<Line>& lines, void (*entry)(CpuGroups*, void*, void*) = cs_flames)
{
    const FlameLine& f = look.flame;
    const FlameBed bed = {vec4(f.middle, f.radius), {f.width, f.height, f.lean, 0}};
    std::vector<vec4> light(lines.size());
    struct {
        const FlameBed* bed;
        const Line* lines;
        vec4* light;
        uint32_t count, mistake;
        float seconds, strength;
    } probe = {&bed, lines.data(), light.data(), static_cast<uint32_t>(lines.size()), look.mistake, static_cast<float>(look.seconds), static_cast<float>(look.strength)};
    const void* globals[] = {&probe, nullptr};
    CpuGroups groups = {{0, 0, 0}, {static_cast<uint32_t>(lines.size() + 63) / 64, 1, 1}};
    entry(&groups, nullptr, static_cast<void*>(globals));
    return light;
}

// Lines of sight from all sides and from above, some that end in the middle of the fire.
std::vector<Line> lines_through(const FlameLine& f)
{
    std::vector<Line> lines;
    for (int i = 0; i < 900; ++i) {
        const double turn = 2.4 * i, high = (i % 30) / 29.0, reach = f.radius + f.width;
        const dvec3 eye = dvec3(f.middle) + dvec3(2.5 * std::sin(turn), 0.1 + 1.6 * high, 2.5 * std::cos(turn));
        const dvec3 at = dvec3(f.middle) + dvec3(1.2 * reach * std::sin(7.1 * i), f.height * (0.05 + 0.9 * std::fmod(0.618 * i, 1.0)), 1.2 * reach * std::cos(5.3 * i));
        const float end = i % 4 == 0 ? static_cast<float>(glm::length(at - eye)) : 100.0f;
        lines.push_back({vec4(eye, 0), vec4(glm::normalize(at - eye), 0), vec4(end)});
    }
    return lines;
}
struct Off {
    double mean = 0, worst = 0, light = 0;
};
Off off(Look look, uint32_t mistake)
{
    const std::vector<Line> lines = lines_through(look.flame);
    look.mistake = mistake;
    const std::vector<vec4> got = ask(look, lines);
    Off o;
    for (size_t i = 0; i < lines.size(); ++i) {
        dvec3 sum(0);
        constexpr int kSteps = 1500;
        for (int k = 0; k < kSteps; ++k) {
            const double t = 5.0 * (k + 0.5) / kSteps, fade = share((double(lines[i].ends.x) - t) / 0.03);
            if (fade > 0) sum += glows(look.flame, 0, dvec3(lines[i].from) + t * dvec3(lines[i].way), look.seconds, look.strength) * (fade * 5.0 / kSteps);
        }
        const double wrong = glm::length(dvec3(got[i]) - sum) / std::sqrt(3.0);
        o.mean += wrong / static_cast<double>(lines.size());
        o.light += (sum.x + sum.y + sum.z) / 3 / static_cast<double>(lines.size());
        if (!(wrong <= o.worst)) o.worst = wrong;
    }
    return o;
}

// How much the light of flames goes up and down from one pixel to the next, as a share of it, and how much of that there really is, by fine steps.
// upwards: pixel above pixel, seen from 3.3 metres, where flames stand on a level brick and each sight ends a little farther away on it.
// Otherwise pixel beside pixel, over the brick, with nothing in the way: past the edges of the middle, where nothing burns.
struct Stripes {
    double seen = 0, real = 0;
};
Stripes stripes(bool upwards, uint32_t mistake)
{
    const FlameLine f = {{0, 0.34f, 0}, 0.565f, 0.05f, 0.4f, 0.06f};
    const int rows = upwards ? 24 : 12, pixels = upwards ? 90 : 400;
    constexpr int kSteps = 4000;
    const dvec3 eye(0, 1.6, 3.1);
    const double brick = 0.342;
    std::vector<Line> lines;
    std::vector<double> fine;
    for (int row = 0; row < rows; ++row) {
        for (int pixel = 0; pixel < pixels; ++pixel) {
            const dvec3 at = upwards ? dvec3(-0.75 + 1.5 * row / (rows - 1), 0.36 + 0.0035 * pixel, 0.35) : dvec3(-0.7 + 0.0035 * pixel, 0.4 + 0.02 * row, 0);
            const dvec3 way = glm::normalize(at - eye);
            const double end = (brick - eye.y) / way.y;
            lines.push_back({vec4(eye, 0), vec4(way, 0), vec4(static_cast<float>(end))});
            double sum = 0;
            for (int k = 0; k < kSteps; ++k) {
                const double t = end - 2.0 * (k + 0.5) / kSteps;
                sum += glows(f, 0, eye + t * way, 5.3, 1).x * share((end - t) / 0.03) * 2.0 / kSteps;
            }
            fine.push_back(sum);
        }
    }
    const std::vector<vec4> got = ask({.flame = f, .mistake = mistake}, lines);
    Stripes s;
    double light = 0;
    for (size_t i = 0; i < lines.size(); ++i) {
        light += fine[i];
        const auto pixel = static_cast<int>(i % static_cast<size_t>(pixels));
        if (pixel == 0 || pixel == pixels - 1) continue;
        s.seen += std::abs(double(got[i - 1].x) - 2 * double(got[i].x) + double(got[i + 1].x));
        s.real += std::abs(fine[i - 1] - 2 * fine[i] + fine[i + 1]);
    }
    return {s.seen / light, s.real / light};
}

// Squares of four pixels in a row, seen from close by, past both edges of the empty middle: how far the mean of four that share their
// steps is from the mean of the same four alone, at worst, as a share of the brightest.
double sharing()
{
    const FlameLine f = {{0, 0, 0}, 0.3f, 0.08f, 0.6f, 0.05f};
    const dvec3 eye(0, 0.6, 1.1);
    std::vector<Line> alone, shared;
    for (int row = 0; row < 40; ++row) {
        for (int square = 0; square < 200; ++square) {
            for (int k = 0; k < 4; ++k) {
                const dvec3 at(-0.3 + 0.003 * square + 0.0015 * (k & 1), 0.1 + 0.012 * row + 0.0015 * (k >> 1), 0);
                const vec4 way(glm::normalize(at - eye), 0);
                alone.push_back({vec4(eye, 0), way, vec4(100)});
                shared.push_back({vec4(eye, 0), way + vec4(0, 0, 0, k + 1), vec4(100)});
            }
        }
    }
    const std::vector<vec4> a = ask({.flame = f}, alone), b = ask({.flame = f}, shared);
    double worst = 0, brightest = 0;
    for (size_t i = 0; i < a.size(); i += 4) {
        const double one = double(a[i].x + a[i + 1].x + a[i + 2].x + a[i + 3].x) / 4, four = double(b[i].x + b[i + 1].x + b[i + 2].x + b[i + 3].x) / 4;
        worst = std::max(worst, std::abs(one - four));
        brightest = std::max(brightest, one);
    }
    return worst / brightest;
}

void flames()
{
    const double apart = sharing();
    expect(apart < 0.04, text("four pixels that share their steps see what they see alone, %.4f of the brightest off at worst", apart));
    for (const bool upwards : {true, false}) {
        const Stripes even = stripes(upwards, 0), stretched = stripes(upwards, 552);
        const char* where = upwards ? "above a brick" : "beside the empty middle";
        expect(even.seen < 1.4 * even.real, text("%s flames change by %.4f of their light from pixel to pixel, really by %.4f", where, even.seen, even.real));
        expect(stretched.seen - stretched.real > 1.7 * (even.seen - even.real), text("552, steps are stretched to fit each way: stripes, %.4f", stretched.seen));
    }
    const FlameLine ring = {{0.2f, 0.3f, -0.4f}, 0.56f, 0.05f, 0.4f, 0.06f}, heap = {{0, 0, 0}, 0, 0.35f, 0.5f, 0};
    for (const auto& [name, f] : {std::pair("a ring", ring), std::pair("a heap", heap)}) {
        for (const double seconds : {5.3, 3001.7}) {
            const Off o = off({f, seconds, 1.1}, 0);
            expect(o.light > 0.03 && o.mean < 0.08 * o.light, text("%s of flames after %.0f s: %.4f off on average, %.2f at worst, of %.3f", name, seconds, o.mean, o.worst, o.light));
        }
        for (const auto& [mistake, what] : {std::pair(423u, "the fire stands still"), std::pair(424u, "it is seen through walls")}) {
            const Off o = off({f, 5.3, 1.1}, mistake);
            expect(o.mean > 0.2 * o.light, text("%s, %u, %s: noticed, %.4f off", name, mistake, what, o.mean));
        }
    }

    // A fire so large that three centimetres at a time would not lead through it: coarser, but whole.
    const Off large = off({{{0, 0, 0}, 0, 1.5f, 1.6f, 0}, 5.3, 1.1}, 0);
    expect(large.mean < 0.12 * large.light, text("a bonfire: %.4f off on average, %.2f at worst, of %.3f", large.mean, large.worst, large.light));

    // The band of lamps gives as much light as the flames it stands for, all in all, and where they burn.
    for (const auto& [name, f] : {std::pair("a ring", ring), std::pair("a heap", heap)}) {
        double given = 0, sent = 0, together = 0, given2 = 0, sent2 = 0;
        const double reach = f.radius + f.width + f.lean + 0.13, cell = f.radius > 0 ? 0.02 : 0.03;
        constexpr int kMoments = 12, kPieces = 12;
        for (int m = 0; m < kMoments; ++m) {
            const double clock = 1.7 + 2.3 * m;
            const std::vector<LightTriangle> lamps = flame_lamps({.flames = {f}}, clock);
            std::vector<double> of_flames(kPieces), of_lamps(kPieces);
            for (double x = -reach; x < reach; x += cell) {
                for (double z = -reach; z < reach; z += cell) {
                    const auto piece = static_cast<size_t>(std::floor((std::atan2(x, z) / (2 * kPi) + 1) * kPieces)) % kPieces;
                    for (double y = cell / 2; y < 1.9 * f.height; y += cell) {
                        const dvec3 light = glows(f, 0, dvec3(f.middle) + dvec3(x, y, z), clock, fire_level(clock));
                        of_flames[piece] += 4 * kPi * glm::dot(light, kLuminance) * cell * cell * cell;
                    }
                }
            }
            for (size_t i = 0; i < lamps.size(); ++i) of_lamps[i / 2] += 2 * kPi * 0.5 * glm::length(glm::cross(lamps[i].edge1, lamps[i].edge2)) * glm::dot(dvec3(lamps[i].light), kLuminance);
            for (int i = 0; i < kPieces; ++i) {
                sent += of_flames[i];
                given += of_lamps[i];
            }
            for (int i = 0; i < kPieces; ++i) {
                together += of_flames[i] * of_lamps[i];
                sent2 += of_flames[i] * of_flames[i];
                given2 += of_lamps[i] * of_lamps[i];
            }
        }
        expect(std::abs(given / sent - 1) < 0.15, text("%s: its lamps give %.2f times the light of its flames", name, given / sent));
        if (f.radius > 0) expect(together / std::sqrt(sent2 * given2) > 0.85, text("and where they burn: alike by %.2f", together / std::sqrt(sent2 * given2)));
    }

    // What the lamps are told of the fire is what the shader draws.
    double wrong = 0;
    std::vector<Line> places;
    for (int i = 0; i < 200; ++i) places.push_back({vec4(ring.middle + vec3(0.5f * std::sin(float(i)), 0, 0.5f * std::cos(1.3f * float(i))), 0), vec4(0, 0, 1, 0), vec4(1)});
    const std::vector<vec4> burns = ask({ring, 7.7}, places);
    for (size_t i = 0; i < places.size(); ++i) wrong = std::max(wrong, std::abs(burns[i].w - flame_burns(ring, 0, dvec3(places[i].from), 7.7)));
    expect(wrong < 1e-4, text("where it burns is the same for shader and lamps: %.6f off at most", wrong));

    const std::vector<LightTriangle> usual = flame_lamps({.flames = {ring}}, -1);
    double now = 0, always = 0;
    for (int m = 0; m < 400; ++m) {
        for (const LightTriangle& l : flame_lamps({.flames = {ring}}, 0.77 * m)) now += l.light.x / 400;
    }
    for (const LightTriangle& l : usual) always += l.light.x;
    expect(std::abs(always / now - 1) < 0.1, text("lamps are chosen by %.2f times the light they give on average", always / now));
}

// Behind our tone mapper fire is red when dim, yellow when bright, and never pink, whatever the exposure.
void colors()
{
    const auto reddest = [](uint32_t mistake) {
        double worst = 90;          // the hue of the reddest among the bright colours, in degrees: 0 is red, 60 yellow. Salmon is 20.
        for (const double kelvin : {1500.0, 1800.0, 2200.0}) {
            const auto planck = [&](double wave) { return std::pow(wave / 610e-9, -5) / (std::exp(0.014388 / (wave * kelvin)) - 1); };
            const dvec3 color = {1, planck(550e-9) / planck(610e-9), planck(465e-9) / planck(610e-9)};
            std::vector<Line> lights;
            for (const double exposure : {1.0, 2.64, 4.0}) {
                for (double much = 0.02; much < 30; much *= 1.2) lights.push_back({vec4(color * much, exposure), {}, {}});
            }
            const std::vector<vec4> shown = ask({.flame = {}, .mistake = mistake}, lights, cs_shown);
            for (size_t i = 0; i < lights.size(); ++i) {
                const dvec3 seen = neutral(dvec3(shown[i]) * double(lights[i].from.w));
                const double r = encode(seen.r), g = encode(seen.g), b = encode(seen.b);
                if (r >= 245) worst = std::min(worst, 60 * (g - b) / (r - b));
            }
        }
        return worst;
    };
    const double right = reddest(0), wrong = reddest(433);
    expect(right > 30, text("bright flames are orange to yellow: hues from %.0f degrees", right));
    expect(wrong < 25, text("shown without a film (433) they are salmon: %.0f degrees", wrong));
    const std::vector<vec4> thin = ask({.flame = {}}, {{vec4(0.01f, 0.004f, 0.0004f, 2), {}, {}}}, cs_shown);
    expect(std::abs(thin[0].x / 0.01f - 1) < 0.02 && thin[0].w < 0.02, "a thin flame is shown as it is, and hides nothing");
}

}   // namespace

int main()
{
    files();
    levels();
    sparks();
    wind();
    flames();
    colors();
    std::printf(g_failures == 0 ? "fire and sparks are right\n" : "%d WRONG\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
