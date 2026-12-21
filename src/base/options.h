// Command line -> Options. Pure: no I/O, no Vulkan.
#pragma once

#include <cstdint>
#include <span>
#include <string>

struct Options {
    uint32_t width = 1280, height = 720;
    uint32_t frames = 3;            // frames rendered before a screenshot is taken
    std::string screenshot_path;    // empty = not screenshot mode
    std::string gpu;                // empty = auto; all digits = index; else case-insensitive substring
    std::string scene;              // empty = the default scene; main() resolves the name
    std::string camera;             // "x,y,z,yaw,pitch", already checked; empty = the scene's own start pose
    std::string assets;             // assets folder; empty = look beside the executable, then in the source tree
    bool ui = false;                // draw the UI panel in screenshot mode too
    bool validate = false;
    bool selftest = false;
    bool list_gpus = false;
    bool help = false;
    std::string inject_error;       // testing: "validation" or "sync" commits that offence on purpose
};

struct ParseResult {
    Options options;
    std::string error;   // empty = ok
};

// args: the command line without argv[0].
ParseResult parse_options(std::span<const char* const> args);
const char* usage_text();
