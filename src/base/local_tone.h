// Tone by area. A screen shows a range of a few hundred to one, an evening more. One exposure and one curve for the whole
// picture leave a choice between a sky of paper and a black meadow. So areas come closer to each other in brightness, while what is
// inside them, the shape of a cloud and the blades of grass, keeps its contrast. shaders/local_tone.slang.
//
// Works on the finished light at a quarter of its width and height, before the curve, and hands the tone-map pass a line for every
// block of pixels (LensLight in base/tonemap.h). How bright a picture is as a whole is not decided here but by the
// exposure alone: this takes the brightness which the automatic exposure has measured and got used to (base/auto_exposure.h).
// Nor how strongly it acts: that follows from the light outside (local_tone_share), or from whoever sets it.
#pragma once

#include "base/gpu.h"
#include "base/gpu_timers.h"
#include "base/image.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

constexpr float kMostLocalTone = 0.65f;   // beyond 0.69 what is a little brighter could come out darker, see `remap` in local_tone.slang
constexpr uint32_t kMaxToneLevels = 10;

struct LocalToneSettings {
    float strength = 0.0f;                // of the difference in brightness between areas, taken away; 0: none, and no passes
    uint32_t mistake = 0;                 // for tests, see local_tone.slang
};
// Within its limits, whatever it was.
float local_tone_checked(float strength);

// How much of the strength a scene wants while the sun is this high, in degrees: all of it from a low sun to a dusk, two fifths by day, none by night.
float local_tone_share(float sun_height);
// If all one has is a photograph of the surroundings: the height of a sun that would fit. brightness: log2 of its mean light.
float sun_height_for(float brightness);

// What it has to know about the picture.
struct LocalToneLight {
    const GpuImage* glow = nullptr;       // as in LensLight, and readable by compute shaders
    float glow_share = 0.0f;
    bool glow_added = false;
    float stops = 0.0f;                   // the exposure somebody has set,
    bool automatic = false;               // and whether that of the eye comes on top
    bool white = false;                   // there is a white balance: the eye's as well
    VkDeviceAddress eye = 0;              // auto_exposure_draw's memory: ExposureEye
};

// ---- The plan: what is done, without a GPU ----
// Must match Push in shaders/local_tone.slang.
struct LocalTonePush {
    VkDeviceAddress eye;
    glm::vec2 from_size, glow_size;
    glm::uvec2 to_size;
    float stops, strength, glow_share;
    uint32_t options;
    uint32_t mistake;
    uint32_t unused;
};
enum class ToneStep : uint32_t { Measure, Shrink, Grow, Fit };
struct LocalTonePass {
    ToneStep step = ToneStep::Measure;
    uint32_t level = 0;                   // Shrink: from this one to the next. Grow: to this one
    LocalTonePush push = {};              // but for the addresses
};
// Of level 0, a quarter of the picture's width and height, and of the others, each half of the one before.
std::vector<VkExtent2D> local_tone_sizes(VkExtent2D output);
std::vector<LocalTonePass> local_tone_passes(VkExtent2D output, const LocalToneSettings& settings, const LocalToneLight& light, VkExtent2D glow = {1, 1});

// ---- On the GPU ----
struct LocalTone {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipelines[4] = {};         // by ToneStep
    VkSampler sampler = VK_NULL_HANDLE;
    VkExtent2D output = {};
    // All in layout GENERAL after the first frame.
    struct Level {
        GpuImage a, b;                    // the seven pictures and the brightness itself; not at level 0
        GpuImage done;                    // the answer; not at level 0 and not at the last one
    };
    std::vector<Level> levels;
    GpuImage brightness;                  // level 0
    GpuImage answer;                      // there: brightness, stops to add
    GpuImage lines;                       // and what the tone mapping reads
    bool fresh = true;                    // nothing was ever written
};

bool local_tone_create(Gpu& gpu, LocalTone& out);
// The GPU must be idle. A size of 0 frees the images.
bool local_tone_resize(Gpu& gpu, VkExtent2D output, LocalTone& tone);
void local_tone_destroy(Gpu& gpu, LocalTone& tone);

// Records the passes. `hdr`: output size, SHADER_READ_ONLY_OPTIMAL and readable by compute shaders. Returns the lines, layout
// GENERAL, readable by fragment shaders.
const GpuImage& local_tone_draw(LocalTone& tone, VkCommandBuffer cmd, const GpuImage& hdr, const LocalToneSettings& settings, const LocalToneLight& light);
