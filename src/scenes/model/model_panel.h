// The model scene's part of the panel: a slider, a switch or a choice for every setting that is of use at the moment. In which order they
// stand, and when, is written here by hand. How far a slider goes stands in the table of settings (model_settings.h).
#pragma once

#include "base/fast_paths.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

struct ModelSettings;

// What the panel shows but cannot change, and what decides which settings are of use.
struct PanelFacts {
    uint32_t width = 0, height = 0;     // what is rendered, before an upscaler
    std::string too_large;              // what is left out because the picture is so large; empty: nothing
    bool no_dlss = false, no_reconstruction = false;     // asked for, and not to be had
    size_t objects = 0;
    uint32_t drawn = 0;                 // of them, in the last frame
    bool much_to_draw = false;          // more triangles than kMostTrianglesDrawn

    bool moves = false;                 // something in the scene does by itself
    bool travels = false;               // and leaves its place
    bool faces = false;                 // there are people who can look at somebody
    bool people = false;                // and people who can go round somebody
    float clock = 0, clip = 0;          // seconds: now, and how long the longest movement takes

    bool lamps = false, lamp_regions = false;
    uint32_t samples = 0;               // of the reference, in every pixel
    uint64_t dropped = 0;
    bool fast_by_itself = false;        // if nobody has said anything
    FastBuilt fast_built;
    bool micromaps = false;

    bool photograph = false;            // is the surroundings: neither hour nor night
    bool night = false;                 // the surroundings are one
    float sun_height = 0;               // degrees, with a time of day
    float hour_stops = 0, eye_stops = 0;     // the exposure that the hour asks for, and that of the automatic one
    float areas_now = 0;                // how much of the difference between areas is taken away in this light

    bool old = false;                   // some things look used
    bool can_rain = false, steam = false, fire = false, gusts = false, pool = false;    // there is something for it in this scene
};

// Returns the moment to which somebody has moved the clock.
std::optional<double> model_panel(ModelSettings& settings, const PanelFacts& facts);
