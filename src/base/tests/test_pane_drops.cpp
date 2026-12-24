// Rain on window panes (base/pane_drops.h) without a GPU. First where rain gets
// to on a pane, then where the shader has drops, against a second calculation in double
// precision, and last what one sees in them: before a wall whose colours are a
// formula it is known where light comes from that a drop has bent.
// Every deliberate mistake must be noticed by the test it is listed with.
#include "base/camera.h"
#include "base/tests/pane_drops_on_cpu.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>
#include <tuple>

extern "C" void cs_probe_tracks(CpuGroups* groups, void* entry_parameters, void* globals);
extern "C" void cs_pane_water(CpuGroups* groups, void* entry_parameters, void* globals);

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

// ---- Where rain gets to -------------------------------------------------------------

// Ground at height 0. Over x > 0 there is a ledge at `ledge` metres, and from x = 0.3 on a room.
RainMap street(float ledge)
{
    RainMap map = {.corner = {-5, -5}, .per_metre = 20, .size = {200, 200}, .squares = std::vector<RainSquare>(40000, {.height = 0, .shelter = 65535})};
    for (size_t i = 0; i < map.squares.size(); ++i) {
        const float x = (static_cast<float>(i % 200) + 0.5f) / 20 - 5;
        if (x < 0) continue;
        map.squares[i] = {.height = ledge, .shelter = static_cast<uint16_t>(65535 * std::min(x / kFarthest, 1.0f)), .lid = x > 0.3f ? kIndoors : uint8_t{0}};
    }
    return map;
}
// A window in the wall at x = 0.3: 2 m wide, from 0.8 to 2.8 m high. `turned`: written down in another order.
PaneShape window(bool turned = false)
{
    if (turned) return {.corner = {0.3f, 0.8f, 1}, .edge1 = {0, 2, 0}, .edge2 = {0, 0, -2}, .picture = glm::vec4(0), .edges = glm::vec4(0)};
    return {.corner = {0.3f, 2.8f, -1}, .edge1 = {0, 0, 2}, .edge2 = {0, -2, 0}, .picture = glm::vec4(0), .edges = glm::vec4(0)};
}
float reached_at(const RainedPane& pane, glm::vec3 at)
{
    const glm::vec3 from = at - pane.shape.corner;
    const auto part = [&](glm::vec3 edge) { return std::min(static_cast<uint32_t>(glm::dot(from, edge) / glm::dot(edge, edge) * kPaneParts), kPaneParts - 1); };
    return pane.reached[part(pane.shape.edge2) * kPaneParts + part(pane.shape.edge1)];
}

void ledges()
{
    for (const bool turned : {false, true}) {
        const PaneShape shape = window(turned);
        const std::vector<RainedPane> panes = rained_panes({&shape, 1}, {}, street(3));
        expect(panes.size() == 1, "a window under a ledge gets wet");
        if (panes.size() != 1) return;
        const RainedPane& pane = panes[0];
        const dvec3 e1(shape.edge1), e2(shape.edge2), out = glm::normalize(glm::cross(e1, e2)) * double(pane.outside);
        const dvec3 down = double(pane.down.x) * e1 + double(pane.down.y) * e2, right = double(pane.right.x) * e1 + double(pane.right.y) * e2;
        expect(glm::length(out - dvec3(-1, 0, 0)) < 1e-6 && glm::length(down - dvec3(0, -1, 0)) < 1e-6 && std::abs(glm::length(right) - 1) < 1e-6 && std::abs(right.z) > 0.999,
               "from the side of the street, and water runs straight down");
        const float top = reached_at(pane, {0.3f, 2.7f, 0}), middle = reached_at(pane, {0.3f, 2.2f, 0}), foot = reached_at(pane, {0.3f, 0.9f, 0});
        expect(top < 0.1f && middle > top + 0.1f && foot > middle && foot > 0.9f, text("under the ledge %.2f, half a metre lower %.2f, at the foot %.2f", top, middle, foot));
        const std::vector<RainedPane> no_ledge = rained_panes({&shape, 1}, {}, street(3), kBreakPanesNoLedges);
        expect(reached_at(no_ledge[0], {0.3f, 2.7f, 0}) > 0.9f, "rain gets everywhere (305): wet under the ledge");
    }
    // Squares that the map wrongly takes for indoors, 15 cm of them, make no dry stripe; a dry half stays dry.
    const PaneShape shape = window();
    RainMap post = street(3), half = street(3);
    for (size_t i = 0; i < post.squares.size(); ++i) {
        const float z = (static_cast<float>(i / 200) + 0.5f) / 20 - 5;
        if (std::abs(z) < 0.075f && i % 200 >= 100) post.squares[i].lid = kIndoors;
        if (z > 0 && i % 200 >= 100) half.squares[i].lid = kIndoors;
    }
    const RainedPane behind_post = rained_panes({&shape, 1}, {}, post)[0], half_dry = rained_panes({&shape, 1}, {}, half)[0];
    expect(reached_at(behind_post, {0.3f, 0.9f, 0}) > 0.9f, "a post before the window makes no dry stripe");
    expect(reached_at(half_dry, {0.3f, 0.9f, 0.5f}) == 0 && reached_at(half_dry, {0.3f, 0.9f, -0.5f}) > 0.9f, "but where no rain gets in half of it stays dry");

    // The square that touches the glass is half in the room, and counts as indoors.
    RainMap touching = street(3);
    for (size_t i = 0; i < touching.squares.size(); ++i) {
        if (i % 200 == 105) touching.squares[i].lid = kIndoors;     // x from 0.25 to 0.30
    }
    const std::vector<RainedPane> touched = rained_panes({&shape, 1}, {}, touching);
    expect(touched.size() == 1 && (touched[0].outside > 0) == (behind_post.outside > 0) && reached_at(touched[0], {0.3f, 0.9f, 0}) > 0.9f, "nor does a wall that covers half of a square");

    // What is left out: a pane that lies flat, one indoors, one that is a line, one that is no number.
    const float nan = std::numeric_limits<float>::quiet_NaN();
    PaneShape flat = window(), inside = window(), line = window(), odd = window();
    flat.edge2 = {1, -0.1f, 0};
    inside.corner.x = 2;
    line.edge2 = line.edge1;
    odd.corner.y = nan;
    expect(rained_panes(std::vector{flat, inside, line, odd}, {}, street(3)).empty(), "none on glass that lies flat, stands in a room, has no area or no place");
    expect(rained_panes({&shape, 1}, {}, {}).empty(), "and none without a map");

    // One that moves takes its drops along: a thing 3 m further on, turned by a right angle.
    PaneShape door = window();
    door.moving = 0;
    GpuInstance rests = {.world = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}}, moved = {.world = {{0, 0, 1, 3}, {0, 1, 0, 0}, {-1, 0, 0, 0}}};
    const std::vector<RainedPane> doors = rained_panes({&door, 1}, {&rests, 1}, street(3));
    const CameraPose pose = {.position = {3, 1.5f, 1.5f}, .yaw = 0, .fov_y = 60};
    const PaneTurns turns = pane_turns(doors, {&moved, 1}, camera_projection(60, 1) * camera_view(pose), pose.position, {800, 800});
    expect(turns.count == 1 && glm::length(glm::vec3(turns.panes[0].corner) - glm::vec3(2, 2.8f, -0.3f)) < 1e-5f && glm::length(glm::vec3(turns.panes[0].out) - glm::vec3(0, 0, 1)) < 1e-5f &&
               glm::length(glm::vec3(turns.panes[0].down) - glm::vec3(0, -1, 0)) < 1e-5f, "a pane that moves takes its drops along");
}

// Which panes have their turn: the closest four within reach, the farthest first.
void turns()
{
    std::vector<PaneShape> shapes;
    for (int i = 0; i < 8; ++i) {                       // half a metre wide, side by side along the street
        PaneShape s = window();
        s.edge1.z = 0.5f;
        s.corner.z = 0.6f * static_cast<float>(i);
        shapes.push_back(s);
    }
    const std::vector<RainedPane> panes = rained_panes(shapes, {}, street(3));
    const auto from = [&](glm::vec3 eye, float yaw) { return pane_turns(panes, {}, camera_projection(60, 1.6f) * camera_view({.position = eye, .yaw = yaw, .fov_y = 60}), eye, {1920, 1080}); };
    const PaneTurns close = from({0.1f, 1.5f, 1.45f}, -90), along = from({0.1f, 1.5f, -0.3f}, 180);
    bool sorted = true, tiles = true;
    for (uint32_t i = 0; i < along.count; ++i) {
        sorted = sorted && (i == 0 || along.panes[i].corner.z < along.panes[i - 1].corner.z);
        const VkRect2D& a = along.areas[i];
        tiles = tiles && a.offset.x % 8 == 0 && a.offset.y % 8 == 0 && a.offset.x + a.extent.width <= 1920 && a.offset.y + a.extent.height <= 1080;
    }
    expect(close.count == 1 && along.count == kMostWetPanes && sorted && tiles, text("%u pane(s) before the eye, %u along the street", close.count, along.count));
    expect(from({-3.0f, 1.5f, 2}, -90).count == 0 && from({-0.5f, 1.5f, 2}, 90).count == 0, "none from 3.3 m away, none behind the eye");
}

// ---- Where drops are --------------------------------------------------------------------

dvec3 rain_random(int64_t x, int64_t z, uint32_t number)
{
    uint32_t h = static_cast<uint32_t>(x) * 0x8da6b343u ^ static_cast<uint32_t>(z) * 0xd8163841u ^ number * 0xcb1ab31fu;
    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12)) * 0x297a2d39u;
    h ^= h >> 15;
    return {(h & 2047) / 2048.0, (h >> 11 & 2047) / 2048.0, (h >> 22) / 1024.0};
}

// A pane of 2 x 2 m that stands at z = 0 and faces +z; `dry`: its upper half is.
struct Glass {
    std::vector<RainedPane> panes;
    explicit Glass(bool dry = false)
    {
        RainedPane pane = {.shape = {.corner = {-1, 2, 0}, .edge1 = {2, 0, 0}, .edge2 = {0, -2, 0}, .picture = glm::vec4(0), .edges = glm::vec4(0)}, .right = {0.5f, 0}, .down = {0, 0.5f}, .outside = -1};
        for (uint32_t i = 0; i < kPaneParts * kPaneParts; ++i) pane.reached.push_back(dry && i < kPaneParts * kPaneParts / 2 ? 0.0f : 1.0f);
        panes.push_back(pane);
    }
};
RainData falls(float amount, double clock, uint32_t mistake = 0)
{
    return {.amount = amount, .clock = static_cast<float>(std::fmod(clock, 256.0)), .mistake = mistake};
}

// A grid of places, `step` metres apart, beginning at `from` (from the upper left corner of the pane).
CpuImage water(const Glass& glass, float amount, double clock, uint32_t mistake, dvec2 from, float step, VkExtent2D grid)
{
    const CameraPose pose = {.position = {0, 1, 1}, .fov_y = 90};
    const PaneTurns turns = pane_turns(glass.panes, {}, camera_projection(90, 1) * camera_view(pose), pose.position, {64, 64});
    CpuImage found(grid);
    const RainData rain = falls(amount, clock, mistake);
    // What runs is worked out once for a moment; many questions follow.
    static std::vector<glm::vec4> running(PaneTracks::kSize / sizeof(glm::vec4), glm::vec4(777));
    static std::tuple<const Glass*, float, double, uint32_t> moment = {};
    const VkDeviceAddress lanes = reinterpret_cast<VkDeviceAddress>(running.data());
    const struct {
        PaneRain rain;
        glm::vec2 from;
        glm::uvec2 size;
        const WetPane* pane;
        float step;
    } push = {{rain.amount, rain.clock, mistake, 0, reinterpret_cast<VkDeviceAddress>(glass.panes[0].reached.data()), lanes, lanes + PaneTracks::kLanes}, glm::vec2(from), {grid.width, grid.height}, turns.panes, step};
    struct {
        const void* push;
        CpuImage* found;
    } globals = {&push, &found};
    if (const std::tuple now(&glass, amount, clock, mistake); now != moment) {
        moment = now;
        CpuGroups all = {{0, 0, 0}, {lane_groups(turns.panes[0]), kPaneRows / 8, 1}};
        cs_probe_tracks(&all, nullptr, &globals);
    }
    cpu_dispatch(cs_pane_water, grid, [&](const auto& go) { go(&globals); });
    return found;
}
constexpr VkExtent2D kWhole = {1000, 1000};     // one place for each 2 mm
CpuImage whole(const Glass& glass, float amount, double clock, uint32_t mistake = 0) { return water(glass, amount, clock, mistake, {0.0001, 0.0001}, 0.002f, kWhole); }
double covered(const CpuImage& found, uint32_t from_row, uint32_t to_row)
{
    double sum = 0;
    for (size_t i = size_t{from_row} * found.width; i < size_t{to_row} * found.width; ++i) sum += found.pixels[i].z;
    return sum / (double(to_row - from_row) * found.width);
}

// The drop of one lane, by adding up its jerks one after the other.
struct Runner {
    bool exists;
    double x, y, radius, start;     // where it is now; y: downwards; start: where it began
    std::function<double(double)> way;      // how far to the right at a height
};
Runner runner(int lane, double clock, uint32_t before = 0)
{
    constexpr uint32_t own = 30000;
    const double turn = std::fmod(clock, 256.0) / 6.4 + rain_random(lane, 0, own).x, seconds = (turn - std::floor(turn) + before) * 6.4;
    const uint32_t number = own + 1 + (static_cast<uint32_t>(turn) + 40 - before) % 40;
    const dvec3 random = rain_random(lane, 1, number);
    const auto wander = [](double x, int l, uint32_t n) {
        const double low = std::floor(x), t = x - low;
        return glm::mix(rain_random(l, static_cast<int64_t>(low), n).x, rain_random(l, static_cast<int64_t>(low) + 1, n).x, t * t * (3 - 2 * t));
    };
    Runner r = {.exists = random.z < 0.9, .start = 2 * random.x};
    r.way = [=](double y) { return 0.04 * (lane + 0.5) + 0.016 * (wander(y / 0.09, lane, 29000) - 0.5) + 0.011 * (wander(y / 0.034, lane, number) - 0.5); };
    double left = seconds - 1.5, ran = 0;
    for (int step = 0; left > 0; ++step, left -= 0.42) {
        const double sticks = 0.1 + 0.8 * rain_random(lane, step + 100, number).y, slides = 0.45 * 0.42;
        const double before = std::min(left, sticks * slides), rest = 0.55 * 0.42, after = std::clamp(left - sticks * slides - rest, 0.0, (1 - sticks) * slides);
        ran += 0.07 * (before + after) / slides;
    }
    r.y = r.start + ran;
    r.x = r.way(r.y);
    r.radius = glm::mix(0.0034, 0.0054, random.y) * std::sqrt(std::min(seconds / 1.5, 1.0) * std::max(1 - ran / (0.07 * 4.9 / 0.42), 0.0));
    return r;
}

// Asks the shader for the middle of each running drop, for the rib of water
// just behind it, and how much water sits beside its way: less than half a second
// after it has passed, and after three and a half.
struct Runs {
    double drops = 0, found = 0, ribs = 0, fresh = 0, old = 0, in_general = 0;
};
Runs runs(uint32_t mistake)
{
    const Glass glass;
    Runs out;
    double fresh = 0, old = 0;
    for (const double clock : {3.0, 77.7, 254.5}) {
        const auto there = [&](double x, double y) { return water(glass, 1, clock, mistake, {x, y}, 0.0001f, {1, 1}).pixels[0]; };
        out.in_general += covered(whole(glass, 1, clock, mistake), 0, kWhole.height) / 3;
        for (int lane = 0; lane < 50; ++lane) {
            const Runner r = runner(lane, clock);
            const double ran = r.y - r.start;
            if (!r.exists || r.radius < 0.002 || r.y > 1.99 || ran < 0.12) continue;
            ++out.drops;
            const glm::vec4 middle = there(r.x, r.y), rib = there(r.way(r.y - 0.012), r.y - 0.012);
            out.found += middle.z == 1 && glm::length(glm::vec2(middle)) < 0.1f;
            out.ribs += rib.z == 1 && std::abs(rib.x) < 0.1f && rib.y == 0;
            for (const double side : {-0.0042, 0.0042}) {
                for (int i = 0; i < 20; ++i) {
                    const double close_by = r.y - 0.02 - 0.0025 * i, far_up = r.y - 0.58 - 0.0025 * i;     // it does 17 cm in a second
                    fresh += there(r.way(close_by) + side, close_by).z / 40;
                    if (far_up > r.start) out.old += 1, old += there(r.way(far_up) + side, far_up).z;
                }
            }
        }
    }
    out.fresh = fresh / out.drops;
    out.old = out.old > 0 ? old / out.old : -1;
    return out;
}

void drops()
{
    const Glass glass;
    const CpuImage heavy = whole(glass, 1, 12.34);
    const double all = covered(heavy, 0, 1000), light = covered(whole(glass, 0.3f, 12.34), 0, 1000);
    expect(all > 0.15 && all < 0.35 && light > 0.15 * all && light < 0.45 * all, text("heavy rain covers %.1f %% of a pane with drops, light rain (0.3) %.1f %%", 100 * all, 100 * light));
    bool sound = true;
    for (const glm::vec4& p : heavy.pixels) sound = sound && glm::length(glm::vec2(p)) < 0.95f && (p.z == 1 || (p.z == 0 && p.x == 0 && p.y == 0));
    expect(sound, "their surface leans as far as it does at the rim of a drop, not further");
    const CpuImage below = whole(Glass(true), 1, 12.34);
    double strays = 0;                      // the drops of the wet half may reach up by their radius
    for (uint32_t row = 0; row < 497; ++row) strays += covered(below, row, row + 1);
    expect(strays == 0 && covered(below, 520, 1000) > 0.15, "where no rain gets to there are none");
    bool same = true;
    for (const double clock : {0.0, 256.0, 512.0}) same = same && whole(glass, 1, clock).pixels == whole(glass, 1, 0).pixels;
    expect(same, "after 256 seconds everything is as it was");

    const Runs right = runs(0), no_track = runs(301), up = runs(302), unwashed = runs(303);
    expect(right.drops > 40 && right.found == right.drops, text("%.0f of %.0f running drops are where they should be", right.found, right.drops));
    expect(right.ribs > 0.95 * right.drops, text("%.0f of them have a rib of water behind them", right.ribs));
    expect(right.fresh < 0.1 * right.in_general && right.old > 0.3 * right.in_general && right.old < 0.9 * right.in_general,
           text("their way is clear and fills again: %.1f %% water just behind them, %.1f %% after 3.5 s, %.1f %% in general", 100 * right.fresh, 100 * right.old, 100 * right.in_general));
    expect(no_track.ribs < 0.2 * no_track.drops, text("no track (301): %.0f ribs", no_track.ribs));
    expect(up.found < 0.3 * up.drops, text("they run upwards (302): %.0f of %.0f found", up.found, up.drops));
    expect(unwashed.fresh > 0.6 * unwashed.in_general, text("nothing is washed away (303): %.1f %% water just behind them", 100 * unwashed.fresh));

    // Nothing vanishes by itself: where water is gone in the next frame, a drop has
    // just come by, or its track breaks and dries up, or a large one has landed on a small one.
    const VkExtent2D part = {400, 400};
    double gone = 0, worst = 0, sum = 0;
    CpuImage last = water(glass, 1, 20, 0, {0.6, 0.6}, 0.001f, part);
    for (int frame = 1; frame <= 384; ++frame) {        // a whole turn of all lanes
        const double clock = 20 + frame / 60.0;
        const CpuImage now = water(glass, 1, clock, 0, {0.6, 0.6}, 0.001f, part);
        std::vector<Runner> near_by;
        for (int lane = 14; lane < 26; ++lane) {
            for (const uint32_t before : {0u, 1u}) near_by.push_back(runner(lane, clock, before));
            near_by.back().y = 1e9;     // it has done its way
        }
        gone = 0;
        for (uint32_t i = 0; i < now.pixels.size(); ++i) {
            if (!(last.pixels[i].z == 1 && now.pixels[i].z == 0)) continue;
            const dvec2 at = 0.6 + 0.001 * dvec2(i % part.width, i / part.width);
            bool explained = false;
            for (const Runner& r : near_by) explained = explained || (r.exists && (glm::length(at - dvec2(r.x, r.y)) < 0.03 || std::abs(at.x - r.way(at.y)) < 0.005));
            gone += !explained;
        }
        worst = std::max(worst, gone);
        sum += gone;
        last = now;
    }
    expect(worst < 5 && sum / 384 < 0.5, text("nothing vanishes by itself: %.1f mm2 of 160 000 from frame to frame, %.0f at most", sum / 384, worst));
}

// ---- What one sees in them ------------------------------------------------------------------

// The pane before a wall 1.5 m behind it, whose colours are a formula. In front of the
// pane may stand a post, far brighter than all else.
constexpr float kPost = 50;
dvec3 on_the_wall(dvec3 at) { return {1 + 0.6 * std::sin(1.9 * at.x), 1 + 0.6 * std::sin(1.6 * at.y + 1), 1 + 0.5 * std::sin(1.1 * at.x + 1.3 * at.y)}; }

struct Sight {
    glm::vec3 eye = {0.1f, 1.1f, 0.7f};
    float yaw = 8, fov = 14;
    bool post = false;
    float rain = 1;
    uint32_t mistake = 0;
    VkExtent2D size = {320, 184}, small = {214, 123};       // of the picture, and of the G-buffer before an upscaler
};
struct View {
    CpuGBuffer gbuffer;
    CpuImage picture;
    ViewRays rays;
    glm::mat4 view_proj;

    explicit View(const Sight& s) : gbuffer(s.small), picture(s.size, CpuFormat::Half)
    {
        const CameraPose pose = {.position = s.eye, .yaw = s.yaw, .fov_y = s.fov};
        const glm::mat4 projection = camera_projection(s.fov, float(s.size.width) / float(s.size.height));
        rays = view_rays(camera_view(pose), projection, s.eye, s.size);
        view_proj = projection * camera_view(pose);
        for (uint32_t i = 0; i < gbuffer.depth.pixels.size(); ++i) {
            const dvec3 ray = ray_at((i % s.small.width + 0.5) * s.size.width / s.small.width, (i / s.small.width + 0.5) * s.size.height / s.small.height);
            gbuffer.depth.pixels[i] = glm::vec4(rays.camera.w / static_cast<float>(ahead(s, ray)));
        }
        for (uint32_t i = 0; i < picture.pixels.size(); ++i) picture.pixels[i] = glm::vec4(light(s, ray_at(i % s.size.width + 0.5, i / s.size.width + 0.5)), 1);
        picture.store();
    }
    // Through a place in the picture, in pixels; advances by 1 along the viewing direction.
    dvec3 ray_at(double x, double y) const
    {
        return dvec3(rays.forward) + (x / picture.width * 2 - 1) * dvec3(rays.right) + (y / picture.height * 2 - 1) * dvec3(rays.down);
    }
    static bool on_post(const Sight& s, dvec3 ray)
    {
        const double x = s.eye.x + ray.x * (0.35 - s.eye.z) / ray.z;
        return s.post && x > 0 && x < 0.03;
    }
    static double ahead(const Sight& s, dvec3 ray) { return ((on_post(s, ray) ? 0.35 : s.eye.z > 0 ? -1.5 : 1.5) - s.eye.z) / ray.z; }
    static dvec3 light(const Sight& s, dvec3 ray) { return on_post(s, ray) ? dvec3(kPost) : on_the_wall(dvec3(s.eye) + ahead(s, ray) * ray); }
};
View draw(const Sight& s, double clock)
{
    static const Glass glass;
    View v(s);
    cpu_pane_drops_draw(glass.panes, v.gbuffer, v.picture, v.rays, v.view_proj, {}, falls(s.rain, clock, s.mistake));
    return v;
}
// Snell, by what of a direction lies along a surface: that share is divided by how much slower light gets.
bool bent(dvec3& way, dvec3 normal, double into)
{
    const double through = glm::dot(way, normal);
    const dvec3 along = (way - through * normal) / into;
    if (through >= 0 || glm::dot(along, along) >= 1) return false;
    way = along - std::sqrt(1 - glm::dot(along, along)) * normal;
    return true;
}

struct Lens {
    double error = 0, change = 0, judged = 0;       // rms over the pixels with drops; how far those are from the picture without them
};
Lens lenses(Sight s)
{
    constexpr double kClock = 5.5;
    static const Glass glass;
    const View dry(s), wet = draw(s, kClock);
    const dvec3 eye = s.eye, out = {0, 0, 1};
    constexpr double kX[] = {-0.375, -0.125, 0.125, 0.375}, kY[] = {-0.125, 0.375, -0.375, 0.125};
    Lens l;
    for (uint32_t y = 0; y < s.size.height; y += 5) {           // some of the pixels will do
        for (uint32_t x = 0; x < s.size.width; x += 5) {
            dvec3 right(0);
            bool any_drop = false, known = true;
            const dvec3 own = View::light(s, dry.ray_at(x + 0.5, y + 0.5));
            for (int i = 0; i < 4 && known; ++i) {
                const dvec3 ray = dry.ray_at(x + 0.5 + kX[i], y + 0.5 + kY[i]), on_pane = eye - ray * (eye.z / ray.z);
                const glm::vec4 w = water(glass, s.rain, kClock, 0, {on_pane.x + 1, 2 - on_pane.y}, 0.001f, {1, 1}).pixels[0];
                if (w.z == 0) {
                    right += own / 4.0;
                    continue;
                }
                any_drop = true;
                const dvec3 round = {w.x, -w.y, std::sqrt(1 - double(w.x) * w.x - double(w.y) * w.y)};
                dvec3 way = glm::normalize(ray);
                const bool passes = eye.z > 0 ? bent(way, round, 1.333) && bent(way, out, 1 / 1.333) : bent(way, -out, 1.333) && bent(way, -round, 1 / 1.333);
                if (!passes) {
                    right += 0.25 * own / 4.0;
                    continue;
                }
                const dvec3 thing = on_pane + way * ((eye.z > 0 ? -1.5 : 1.5) / way.z);
                // Is it in the picture at all, and seen through the pane?
                const dvec3 to = thing - eye;
                const double ahead = glm::dot(to, dvec3(dry.rays.ahead));
                const dvec3 off = to / ahead - dvec3(dry.rays.forward), spot = eye - to * (eye.z / to.z);
                known = std::abs(glm::dot(off, dvec3(dry.rays.right)) / glm::dot(dvec3(dry.rays.right), dvec3(dry.rays.right))) < 0.98 &&
                        std::abs(glm::dot(off, dvec3(dry.rays.down)) / glm::dot(dvec3(dry.rays.down), dvec3(dry.rays.down))) < 0.98 && std::abs(spot.x) < 1 && spot.y > 0 && spot.y < 2;
                right += on_the_wall(thing) / 4.0;
            }
            if (!any_drop || !known) continue;
            const size_t pixel = size_t{y} * s.size.width + x;
            const dvec3 wrong = dvec3(wet.picture.pixels[pixel]) - right, changed = dvec3(dry.picture.pixels[pixel]) - right;
            l.error += glm::dot(wrong, wrong) / 3;
            l.change += glm::dot(changed, changed) / 3;
            l.judged += 1;
        }
    }
    l.error = std::sqrt(l.error / l.judged);
    l.change = std::sqrt(l.change / l.judged);
    return l;
}

void sights()
{
    // A wide view, so that most of what drops show is in the picture.
    const Sight outside = {.fov = 50, .size = {1920, 1088}, .small = {1280, 726}}, inside = {.eye = {0.1f, 1.1f, -0.7f}, .yaw = 172, .fov = 50, .size = {1920, 1088}, .small = {1280, 726}};
    for (const auto& [name, sight] : {std::pair("from the street", outside), {"from the room", inside}}) {
        Sight upright = sight;
        upright.mistake = 300;
        const Lens right = lenses(sight), wrong = lenses(upright);
        // The truth looks for water at each of the four places of a pixel and through each by itself. The
        // shader looks for it once for four pixels, and through it once for each. They differ at the rims.
        expect(right.judged > 1000 && right.error < 0.5 * right.change, text("%s: what is in %.0f pixels of drops is %.3f off, where drops change the light by %.3f", name, right.judged, right.error, right.change));
        expect(wrong.error > 1.2 * right.change, text("%s, the right way up (300): %.3f off", name, wrong.error));
    }

    // A post before the pane: no drop shows it, since it is on this side of the glass.
    Sight post = {.post = true};
    const auto brightest = [&](uint32_t mistake) {
        post.mistake = mistake;
        const View v = draw(post, 5.5);
        double most = 0;
        for (uint32_t i = 0; i < v.picture.pixels.size(); ++i) {
            const dvec3 ray = v.ray_at(i % post.size.width + 0.5, i / post.size.width + 0.5);
            // Beside its edge, where a pixel of the smaller G-buffer covers both, one cannot tell.
            const bool near_post = View::on_post(post, ray) || View::on_post(post, ray + 0.01 * dvec3(v.rays.right)) || View::on_post(post, ray - 0.01 * dvec3(v.rays.right));
            if (!near_post) most = std::max(most, double(v.picture.pixels[i].r));
        }
        return most;
    };
    const double hidden = brightest(0), shown = brightest(304);
    expect(hidden < 2, text("what stands before the pane is not seen in it: the brightest drop %.2f", hidden));
    expect(shown > 10, text("else (304) it is %.1f", shown));

    // Far away, without rain and without a pane: bit for bit the picture as it was.
    const auto untouched = [](const Sight& s) { return draw(s, 5.5).picture.pixels == View(s).picture.pixels; };
    expect(!untouched({}) && !untouched({.eye = {0.1f, 1.1f, 2.6f}, .fov = 5}), "drops are seen from 0.7 m and through a long lens from 2.6 m");
    expect(untouched({.eye = {0.1f, 1.1f, 3.25f}, .fov = 5}), "from more than 3.2 m nothing changes");
    expect(untouched({.rain = 0}), "without rain nothing changes");
    expect(untouched({.yaw = 180}), "nor with the pane behind the eye");

    // Damaged numbers and odd places: no pixel that is no number.
    bool plain = true;
    for (const glm::vec3& eye : {glm::vec3(0, 1, 1e-4f), {0.99f, 1, 0.01f}, {0, 1, 0}, {5, 1, 0.05f}}) {
        for (const float yaw : {0.0f, 89.0f, 179.0f}) {
            for (const glm::vec4& p : draw({.eye = eye, .yaw = yaw, .fov = 90}, 5.5).picture.pixels) plain = plain && p.r >= 0 && p.r < 10;
        }
    }
    expect(plain, "with the eye in the glass, along it and beside it");
}

}   // namespace

int main()
{
    ledges();
    turns();
    drops();
    sights();
    expect(CpuImage::faults == 0, text("%u accesses outside an image", CpuImage::faults.load()));
    std::printf("%s\n", g_failures == 0 ? "pane drops ok" : "pane drops WRONG");
    return g_failures == 0 ? 0 : 1;
}
