// Command line -> Options. Pure: no I/O, no Vulkan.
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

// --set name=value
struct Setting {
    std::string name;
    float value = 0.0f;
    uint32_t frame = 0;     // from this frame on; 0: before the scene is made
};

struct Options {
    uint32_t width = 1280, height = 720;
    uint32_t frames = 3;            // rendered before a screenshot, or measured by a benchmark (then 300)
    std::string screenshot_path;    // empty = not screenshot mode
    uint32_t record = 0;            // --record: a numbered picture of each of the last n frames
    bool late = false;              // --late: a test, see headless_run
    std::string benchmark_path;     // JSON file; empty = not benchmark mode
    uint32_t pace_frames = 0;       // --pace: frames to time in a real window with a moving camera; 0 = no
    std::string trace_path;         // --trace: CSV of what the controls delivered in each frame
    std::string present;            // fifo, mailbox or immediate; empty = our choice
    bool fullscreen = false;        // --fullscreen: the window begins as large as its screen (F11)
    std::string gpu;                // empty = auto; all digits = index; else case-insensitive substring
    std::string scene;              // empty = the default scene; main() resolves the name
    std::string camera;             // "x,y,z,yaw,pitch", already checked; empty = the scene's own start pose
    std::string path;               // --path: how the camera moves in a screenshot or benchmark, already checked
    std::string flight;             // --flight: file with the camera's places and times (camera_path.h)
    std::string walk;               // --walk: such a file, but somebody walks there (walker.h)
    bool on_foot = false;           // --on-foot: whoever takes the controls walks instead of flying
    std::string model;              // glTF file for the model scene; a path, or one inside the assets folder
    std::string environment;        // .hdr photograph for the path tracer's surroundings
    std::string lamps;              // a script of lamps that come and go (lamp_script.h); empty = none
    std::vector<Setting> settings;  // for the scene, in order
    std::string things;             // a script of things that come and go; empty = none
    std::string textures;           // folder of the compressed textures (base/texture_cache.h); empty = build/texture-cache
    std::string assets;             // assets folder; empty = look beside the executable, then in the source tree
    bool ui = false;                // draw the UI panel in screenshot mode too
    bool validate = false;
    bool validate_shaders = false;      // and what shaders read and write; implies validate
    bool shader_stats = false;      // log what the driver tells about each compute shader (shader_stats.h)
    bool selftest = false;
    bool list_gpus = false;
    bool help = false;
    std::string inject_error;       // testing: which offence or fault to commit on purpose (usage_text)
};

struct ParseResult {
    Options options;
    std::string error;   // empty = ok
};

// args: the command line without argv[0].
ParseResult parse_options(std::span<const char* const> args);
const char* usage_text();
