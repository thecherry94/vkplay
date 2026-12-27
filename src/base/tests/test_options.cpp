// Unit tests for parse_options. Plain executable: returns the failure count.
#include "base/options.h"

#include <cstdio>
#include <initializer_list>
#include <vector>

static int g_failures = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

static ParseResult parse(std::initializer_list<const char*> args)
{
    std::vector<const char*> v(args);
    return parse_options(v);
}

static void defaults_when_no_arguments()
{
    const ParseResult r = parse({});
    CHECK(r.error.empty());
    CHECK(r.options.width == 1280);
    CHECK(r.options.height == 720);
    CHECK(r.options.frames == 3);
    CHECK(r.options.screenshot_path.empty());
    CHECK(r.options.gpu.empty());
    CHECK(!r.options.validate);
    CHECK(!r.options.selftest);
    CHECK(!r.options.list_gpus);
    CHECK(!r.options.help);
}

static void size_is_parsed()
{
    ParseResult r = parse({"--size", "800x600"});
    CHECK(r.error.empty());
    CHECK(r.options.width == 800);
    CHECK(r.options.height == 600);

    r = parse({"--size", "3840x2160"});
    CHECK(r.error.empty());
    CHECK(r.options.width == 3840);
    CHECK(r.options.height == 2160);
}

static void frames_is_parsed()
{
    const ParseResult r = parse({"--frames", "10"});
    CHECK(r.error.empty());
    CHECK(r.options.frames == 10);
}

static void value_options_set_their_fields()
{
    ParseResult r = parse({"--screenshot", "out.png"});
    CHECK(r.error.empty());
    CHECK(r.options.screenshot_path == "out.png");

    r = parse({"--gpu", "nvidia"});
    CHECK(r.error.empty());
    CHECK(r.options.gpu == "nvidia");

    r = parse({"--gpu", "1"});
    CHECK(r.error.empty());
    CHECK(r.options.gpu == "1");
}

static void flags_set_their_fields()
{
    CHECK(parse({"--validate"}).options.validate && !parse({"--validate"}).options.validate_shaders);
    CHECK(parse({"--validate-shaders"}).options.validate && parse({"--validate-shaders"}).options.validate_shaders);
    CHECK(parse({"--selftest"}).options.selftest);
    CHECK(parse({"--list-gpus"}).options.list_gpus);
    CHECK(parse({"--help"}).options.help);
    CHECK(parse({"--validate"}).error.empty());
}

static void record_is_parsed()
{
    CHECK(parse({"--screenshot", "a.png", "--record", "4"}).options.record == 4);
    CHECK(!parse({"--record", "4"}).error.empty());
    CHECK(!parse({"--screenshot", "a.png", "--record", "0"}).error.empty());
}

static void shader_stats_is_parsed()
{
    CHECK(parse({"--shader-stats"}).error.empty() && parse({"--shader-stats"}).options.shader_stats);
    CHECK(!parse({}).options.shader_stats);
}

static void late_is_parsed()
{
    CHECK(parse({"--screenshot", "a.png", "--late"}).options.late);
    CHECK(!parse({"--screenshot", "a.png"}).options.late);
    CHECK(!parse({"--late"}).error.empty());
    // These make or destroy things in the middle of a run, or wait for a frame
    // that has not been sent.
    CHECK(!parse({"--screenshot", "a.png", "--late", "--record", "2"}).error.empty());
    CHECK(!parse({"--screenshot", "a.png", "--late", "--ui"}).error.empty());
    CHECK(!parse({"--screenshot", "a.png", "--late", "--inject-error", "memory"}).error.empty());
    CHECK(!parse({"--screenshot", "a.png", "--late", "--set", "scale=0.5@3"}).error.empty());
    CHECK(parse({"--screenshot", "a.png", "--late", "--set", "scale=0.5"}).error.empty());
}

static void several_options_combine()
{
    const ParseResult r = parse({"--validate", "--screenshot", "a.png", "--frames", "5", "--size", "640x480"});
    CHECK(r.error.empty());
    CHECK(r.options.validate);
    CHECK(r.options.screenshot_path == "a.png");
    CHECK(r.options.frames == 5);
    CHECK(r.options.width == 640);
    CHECK(r.options.height == 480);
}

static void malformed_input_is_an_error()
{
    CHECK(!parse({"--size", "0x0"}).error.empty());
    CHECK(!parse({"--size", "12"}).error.empty());
    CHECK(!parse({"--size", "axb"}).error.empty());
    CHECK(!parse({"--size", "800x600x2"}).error.empty());
    CHECK(!parse({"--size"}).error.empty());
    CHECK(!parse({"--frames", "0"}).error.empty());
    CHECK(!parse({"--frames", "-1"}).error.empty());
    CHECK(!parse({"--frames", "3abc"}).error.empty());
    CHECK(!parse({"--frames"}).error.empty());
    CHECK(!parse({"--screenshot"}).error.empty());
    CHECK(!parse({"--gpu"}).error.empty());
    CHECK(!parse({"--bogus"}).error.empty());
    CHECK(!parse({"stray"}).error.empty());
}

static void screenshot_and_selftest_exclude_each_other()
{
    CHECK(!parse({"--screenshot", "a.png", "--selftest"}).error.empty());
}

static void inject_error_is_parsed()
{
    CHECK(parse({}).options.inject_error.empty());
    CHECK(parse({"--inject-error", "validation"}).options.inject_error == "validation");
    CHECK(parse({"--inject-error", "sync"}).options.inject_error == "sync");
    CHECK(parse({"--inject-error", "sync"}).error.empty());
    CHECK(parse({"--inject-error", "many"}).error.empty());
    CHECK(parse({"--inject-error", "memory"}).error.empty());
    CHECK(parse({"--inject-error", "resize"}).error.empty());
    CHECK(!parse({"--inject-error", "bogus"}).error.empty());
    CHECK(!parse({"--inject-error"}).error.empty());
}

static void scene_is_parsed()
{
    CHECK(parse({}).options.scene.empty());
    CHECK(parse({"--scene", "triangle"}).options.scene == "triangle");
    CHECK(parse({"--scene", "triangle"}).error.empty());
    CHECK(!parse({"--scene"}).error.empty());
}

static void camera_is_parsed()
{
    CHECK(parse({}).options.camera.empty());
    const ParseResult r = parse({"--camera", "0,1.5,-5,180,-12"});
    CHECK(r.error.empty());
    CHECK(r.options.camera == "0,1.5,-5,180,-12");
    // A negative first number is a value, not the next option.
    CHECK(parse({"--camera", "-1,2,3,0,0"}).error.empty());
}

static void camera_malformed_is_an_error()
{
    CHECK(!parse({"--camera", "1,2,3"}).error.empty());
    CHECK(!parse({"--camera", "1,2,3,0,120"}).error.empty());
    CHECK(!parse({"--camera"}).error.empty());
    CHECK(parse({"--camera", "1,2,3"}).error.find("1,2,3") != std::string::npos);
}

static void path_is_parsed()
{
    CHECK(parse({"--path", "turn:0.5", "--screenshot", "x.png"}).options.path == "turn:0.5");
    CHECK(parse({"--path", "orbit:1,3", "--benchmark", "x.json"}).error.empty());
    CHECK(parse({"--flight", "a.txt"}).options.flight == "a.txt");
    CHECK(parse({"--flight", "a.txt", "--screenshot", "x.png"}).error.empty());
    CHECK(!parse({"--flight", "a.txt", "--path", "turn:1", "--screenshot", "x.png"}).error.empty());
    CHECK(!parse({"--flight", "a.txt", "--selftest"}).error.empty());
    CHECK(parse({"--flight", "a.txt", "--pace", "200"}).error.empty());        // how even is it on the way
    CHECK(parse({"--walk", "a.txt", "--screenshot", "x.png"}).options.walk == "a.txt");
    CHECK(!parse({"--walk", "a.txt", "--flight", "b.txt"}).error.empty());
    CHECK(!parse({"--walk", "a.txt", "--path", "turn:1", "--screenshot", "x.png"}).error.empty());
    CHECK(parse({"--on-foot", "--flight", "a.txt"}).options.on_foot && parse({"--on-foot", "--flight", "a.txt"}).error.empty());
    CHECK(!parse({"--path", "turn:0.5"}).error.empty());   // the person at the controls moves the camera
    CHECK(parse({"--path", "sideways:1", "--screenshot", "x.png"}).error.find("sideways:1") != std::string::npos);
}

static void ui_and_assets_are_parsed()
{
    CHECK(!parse({}).options.ui);
    CHECK(parse({"--ui"}).options.ui);
    CHECK(parse({"--ui", "--selftest"}).error.empty());
    CHECK(parse({}).options.assets.empty());
    CHECK(parse({"--assets", "C:/somewhere"}).options.assets == "C:/somewhere");
    CHECK(!parse({"--assets"}).error.empty());
    CHECK(parse({}).options.things.empty() && parse({"--things", "a.txt"}).options.things == "a.txt" && !parse({"--things"}).error.empty());
    CHECK(parse({}).options.textures.empty() && parse({"--textures", "somewhere"}).options.textures == "somewhere" && !parse({"--textures"}).error.empty());
}

static void benchmark_is_parsed()
{
    CHECK(parse({}).options.benchmark_path.empty());
    ParseResult r = parse({"--benchmark", "b.json"});
    CHECK(r.error.empty() && r.options.benchmark_path == "b.json");
    CHECK(r.options.frames == 300);                                               // enough for steady numbers
    CHECK(parse({"--frames", "7", "--benchmark", "b.json"}).options.frames == 7);   // in either order
    CHECK(parse({"--benchmark", "b.json", "--frames", "3"}).options.frames == 3);
    CHECK(!parse({"--benchmark"}).error.empty());
    CHECK(!parse({"--benchmark", "b.json", "--screenshot", "a.png"}).error.empty());
    CHECK(!parse({"--benchmark", "b.json", "--selftest"}).error.empty());
}

static void model_and_settings_are_parsed()
{
    CHECK(parse({"--model", "a/b.glb"}).options.model == "a/b.glb");
    CHECK(!parse({"--model"}).error.empty());
    const ParseResult r = parse({"--set", "exposure=-1.5", "--set", "view=3"});
    CHECK(r.error.empty() && r.options.settings.size() == 2);
    if (r.options.settings.size() == 2) {
        CHECK(r.options.settings[0].name == "exposure" && r.options.settings[0].value == -1.5f);
        CHECK(r.options.settings[1].name == "view" && r.options.settings[1].value == 3.0f);
    }
    CHECK(!parse({"--set", "exposure"}).error.empty());
    CHECK(!parse({"--set", "=1"}).error.empty());
    CHECK(!parse({"--set", "exposure=x"}).error.empty());
    CHECK(!parse({"--set", "exposure=1x"}).error.empty());
    // From a certain frame on.
    const ParseResult later = parse({"--set", "upscaler=2@30"});
    CHECK(later.error.empty() && later.options.settings.size() == 1);
    if (later.options.settings.size() == 1) {
        const Setting& s = later.options.settings[0];
        CHECK(s.name == "upscaler" && s.value == 2.0f && s.frame == 30);
    }
    CHECK(r.options.settings[0].frame == 0);
    for (const char* wrong : {"a=1@", "a=1@0", "a=1@-2", "a=1@x", "a=@3", "a@3", "a@3=1", "a=1@2@3"}) CHECK(!parse({"--set", wrong}).error.empty());
}

static void pace_present_and_trace_are_parsed()
{
    CHECK(parse({"--pace", "200"}).options.pace_frames == 200);
    CHECK(!parse({"--pace", "5"}).error.empty() && !parse({"--pace"}).error.empty());
    CHECK(!parse({"--pace", "200", "--selftest"}).error.empty());
    CHECK(parse({"--present", "mailbox"}).options.present == "mailbox");
    CHECK(parse({"--fullscreen", "--pace", "200"}).options.fullscreen && parse({"--fullscreen", "--pace", "200"}).error.empty());
    CHECK(!parse({"--fullscreen", "--screenshot", "a.png"}).error.empty() && !parse({"--fullscreen", "--selftest"}).error.empty());
    CHECK(!parse({"--present", "soon"}).error.empty());
    CHECK(parse({"--trace", "t.csv"}).options.trace_path == "t.csv");
}

static void error_names_the_offending_argument()
{
    CHECK(parse({"--bogus"}).error.find("--bogus") != std::string::npos);
    CHECK(parse({"--size", "12"}).error.find("12") != std::string::npos);
}

int main()
{
    defaults_when_no_arguments();
    size_is_parsed();
    frames_is_parsed();
    value_options_set_their_fields();
    flags_set_their_fields();
    several_options_combine();
    malformed_input_is_an_error();
    screenshot_and_selftest_exclude_each_other();
    inject_error_is_parsed();
    scene_is_parsed();
    camera_is_parsed();
    camera_malformed_is_an_error();
    path_is_parsed();
    ui_and_assets_are_parsed();
    benchmark_is_parsed();
    model_and_settings_are_parsed();
    pace_present_and_trace_are_parsed();
    record_is_parsed();
    late_is_parsed();
    shader_stats_is_parsed();
    error_names_the_offending_argument();

    if (g_failures == 0) std::printf("all option tests passed\n");
    return g_failures;
}
