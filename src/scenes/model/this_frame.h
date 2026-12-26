// A frame of the model scene: what kind of picture it is, and everything about it that is found out once, before anything is drawn. Whoever draws
// a part of it gets this and changes nothing in it.
#pragma once

#include "base/gbuffer.h"     // ViewRays
#include "base/path_scene.h"
#include "base/rain.h"        // MirrorDistance
#include "base/realtime_paths.h"
#include "base/scene.h"

#include <cstdint>

enum class Picture {
    Drawn,          // the G-buffer, lit by sun and sky; also every view of its parts
    Reference,      // the path tracer: a sum that gets better for as long as nothing changes
    FreshPaths,     // the path tracer: in every frame a noisy picture of its own, for Ray Reconstruction
    RealTime,       // the G-buffer, lit by noisy paths and a filter
    ExactSum,       // the same paths, but the mean of all frames, without a filter: for tests
};
constexpr bool lit_by_paths(Picture p) { return p == Picture::RealTime || p == Picture::ExactSum; }       // from the G-buffer on
constexpr bool has_gbuffer(Picture p) { return p != Picture::Reference; }
// Light is traced through panes, and then they do not belong into the G-buffer. Where it is not, they are plates.
constexpr bool sees_through_panes(Picture p) { return p != Picture::Drawn; }

// Who reads the finished light: exposure and bloom, then tone mapping.
constexpr VkPipelineStageFlags2 kLightReaders = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;

struct ThisFrame {
    const SceneFrame& output;       // as it was asked for
    SceneFrame frame;               // the same for all passes before the upscaler: smaller, and shifted by a fraction of a pixel
    Picture picture = Picture::Drawn;
    uint32_t number = 0;            // frames since the camera jumped; 0: nothing from earlier frames may show
    double clock = 0.0;             // seconds, of all that moves
    uint32_t mistake = 0;           // --set break
    ViewRays view = {}, whole = {}; // of `frame` and of `output`
    PathLight light;
    PathScene scene;                // all that rays meet, where it is in this frame
    RealtimeSettings realtime;      // for pictures lit by paths from the G-buffer on: what fits into a frame of this size
    MirrorDistance mirrors;         // how far away mirrored things are, if anybody will know
    // How bright the picture will be shown, in stops: what somebody has chosen, and what the hour asks for, as far as no
    // measured exposure does that; and with the measured one, which is that of a few frames ago.
    float exposure = 0.0f, stops = 0.0f;
    float steam = 1.0f;             // times that of steam.txt: how much the air of this hour takes up
    bool sun_shines = false;        // or the moon
    bool air_shows = false;         // fog, steam, fire and rain; the views of parts show surfaces, and the exact sum knows no fog
    bool rings_after = false;       // rings on puddles are drawn over the finished picture
    bool shadows_apart = false;     // those of moving things, see moving_shadows.h
};
