// Bloom: a lens sends a small share of all light somewhere else, most of it
// close by. One sees it around lamps at night. No threshold and nothing
// added: the light around a lamp is missing in the lamp. shaders/bloom.slang.
//
// The glow is calculated at half the output size and below; the tone-map pass
// mixes it into the picture (LensLight in base/tonemap.h).
#pragma once

#include "base/gpu.h"
#include "base/gpu_timers.h"
#include "base/image.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

// Three floating-point numbers in 32 bits, a small lossy one for each colour.
constexpr VkFormat kBloomFormat = VK_FORMAT_B10G11R11_UFLOAT_PACK32;
constexpr uint32_t kMaxBloomLevels = 8;

struct BloomSettings {
    float share = 0.0f;         // of all light, that is scattered; 0: no bloom. A clean lens: 0.02 to 0.05
    // How much of what is scattered goes on to the next blurrier image: 0
    // glows close by only, 1 everywhere alike. 0.8 falls about with distance^-2.2.
    float width = 0.8f;
    bool small_format = true;   // of the images; false only where a test keeps all digits
    uint32_t mistake = 0;       // for tests, see bloom.slang
};
// Every number within its limits, whatever it was.
BloomSettings bloom_settings_checked(BloomSettings settings);

// Deliberate mistake: the share is added instead of moved.
constexpr uint32_t kBreakBloomAdds = 110;

// ---- The plan: what is done, without a GPU ----
// Must match Push in shaders/bloom.slang.
struct BloomPush {
    glm::vec2 from_end, from_size;
    glm::uvec2 to_size;
    float blurrier;
    uint32_t small_format;
    uint32_t mistake;
    uint32_t unused;
};
struct BloomPass {
    bool up = false;             // cs_bloom_up, otherwise cs_bloom_down
    uint32_t from = 0, to = 0;   // 0: the picture; n: image n of the chain, half as large as n - 1
    BloomPush push = {};
};
std::vector<VkExtent2D> bloom_sizes(VkExtent2D output);   // of images 1, 2, ...
std::vector<BloomPass> bloom_passes(VkExtent2D output, const BloomSettings& settings);

// ---- On the GPU ----
struct Bloom {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline down = VK_NULL_HANDLE, up = VK_NULL_HANDLE;
    VkSampler sampler = VK_NULL_HANDLE;
    VkExtent2D output = {};
    std::vector<GpuImage> levels;   // layout GENERAL after the first frame
    bool fresh = true;              // nothing was ever written
};

bool bloom_create(Gpu& gpu, Bloom& out);
// The GPU must be idle. A size of 0 frees the images.
bool bloom_resize(Gpu& gpu, VkExtent2D output, Bloom& bloom);
void bloom_destroy(Gpu& gpu, Bloom& bloom);

// Records the passes. `hdr`: output size, SHADER_READ_ONLY_OPTIMAL and
// readable by compute shaders. Returns the glow, half the output size, layout
// GENERAL, readable by fragment shaders. It holds as much light per area as
// the picture itself.
const GpuImage& bloom_draw(Bloom& bloom, VkCommandBuffer cmd, const GpuImage& hdr, const BloomSettings& settings, GpuTimers* timers);
