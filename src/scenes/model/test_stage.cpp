// A scene that steers the renderer through Stage, in the real frame loop.
//   test_stage said <lane.gltf> <picture.png>       what tests/things/stage.txt says, by calls: must be the same picture
//   test_stage shift <lane.gltf> <picture.png> [mistake]     a camera, a rope and a lamp travel; with -shift.png at the end the middle of the world jumps in frame 20
//   test_stage same <picture.png> <picture-shift.png>          and nobody may see that
//   test_stage field <lane.gltf> <times.json|picture.png> [1]   for measuring: 5000 things that rest, up to 40 km away, and 60 that move; 1: the middle of the world jumps once a second
//   test_stage effects <shapes.gltf> <picture[-shift].png> [mistake]     space, a rock, a ship and one of each effect; once more after a jump
//   test_stage bodies <shapes.gltf> <picture.png>    three bodies in the sky, one before another: each covers the pixels that it has to, and the nearer hides the farther
//   test_stage alike <a.png> <b.png> <pixels>        at most so many may differ
//   test_stage arrives <yard.gltf> <picture.png>     a wall from the start, and one that arrives, goes and comes again; the second picture ends in -arrived.png
//   test_stage patterns <lane.gltf> <folder>        only the names of the file count: an empty world, then a drum in it, then a lamp beside the drum
#include "base/app.h"
#include "base/image_io.h"
#include "base/options.h"
#include "scenes/model/stage.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

namespace {

int g_failures = 0;
void expect(bool ok, const char* what)
{
    if (ok) return;
    std::printf("FAIL %s\n", what);
    ++g_failures;
}

glm::mat4 placed(glm::vec3 at, float yaw, float size = 1)
{
    return glm::scale(glm::rotate(glm::translate(glm::mat4(1), at), glm::radians(yaw), glm::vec3(0, 1, 0)), glm::vec3(size));
}

struct Steered final : Scene {
    std::unique_ptr<Stage> stage;
    std::function<void(Stage&, const SceneFrame&)> say;
    std::function<glm::vec3(uint64_t)> moved;           // if given: how far the middle of the world has gone in this frame, and whoever looks with it

    bool create(Gpu& gpu, const SceneInit& init) override { return stage->create(gpu, init); }
    bool resize(Gpu& gpu, VkExtent2D extent) override { return stage->resize(gpu, extent); }
    bool set(std::string_view name, float value) override { return stage->set(name, value); }
    void destroy(Gpu& gpu) override { stage->destroy(gpu); }
    bool draw(const SceneFrame& frame) override
    {
        say(*stage, frame);
        if (!moved) return stage->draw(frame);
        SceneFrame there = frame;
        const auto put = [](glm::mat4& view, glm::vec3& place, glm::vec3 by) { place += by, view[3] = glm::vec4(-(glm::mat3(view) * place), 1); };
        put(there.view, there.camera_position, moved(frame.index)), put(there.previous.view, there.previous.position, moved(frame.index));
        there.view_proj = there.proj * there.view;
        return stage->draw(there);
    }
};

Options options_for(const char* model, const std::string& picture)
{
    Options o;
    o.width = 320, o.height = 180, o.frames = 48;
    o.model = model, o.screenshot_path = picture, o.validate = true;
    o.camera = "0.15,1.62,4,0,-12";
    o.settings = {{"upscaler", 0}, {"wind", 1}, {"renderer", 0}, {"view_rays", 1}};
    return o;
}

const std::vector<ThingsScript::Run> kRuns = {{.kind = Kind::Rests, .count = 3, .meshes = {"drum"}}, {.kind = Kind::Moves, .count = 2, .meshes = {"rope"}}};

int as_the_script(const char* model, const char* picture)
{
    Steered scene;
    scene.stage = make_stage({.runs = kRuns});
    Handle a, b, r;
    scene.say = [&](Stage& s, const SceneFrame& f) {
        if (!r && f.time >= 0.1) {
            expect(s.mesh("nobody") == UINT32_MAX && s.mesh("drum") != s.mesh("rope"), "meshes have names");
            a = s.spawn(0, s.mesh("drum"), placed({-1, 0.02f, 1.5f}, 0));
            r = s.spawn(1, s.mesh("rope"), placed({2, 1.5f, -2}, 100));
            expect(a && r, "both come");
        }
        if (!b && f.time >= 0.15) b = s.spawn(0, s.mesh("drum"), placed({0.6f, 0.02f, 0.6f}, 75, 1.2f));
        if (a && f.time >= 0.2) {
            expect(s.remove(0, a) && !s.remove(0, a), "one goes, and only once");
            a = {};
        }
        if (r && f.time >= 0.3) expect(s.move(1, r, placed({0.4f, 1.5f, -0.4f}, 30)), "one moves");
    };
    expect(app_run(options_for(model, picture), scene) == 0, "it runs");
    return g_failures;
}

// A wall that stands in the scene from the start, or arrives out of the same file: the same picture. Then it goes and comes again, five times, in both berths: nothing is left behind.
int arrives(const char* model, const std::string& picture)
{
    for (const bool there : {true, false}) {
        Steered scene;
        StageWish wish = {.runs = {{.kind = Kind::Rests, .count = 6, .meshes = {"wall"}}, {.kind = Kind::Rests, .count = 6, .meshes = {}, .parts = 4}}, .only_patterns = true};
        if (!there) wish.room = MeshRoom{.vertices = 4000, .triangles = 4000, .materials = 8, .textures = 8, .berths = 2};
        scene.stage = make_stage(wish);
        Handle mesh, thing;
        int turns = 0;
        bool goes = false;
        scene.say = [&](Stage& s, const SceneFrame& f) {
            const glm::mat4 at = placed({0, 0, 0}, 20);
            if (there) {
                if (!thing) thing = s.spawn(0, s.mesh("wall"), at, true);
                return;
            }
            if (goes) {
                if (!s.leaves(mesh)) return;            // asked again in the next frame
                goes = false, mesh = {};
            }
            if (!mesh) {
                mesh = s.arrives(model, "wall", static_cast<uint32_t>(turns % 2));
                expect(s.how_far(mesh) != Stage::Arriving::Never, "it is on its way");
            }
            if (!thing) {
                expect(s.finish_arriving(), "it is waited for");
                if (s.how_far(mesh) != Stage::Arriving::Ready) return;
                thing = s.spawn(1, mesh, at, true);
                expect(bool(thing), "it stands there");
            } else if (turns < 5 && f.index % 9 == 8) {
                expect(s.remove(1, thing, true) && !s.leaves(mesh), "not while something of it is still in the tables");
                thing = {}, goes = true, ++turns;
            }
        };
        Options o = options_for(model, there ? picture : picture.substr(0, picture.size() - 4) + "-arrived.png");
        o.frames = 120;
        expect(app_run(o, scene) == 0 && thing && (there || turns == 5), "it runs");
    }
    return g_failures;
}

// Drums by night beside a lamp, one of them on its way; whoever looks travels past them, a little on his side.
struct Traveller final : Scene {
    std::unique_ptr<Stage> stage = make_stage({.runs = {kRuns[0], {.kind = Kind::Moves, .count = 2, .meshes = {"drum"}}}, .only_patterns = true, .lamps = true});
    bool jumps = false;
    uint32_t frame = 0;
    glm::vec3 middle = {};          // how far everything has been moved
    Handle flies, lamp;
    std::vector<Handle> drums;

    bool create(Gpu& gpu, const SceneInit& init) override { return stage->create(gpu, init); }
    bool resize(Gpu& gpu, VkExtent2D extent) override { return stage->resize(gpu, extent); }
    bool set(std::string_view name, float value) override { return stage->set(name, value); }
    void destroy(Gpu& gpu) override { stage->destroy(gpu); }
    bool draw(const SceneFrame& f) override { return stage->draw(f); }
    bool drives() const override { return true; }

    SceneView drive(const Controls&, float) override
    {
        SceneView v;
        if (jumps && frame == 20) {
            v.shifted = {2048, 0, -1024};
            middle += v.shifted;
            expect(stage->shift(v.shifted), "the world moves");
        }
        const float t = static_cast<float>(frame) / 64;
        const glm::mat4 now = placed(middle + glm::vec3(1.5f - 4 * t, 0.9f, 1.5f), 90 * t);
        const FreeLamp shines = {.place = middle + glm::vec3(-0.5f + t, 1.2f, 3.5f), .light = glm::vec3(60, 40, 25)};
        if (frame == 0) {
            for (const float x : {-1.25f, 0.0f, 1.5f}) drums.push_back(stage->spawn(0, stage->mesh("drum"), placed(middle + glm::vec3(x, 0, -x), 20 * x), true));
            flies = stage->spawn(1, stage->mesh("drum"), now, true);
            lamp = lamp_add(stage->lamps(), shines);
            lamp_add(stage->lamps(), {.place = middle + glm::vec3(-2, 1.5f, 1.5f), .light = glm::vec3(5, 5, 30)});       // nobody speaks of it again
        }
        if (frame == 10) stage->remove(0, drums[0]);
        if (frame == 18) drums[0] = stage->spawn(0, stage->mesh("drum"), placed(middle + glm::vec3(-0.75f, 0, 1), 0));       // still waits when the world moves
        stage->move(1, flies, now);
        lamp_change(stage->lamps(), lamp, shines);
        v.position = middle + glm::vec3(-0.5f + t, 1.0f, 4.5f);
        const glm::mat4 turned = glm::rotate(glm::rotate(glm::mat4(1), -0.12f, glm::vec3(1, 0, 0)), 0.3f, glm::vec3(0, 0, 1));
        v.view = glm::transpose(turned) * glm::translate(glm::mat4(1), -v.position);
        ++frame;
        return v;
    }
};

// What a jump costs, and how things look that are up to 40 km away: 5000 that rest and 60 that move, large ones farther out.
struct Field final : Scene {
    static constexpr uint32_t kRests = 5000, kMoves = 60, kEvery = 60;
    std::unique_ptr<Stage> stage = make_stage({.runs = {{.kind = Kind::Rests, .count = kRests, .meshes = {"drum"}}, {.kind = Kind::Moves, .count = kMoves, .meshes = {"drum"}}}, .only_patterns = true, .lamps = true});
    bool jumps = false;
    uint32_t frame = 0;
    glm::dvec3 middle = {};
    std::vector<Handle> flying;

    bool create(Gpu& gpu, const SceneInit& init) override { return stage->create(gpu, init); }
    bool resize(Gpu& gpu, VkExtent2D extent) override { return stage->resize(gpu, extent); }
    bool set(std::string_view name, float value) override { return stage->set(name, value); }
    void destroy(Gpu& gpu) override { stage->destroy(gpu); }
    bool draw(const SceneFrame& f) override { return stage->draw(f); }
    bool drives() const override { return true; }

    static float chance(uint32_t i, uint32_t k) { return static_cast<float>(((i * 2654435761u) ^ (k * 40503u * (i + 77))) % 10007) / 10007.0f; }
    glm::mat4 of_moving(uint32_t i) const
    {
        const float t = static_cast<float>(frame) / 60, a = 6.283f * chance(i, 5);
        return placed(glm::vec3(glm::dvec3(60 * std::cos(a + t), 40 * chance(i, 6) - 20, -80 + 60 * std::sin(a + t)) + middle), 100 * t + 57 * a, 3);
    }
    SceneView drive(const Controls&, float) override
    {
        SceneView v;
        if (jumps && frame % kEvery == kEvery - 1) {
            v.shifted = (frame / kEvery) % 2 ? glm::vec3(-2048, 0, 1024) : glm::vec3(2048, 0, -1024);
            middle += v.shifted;
            expect(stage->shift(v.shifted), "the world moves");
        }
        for (uint32_t i = 0; frame == 0 && i < kRests; ++i) {
            const float away = 60 * std::pow(700.0f, chance(i, 1)), across = (chance(i, 2) - 0.5f) * 1.9f, up = (chance(i, 3) - 0.5f) * 1.0f;
            stage->spawn(0, stage->mesh("drum"), placed(glm::vec3(across, up, -1) * away, 360 * chance(i, 4), away * 0.02f + 2), true);
        }
        for (uint32_t i = 0; i < kMoves; ++i) {
            if (frame == 0) flying.push_back(stage->spawn(1, stage->mesh("drum"), of_moving(i), true));
            else stage->move(1, flying[i], of_moving(i));
        }
        v.position = glm::vec3(middle) + glm::vec3(0, 0, -0.5f * static_cast<float>(frame % kEvery));
        v.view = glm::translate(glm::mat4(1), -v.position);
        ++frame;
        return v;
    }
};

int field(const char* model, const std::string& out, bool jumps)
{
    Field scene;
    scene.jumps = jumps;
    Options o = options_for(model, "");
    o.width = 2560, o.height = 1440, o.camera.clear();
    o.validate = false;
    o.frames = 600;
    o.settings = {{"upscaler", 3}, {"renderer", 2}, {"render_lines", 540}, {"sun_elevation", 20}};
    if (out.ends_with(".json")) o.benchmark_path = out;
    else o.screenshot_path = out, o.frames = 30;
    expect(app_run(o, scene) == 0, "it runs");
    return g_failures;
}

int travel(const char* model, const std::string& picture, float mistake)
{
    Traveller scene;
    scene.jumps = picture.ends_with("-shift.png");
    Options o = options_for(model, picture);
    o.frames = 40;
    o.record = 24;
    o.settings = {{"upscaler", 1}, {"renderer", 2}, {"scale", 1}, {"night", 1}, {"break", mistake}};
    expect(app_run(o, scene) == 0, "it runs");
    return g_failures;
}

// The two films of `travel`: may only differ by what rounding does to a ray here and there.
int same_films(const std::string& one, const std::string& other)
{
    int worst = 0;
    for (int f = 16; f < 40; ++f) {
        std::vector<uint8_t> a, b;
        uint32_t width = 0, height = 0;
        const auto file = [f](const std::string& s) { return s.substr(0, s.size() - 4) + "_00" + std::to_string(f) + ".png"; };
        expect(read_image(file(one), width, height, a) && read_image(file(other), width, height, b) && a.size() == b.size() && a.size() == size_t{320} * 180 * 4, "both films are there");
        if (g_failures) return 1;
        int differ = 0;
        for (size_t p = 0; p < a.size(); p += 4) differ += std::max({std::abs(a[p] - b[p]), std::abs(a[p + 1] - b[p + 1]), std::abs(a[p + 2] - b[p + 2])}) > 8;
        if (f < 20) expect(differ == 0, "until the jump they are the same");
        worst = std::max(worst, differ);
    }
    std::printf("in the worst picture %d of 57600 pixels differ by more than 8 of 255\n", worst);
    expect(worst <= 15, "nobody sees the middle of the world jump");
    return g_failures;
}

int alike(const char* one, const char* other, int most)
{
    std::vector<uint8_t> a, b;
    uint32_t width = 0, height = 0;
    expect(read_image(one, width, height, a) && read_image(other, width, height, b) && a.size() == b.size(), "both pictures are there");
    int differ = 0;
    for (size_t p = 0; g_failures == 0 && p < a.size(); p += 4) differ += std::max({std::abs(a[p] - b[p]), std::abs(a[p + 1] - b[p + 1]), std::abs(a[p + 2] - b[p + 2])}) > 8;
    std::printf("%d pixels differ by more than 8 of 255\n", differ);
    expect(differ <= most, "they are alike");
    return g_failures;
}

// Space with a rock and one of each effect, for looking at; and the same with the middle of the world somewhere else, which must be the same picture.
int effects(const char* model, const std::string& picture, float mistake)
{
    Steered scene;
    scene.stage = make_stage({.runs = {{.kind = Kind::Rests, .count = 4, .meshes = {"rock_3", "rock_4"}}, {.kind = Kind::Moves, .count = 1, .meshes = {"fighter_plain"}}}, .only_patterns = true, .lamps = true, .effects = true});
    const bool jumps = picture.ends_with("-shift.png");
    Options o = options_for(model, picture);
    o.width = 1280, o.height = 720, o.frames = 8;
    o.camera = "0,0,0,0,0";
    o.settings = {{"upscaler", 0}, {"renderer", 2}, {"denoise", 0}, {"space", 1}, {"planet_azimuth", 200}, {"planet_elevation", -12}, {"sun_azimuth", 60}, {"sun_elevation", 30}, {"break", mistake}};
    scene.say = [&](Stage& s, const SceneFrame& f) {
        const glm::vec3 m = jumps && f.index >= 5 ? glm::vec3(4096, 0, 2048) : glm::vec3(0);
        Effects& e = s.effects();
        if (f.index == 0) {
            e.stars = {.strength = 1, .to_planet = glm::normalize(glm::vec3(std::sin(glm::radians(200.0f)) * std::cos(glm::radians(-12.0f)), std::sin(glm::radians(-12.0f)), std::cos(glm::radians(200.0f)) * std::cos(glm::radians(-12.0f)))), .planet_degrees = 60};
            s.spawn(0, s.mesh("rock_3"), placed({-30, 10, -90}, 40, 14), true);
            s.spawn(1, s.mesh("fighter_plain"), placed({12, -5, -40}, 200), true);
            effect_add(e, {.look = Look::Flash, .place = {-18, 16, -80}, .light = {30, 14, 5}, .size = 6, .grows = 20, .life = 0.5f});
            effect_add(e, {.look = Look::Smoke, .place = {30, 14, -90}, .light = {0.5f, 0.45f, 0.4f}, .size = 7, .grows = 6, .life = 3, .hides = 0.9f});
        }
        if (jumps && f.index == 5) s.shift(m);
        effect_show(e, {.look = Look::Beam, .place = m + glm::vec3(-6, -8, -30), .other = m + glm::vec3(-30, 10, -90), .light = {2, 14, 5}, .size = 0.25f});
        effect_show(e, {.look = Look::Streak, .place = m + glm::vec3(4, 8, -60), .other = m + glm::vec3(16, 12, -60), .light = {24, 14, 4}, .size = 0.35f});
        EffectPatch spot = {.light = {2, 6, 14}, .radius = 6, .strong = 0.7f, .ring = 0.5f};       // on a ball around the ship
        for (uint32_t i = 0; i < spot.corners.size(); ++i) {
            const glm::vec2 at = (glm::vec2(i % kPatchSide, i / kPatchSide) / static_cast<float>(kPatchSide - 1) * 2.0f - 1.0f) * spot.radius;
            const glm::vec3 n = glm::normalize(glm::vec3(at.x - 4, at.y + 4, 9));
            spot.corners[i] = {.place = m + glm::vec3(12, -5, -40) + 11.0f * n, .normal = n, .cell = at};
        }
        effect_show(e, spot);
        effect_show(e, {.look = Look::Dot, .place = m + glm::vec3(-14, -10, -50), .light = {4, 10, 30}, .size = 2});
    };
    if (jumps) scene.moved = [](uint64_t frame) { return frame >= 5 ? glm::vec3(4096, 0, 2048) : glm::vec3(0); };
    expect(app_run(o, scene) == 0, "it runs");
    return g_failures;
}

int bodies(const char* model, const std::string& picture)
{
    const auto towards = [](float right, float up) { return glm::normalize(glm::vec3(std::tan(glm::radians(right)), std::tan(glm::radians(up)), -1)); };
    const auto wide = [](float degrees) { return std::sin(glm::radians(degrees / 2)); };
    // The sun behind whoever looks: all of them are full. The pale moon looks smaller than the planet that it covers in part, and stands nearer.
    const SpaceBodies seen = {.to_sun = glm::normalize(glm::vec3(0.1f, 0.1f, 1)), .sun = 4, .all = {
        {.to = towards(20, 4), .half = wide(8), .away = 2e8f, .ground = Ground::Ice, .seed = 2, .air = 0},
        {.to = towards(-24, 2), .half = wide(16), .away = 4e8f, .ground = Ground::Rock, .seed = 1, .air = 0, .tint = glm::vec3(2.5f)},
        {.to = towards(14, 0), .half = wide(24), .away = 9e9f, .ground = Ground::Gas, .seed = 3, .axis = glm::normalize(glm::vec3(0.2f, 1, 0.1f)), .air = 0}}};
    Steered scene;
    scene.stage = make_stage({.runs = {{.kind = Kind::Rests, .count = 4, .meshes = {"rock_3", "rock_4"}}}, .only_patterns = true, .effects = true});
    Options o = options_for(model, picture);
    o.width = 960, o.height = 540, o.frames = 4;
    o.camera = "0,0,0,0,0";
    o.settings = {{"upscaler", 0}, {"renderer", 0}, {"space", 1}, {"nebulae", 0}, {"star_light", 0}, {"bloom", 0}, {"auto_exposure", 0}};
    scene.say = [&](Stage& s, const SceneFrame&) { s.bodies(seen); };
    expect(app_run(o, scene) == 0, "it runs");
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> pixels;
    expect(read_image(o.screenshot_path, width, height, pixels) && width == 960, "there is a picture");
    if (g_failures) return 1;
    const float up = std::tan(glm::radians(30.0f)), side = up * 960 / 540;
    int in_one[3] = {}, dark[3] = {}, stray = 0, moon_pale = 0, planet_warm = 0;
    for (uint32_t y = 0; y < height; ++y)
        for (uint32_t x = 0; x < width; ++x) {
            const glm::vec3 d = glm::normalize(glm::vec3(((static_cast<float>(x) + 0.5f) / 480 - 1) * side, (1 - (static_cast<float>(y) + 0.5f) / 270) * up, -1));
            const uint8_t* p = &pixels[(size_t{y} * width + x) * 4];
            int of = -1;                                // the nearest that this pixel shows; they are said in that order
            bool at_an_edge = false;
            for (int i = 2; i >= 0; --i) {
                const float off = glm::length(glm::cross(d, seen.all[static_cast<size_t>(i)].to)), half = seen.all[static_cast<size_t>(i)].half;
                if (off < half) of = i;
                at_an_edge |= std::abs(off - half) < 0.004f;
            }
            if (at_an_edge) continue;
            const int light = p[0] + p[1] + p[2];
            if (of < 0) stray += light > 24;
            else ++in_one[of], dark[of] += light < 24, moon_pale += of == 0 && p[2] + 25 >= p[0], planet_warm += of == 2 && p[0] > p[2] + 12;
        }
    std::printf("moon %d pixels, %d dark, %d pale; rock %d, %d dark; planet %d, %d dark, %d warm; %d bright ones beside them\n", in_one[0], dark[0], moon_pale, in_one[1], dark[1], in_one[2], dark[2], planet_warm, stray);
    expect(in_one[0] > 3000 && in_one[1] > 15000 && in_one[2] > 25000, "all are in the picture");
    for (int i = 0; i < 3; ++i) expect(dark[i] < in_one[i] / 50, "each covers the pixels that it has to");
    expect(stray < 100, "and no others");
    expect(moon_pale > in_one[0] * 8 / 10 && planet_warm > in_one[2] * 8 / 10, "the nearer one hides the farther one");
    return g_failures;
}

int only_patterns(const char* model, const std::string& folder)
{
    std::vector<uint8_t> pictures[3];
    for (int i = 0; i < 3; ++i) {
        Steered scene;
        scene.stage = make_stage({.runs = kRuns, .only_patterns = true, .lamps = true});
        scene.say = [i](Stage& s, const SceneFrame& f) {
            if (f.index != 0) return;
            if (i > 0) expect(bool(s.spawn(0, s.mesh("drum"), placed({0, 1, 1.5f}, 0), true)), "the drum comes");
            if (i > 1) lamp_add(s.lamps(), {.place = {0.5f, 1.8f, 2.8f}, .light = glm::vec3(60, 6, 6)});
        };
        Options o = options_for(model, folder + "/stage_patterns_" + std::to_string(i) + ".png");
        o.frames = 6;
        o.settings = {{"upscaler", 0}, {"renderer", 2}, {"denoise", 0}, {"night", 1}};
        expect(app_run(o, scene) == 0, "it runs");
        uint32_t width = 0, height = 0;
        expect(read_image(o.screenshot_path, width, height, pictures[i]) && width == 320, "there is a picture");
        if (g_failures) return 1;
    }
    int drum = 0, redder = 0, around = 0;
    for (size_t p = 0; p < pictures[0].size(); p += 4) {
        const auto pixel = [&](int i, size_t c) { return static_cast<int>(pictures[i][p + c]); };
        const bool here = std::abs(pixel(0, 0) - pixel(1, 0)) + std::abs(pixel(0, 1) - pixel(1, 1)) + std::abs(pixel(0, 2) - pixel(1, 2)) > 12;
        drum += here;
        redder += here && pixel(2, 0) - pixel(1, 0) > 20 + pixel(2, 1) - pixel(1, 1);
        around += !here && std::abs(pixel(2, 0) - pixel(1, 0)) > 40;
    }
    std::printf("the drum: %d pixels, %d of them red in the light of the lamp, %d others\n", drum, redder, around);
    expect(drum > 500 && drum < 900, "a drum stands in an empty world");
    expect(redder > drum / 5, "the lamp lights it");
    expect(around < 300, "and nothing else is there to be lit");
    return g_failures;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc < 4) return 2;
    if (std::string(argv[1]) == "shift") return travel(argv[2], argv[3], argc > 4 ? static_cast<float>(std::atof(argv[4])) : 0.0f);
    if (std::string(argv[1]) == "field") return field(argv[2], argv[3], argc > 4);
    if (std::string(argv[1]) == "alike") return argc == 5 ? alike(argv[2], argv[3], std::atoi(argv[4])) : 2;
    if (std::string(argv[1]) == "effects") return effects(argv[2], argv[3], argc > 4 ? static_cast<float>(std::atof(argv[4])) : 0.0f);
    if (std::string(argv[1]) == "arrives") return arrives(argv[2], argv[3]);
    if (std::string(argv[1]) == "bodies") return bodies(argv[2], argv[3]);
    if (std::string(argv[1]) == "same") return same_films(argv[2], argv[3]);
    return std::string(argv[1]) == "said" ? as_the_script(argv[2], argv[3]) : only_patterns(argv[2], argv[3]);
}
