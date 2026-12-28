// A scene that steers the renderer through Stage, in the real frame loop.
//   test_stage said <lane.gltf> <picture.png>       what tests/things/stage.txt says, by calls: must be the same picture
//   test_stage patterns <lane.gltf> <folder>        only the names of the file count: an empty world, then a drum in it, then a lamp beside the drum
#include "base/app.h"
#include "base/image_io.h"
#include "base/options.h"
#include "scenes/model/stage.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cstdio>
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

    bool create(Gpu& gpu, const SceneInit& init) override { return stage->create(gpu, init); }
    bool resize(Gpu& gpu, VkExtent2D extent) override { return stage->resize(gpu, extent); }
    bool set(std::string_view name, float value) override { return stage->set(name, value); }
    void destroy(Gpu& gpu) override { stage->destroy(gpu); }
    bool draw(const SceneFrame& frame) override
    {
        say(*stage, frame);
        return stage->draw(frame);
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
    if (argc != 4) return 2;
    return std::string(argv[1]) == "said" ? as_the_script(argv[2], argv[3]) : only_patterns(argv[2], argv[3]);
}
