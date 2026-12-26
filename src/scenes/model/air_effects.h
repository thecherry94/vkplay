// What is in the air, and what falls out of it: fog, steam, rain with all that it does, fire and sparks. Each is a module of src/base; here
// stands which of them a scene has, when they are to be seen, and what one of them needs to know of another.
#pragma once

#include "scenes/model/this_frame.h"

#include "base/drips.h"
#include "base/fog.h"
#include "base/pane_drops.h"
#include "base/particles.h"
#include "base/rain.h"
#include "base/rain_map.h"
#include "base/steam.h"

#include <filesystem>
#include <span>
#include <vector>

struct ModelSettings;
struct Weather;

struct AirEffects {
    Fog fog;                                // its images exist while it is used
    Steam steam;
    std::vector<Plume> plumes;              // from steam.txt beside the model
    Particles particles;                    // fire and sparks, from particles.txt beside it
    std::vector<Flicker> flickers;          // and materials whose light goes with them
    uint32_t flame_lamps = 0;               // so many of the lamps are flames
    glm::vec4 switched_lamp = {};           // see FogSettings
    RainMap rain_map;                       // where it can fall; on the GPU once it has rained
    RainPass rain;
    bool no_memory_for_rain = false;
    std::vector<Drip> drips;                // everywhere in the scene
    std::vector<RainedPane> rained_panes;   // where rain reaches glass; handed on when it first rains
    PaneDrops pane_drops;
};
// Shaders, and what the text files beside the model ask for. textures: the layout of the table of all textures.
bool air_create(Gpu& gpu, VkDescriptorSetLayout textures, const std::filesystem::path& model, AirEffects& out);
// Where rain can fall, once that is known: plumes find out where the wind gets to them, and drops which panes they reach.
void air_take(AirEffects& air, Weather weather, std::span<const PaneShape> panes, std::span<const GpuInstance> moving, uint32_t mistake);
void air_destroy(Gpu& gpu, AirEffects& air);
// For a new size of the picture, with an idle GPU.
void air_forget_size(Gpu& gpu, AirEffects& air);

bool can_rain(const AirEffects& air);
bool rains(const AirEffects& air, const ModelSettings& settings);
bool steams(const AirEffects& air, const ModelSettings& settings);
bool burns(const AirEffects& air, const ModelSettings& settings);
float wetness(const AirEffects& air, const ModelSettings& settings);
// For whoever asks a surface; with nothing in it unless it rains or has rained. rings_after: those on puddles are drawn later.
RainData rain_on_surfaces(const AirEffects& air, const ModelSettings& settings, double clock, bool rings_after);

// Before a frame in which it may rain: what is made only then. Where there is no memory for it, there is no rain.
void rain_prepare(Gpu& gpu, AirEffects& air, ModelSettings& settings, VkDescriptorSetLayout textures, bool only_the_map = false);
void rain_on_panes(Gpu& gpu, AirEffects& air, ModelSettings& settings, VkDescriptorSetLayout textures);     // of that, the drops on window panes

// Fire and signs with a loose contact shine as they do at this moment. Before anybody reads a lamp or a material.
// Returns whether the light is another one than a frame ago.
bool flicker(AirEffects& air, const ModelSettings& settings, double clock, VkCommandBuffer cmd, const GpuBuffer& materials, const GpuBuffer& lamps);

// The light in steam, rain and fog, and the sparks. All of it is found with rays, in images and
// buffers of their own: none has to wait for another, nor for whatever lights the surfaces.
void air_trace(Gpu& gpu, AirEffects& air, const ThisFrame& now, const GBuffer& gbuffer, const GpuImage& hdr, const ModelSettings& settings, bool small_groups);
// Fog and steam, into the picture at render size, so that an upscaler smooths them too.
void air_add_fog(AirEffects& air, const ThisFrame& now, const GBuffer& gbuffer, const GpuImage& hdr);
// Fire and rain, over the finished picture at its full size (SHADER_READ_ONLY_OPTIMAL, before and after): no filter and no memory sees them,
// so they cannot make anything restless. moving: the instances that can move, window panes among them.
void air_lay_over(Gpu& gpu, AirEffects& air, const ThisFrame& now, const GBuffer& gbuffer, const GpuImage& picture, ModelSettings& settings,
                  std::span<const GpuInstance> moving);
