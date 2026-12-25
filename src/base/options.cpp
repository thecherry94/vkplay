#include "base/options.h"

#include "base/camera.h"
#include "base/camera_path.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <string_view>

namespace {

constexpr uint32_t kMaxDimension = 16384;
constexpr uint32_t kMaxFrames = 1'000'000;

// Whole string must be a decimal number.
bool parse_uint(std::string_view text, uint32_t& out)
{
    if (text.empty()) return false;
    const char* end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), end, out);
    return ec == std::errc() && ptr == end;
}

bool parse_float(std::string_view text, float& out)
{
    const char* end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), end, out);
    return !text.empty() && ec == std::errc() && ptr == end && std::isfinite(out);
}

bool parse_size(std::string_view text, uint32_t& width, uint32_t& height)
{
    const size_t x = text.find('x');
    if (x == std::string_view::npos) return false;
    if (!parse_uint(text.substr(0, x), width) || !parse_uint(text.substr(x + 1), height)) return false;
    return width >= 1 && height >= 1 && width <= kMaxDimension && height <= kMaxDimension;
}

}   // namespace

ParseResult parse_options(std::span<const char* const> args)
{
    ParseResult result;
    Options& o = result.options;
    bool frames_given = false;

    for (size_t i = 0; i < args.size(); ++i) {
        const std::string_view arg = args[i];

        // Fetches the value following a "--name value" option.
        auto value = [&](std::string_view& out) {
            if (i + 1 >= args.size() || std::string_view(args[i + 1]).starts_with("--")) {
                result.error = "missing value for " + std::string(arg);
                return false;
            }
            out = args[++i];
            return true;
        };

        std::string_view v;
        if (arg == "--help") {
            o.help = true;
        } else if (arg == "--validate") {
            o.validate = true;
        } else if (arg == "--validate-shaders") {
            o.validate = o.validate_shaders = true;
        } else if (arg == "--shader-stats") {
            o.shader_stats = true;
        } else if (arg == "--selftest") {
            o.selftest = true;
        } else if (arg == "--list-gpus") {
            o.list_gpus = true;
        } else if (arg == "--screenshot") {
            if (!value(v)) return result;
            o.screenshot_path = v;
        } else if (arg == "--record") {
            if (!value(v)) return result;
            if (!parse_uint(v, o.record) || o.record == 0) {
                result.error = "invalid --record value '" + std::string(v) + "' (expected a number of frames)";
                return result;
            }
        } else if (arg == "--late") {
            o.late = true;
        } else if (arg == "--benchmark") {
            if (!value(v)) return result;
            o.benchmark_path = v;
        } else if (arg == "--pace") {
            if (!value(v)) return result;
            if (!parse_uint(v, o.pace_frames) || o.pace_frames < 10 || o.pace_frames > 100000) {
                result.error = "invalid --pace value '" + std::string(v) + "' (expected a number of frames >= 10)";
                return result;
            }
        } else if (arg == "--trace") {
            if (!value(v)) return result;
            o.trace_path = v;
        } else if (arg == "--present") {
            if (!value(v)) return result;
            if (v != "fifo" && v != "mailbox" && v != "immediate") {
                result.error = "invalid --present value '" + std::string(v) + "' (expected fifo, mailbox or immediate)";
                return result;
            }
            o.present = v;
        } else if (arg == "--scene") {
            if (!value(v)) return result;
            o.scene = v;
        } else if (arg == "--ui") {
            o.ui = true;
        } else if (arg == "--assets") {
            if (!value(v)) return result;
            o.assets = v;
        } else if (arg == "--model") {
            if (!value(v)) return result;
            o.model = v;
        } else if (arg == "--environment") {
            if (!value(v)) return result;
            o.environment = v;
        } else if (arg == "--set") {
            if (!value(v)) return result;
            const size_t equals = v.find('=');
            Setting setting;
            const size_t at = std::min(v.find('@'), v.size());
            if (equals == 0 || equals >= at || !parse_float(v.substr(equals + 1, at - equals - 1), setting.value) ||
                (at < v.size() && (!parse_uint(v.substr(at + 1), setting.frame) || setting.frame < 1))) {
                result.error = "invalid --set value '" + std::string(v) + "' (expected name=number or name=number@frame)";
                return result;
            }
            setting.name = v.substr(0, equals);
            o.settings.push_back(setting);
        } else if (arg == "--camera") {
            if (!value(v)) return result;
            CameraPose pose;
            if (!parse_camera_pose(v, pose)) {
                result.error = "invalid --camera value '" + std::string(v) +
                               "' (expected x,y,z,yaw,pitch with pitch from -90 to 90, e.g. 0,1.5,4,0,-12)";
                return result;
            }
            o.camera = v;
        } else if (arg == "--path") {
            if (!value(v)) return result;
            CameraPath path;
            if (!parse_camera_path(v, path)) {
                result.error = "invalid --path value '" + std::string(v) +
                               "' (expected move:x,y,z or turn:degrees or orbit:degrees[,distance], each per frame, "
                               "or cut:frame,x,y,z,yaw,pitch, or walk:right,forward[,degrees] or run: with keys from -1 to 1)";
                return result;
            }
            o.path = v;
        } else if (arg == "--flight") {
            if (!value(v)) return result;
            o.flight = v;
        } else if (arg == "--walk") {
            if (!value(v)) return result;
            o.walk = v;
        } else if (arg == "--on-foot") {
            o.on_foot = true;
        } else if (arg == "--gpu") {
            if (!value(v)) return result;
            o.gpu = v;
        } else if (arg == "--inject-error") {
            if (!value(v)) return result;
            if (v != "validation" && v != "sync" && v != "many" && v != "memory" && v != "resize") {
                result.error = "invalid --inject-error value '" + std::string(v) + "' (expected validation, sync, many, memory or resize)";
                return result;
            }
            o.inject_error = v;
        } else if (arg == "--frames") {
            if (!value(v)) return result;
            frames_given = true;
            if (!parse_uint(v, o.frames) || o.frames < 1 || o.frames > kMaxFrames) {
                result.error = "invalid --frames value '" + std::string(v) + "' (expected a number >= 1)";
                return result;
            }
        } else if (arg == "--size") {
            if (!value(v)) return result;
            if (!parse_size(v, o.width, o.height)) {
                result.error = "invalid --size value '" + std::string(v) + "' (expected <width>x<height>, e.g. 1280x720)";
                return result;
            }
        } else {
            result.error = "unknown argument '" + std::string(arg) + "'";
            return result;
        }
    }

    if (!o.benchmark_path.empty() && !frames_given) o.frames = 300;
    if (int(!o.screenshot_path.empty()) + int(!o.benchmark_path.empty()) + int(o.selftest) +
            int(o.pace_frames > 0) > 1) {
        result.error = "--screenshot, --benchmark, --pace and --selftest cannot be combined";
    } else if (!o.path.empty() && o.screenshot_path.empty() && o.benchmark_path.empty()) {
        result.error = "--path needs --screenshot or --benchmark";
    } else if (!o.flight.empty() && (!o.path.empty() || o.selftest || o.pace_frames > 0)) {
        result.error = "--flight cannot be combined with --path, --selftest or --pace";
    } else if (!o.walk.empty() && (!o.flight.empty() || !o.path.empty() || o.selftest || o.pace_frames > 0)) {
        result.error = "--walk cannot be combined with --flight, --path, --selftest or --pace";
    } else if (o.record > 0 && o.screenshot_path.empty()) {
        result.error = "--record needs --screenshot";
    } else if (o.late && o.screenshot_path.empty()) {
        result.error = "--late needs --screenshot";
    } else if (o.late && (o.record > 0 || o.ui || !o.inject_error.empty() ||
                          std::any_of(o.settings.begin(), o.settings.end(), [](const Setting& s) { return s.frame > 0; }))) {
        // These wait for the GPU, or destroy what a frame that is not sent yet still uses.
        result.error = "--late cannot be combined with --record, --ui, --inject-error or settings that change on the way";
    }
    return result;
}

const char* usage_text()
{
    return "Usage: vkplay [options]\n"
           "\n"
           "  --pace <n>           open a window, turn the camera for n frames, report how evenly\n"
           "                       they reached the screen, exit\n"
           "  --trace <file>       write what mouse and keys delivered in each frame, and where the camera\n"
           "                       was, as CSV; without a window for whoever goes on foot\n"
           "  --present <mode>     fifo, mailbox or immediate: how frames wait for the display\n"
           "  --scene <name>       which scene to show (default: the first one listed below)\n"
           "  --model <file>       show this glTF file (.gltf or .glb); implies --scene model\n"
           "  --environment <file> photograph of the surroundings (.hdr, 2:1) that lights the scene in\n"
           "                       the path tracer (--set renderer=1); without it, a computed sky\n"
           "  --set <name>=<value> change a scene's setting; may be repeated. Scene model: exposure,\n"
           "                       auto_exposure (0/1), bloom (share of light a lens scatters, 0.05),\n"
           "                       tonemapper (0-3), view (0-8), culling, depth_first (0/1), sun_azimuth,\n"
           "                       sun_elevation, sun_strength, sun_size, shadow_rays, night (0/1) with\n"
           "                       clouds (0-1), city, city_azimuth, stars and moon; fog (share of\n"
           "                       light lost per metre, 0.02) with fog_height, fog_forward and fog_lamps\n"
           "                       (0: lamps do not light it, else points looked at); steam (times\n"
           "                       that of steam.txt beside the model; 0: none); particles (0/1:\n"
           "                       fire and sparks of particles.txt beside the model); waves\n"
           "                       (0/1: of the pool of water.txt beside the model); rain (0-1)\n"
           "                       with rings on puddles (0/1) and wet surfaces (wet, 0-1);\n"
           "                       upscaler (0 none, 1 our own anti-aliasing, 2 DLSS), scale\n"
           "                       (0.25-1: size of the picture before upscaling), mip_bias; how\n"
           "                       it is loaded:\n"
           "                       compress_textures (0/1), impatient (1: show new textures before they\n"
           "                       are compressed), animation (its number in the file, from 0);\n"
           "                       what moves: time (holds the clock, in seconds), animate (speed, 0\n"
           "                       stops it), refits (between two builds of what bends), bend_unseen\n"
           "                       (1: bend also whoever nobody can see), glances (1: people look\n"
           "                       at the camera when it comes close); renderer=1, the\n"
           "                       path tracer: samples, bounces, seed, samples_per_frame, clamp, and\n"
           "                       fast (0 the reference, 1 a faster way to the same light; in a\n"
           "                       window 1, else 0) or parts of it: fast_bands, fast_triangles,\n"
           "                       fast_cones, fast_roulette, fast_micromaps, fast_groups (0/1)\n"
           "  --size <w>x<h>       window / image size (default 1280x720)\n"
           "  --screenshot <file>  render without a window, write a PNG, exit\n"
           "                       (<file>.pfm: the light itself, in linear floating point;\n"
           "                       <file>.ppm: without compression, quick to write, for films)\n"
           "  --record <n>         a picture of each of the last n frames of a screenshot run:\n"
           "                       shot.png becomes shot_0057.png and so on (frames count from 0)\n"
           "  --late               a test: each frame of a screenshot run is sent to the GPU only when\n"
           "                       the next one is recorded; the picture must stay the same\n"
           "  --frames <n>         frames rendered before the screenshot (default 3) or\n"
           "                       measured by the benchmark (default 300)\n"
           "  --benchmark <file>   render without a window as fast as possible, report the GPU\n"
           "                       time of each pass, write it as JSON, exit\n"
           "  --camera <x,y,z,yaw,pitch>\n"
           "                       start the camera here instead of the scene's own pose: position\n"
           "                       in metres, angles in degrees (yaw turns left, pitch looks up)\n"
           "  --flight <file>      fly the camera along the places in this file, one per line: seconds\n"
           "                       x y z yaw pitch. In a window it repeats until a key or the right\n"
           "                       mouse button takes over; F2 starts it again\n"
           "  --walk <file>        the same file, but somebody walks there on foot: along walls and up\n"
           "                       kerbs, at the height of his eyes, whatever height the file says\n"
           "  --on-foot            in a window: walk instead of flying, also after a flight. F switches\n"
           "  --path <rule>        move the camera by the same amount in every frame of a screenshot\n"
           "                       or benchmark: move:x,y,z (metres), turn:degrees,\n"
           "                       orbit:degrees[,distance] around a point that far ahead (default 5);\n"
           "                       or cut:frame,x,y,z,yaw,pitch: jump there in that frame;\n"
           "                       or walk:right,forward[,degrees], run:...: on foot, with these keys\n"
           "                       held (-1 to 1), turning by so many degrees per frame\n"
           "  --ui                 draw the UI panel in screenshot mode too\n"
           "  --assets <dir>       folder with textures and models (default: 'assets' beside the\n"
           "                       executable, then the one in the source tree)\n"
           "  --selftest           resize, minimise, restore and close on a script, then exit\n"
           "  --gpu <index|name>   pick a GPU by index or by part of its name\n"
           "  --list-gpus          list the GPUs and which one would be used, then exit\n"
           "  --validate           enable the Vulkan validation layers (always on in Debug builds)\n"
           "  --validate-shaders   the same, and look for missing barriers between what shaders\n"
           "                       write and what others read of it\n"
           "  --shader-stats       log what the driver tells about each compute shader: registers, size\n"
           "  --inject-error <validation|sync|many|memory|resize>\n"
           "                       testing: commit a deliberate Vulkan usage error, once or many\n"
           "                       times, to prove that the validation layers catch it (expect exit\n"
           "                       code 3); or run out of GPU memory in frames 3 to 5 (exit code 1);\n"
           "                       or resize the window while it says what it is waiting for\n"
           "  --help               show this text\n"
           "\n"
           "Keys in a window: hold the right mouse button to look; W A S D move, Shift is faster, Esc\n"
           "closes, F1 hides the panel. F switches between flying and walking. Flying: E and Q go up\n"
           "and down, the mouse wheel changes the speed. On foot: Space jumps, C kneels.\n"
           "\n"
           "Exit codes: 0 ok, 1 runtime failure, 2 bad command line, 3 validation errors.\n";
}
