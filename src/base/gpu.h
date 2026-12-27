// The Vulkan instance, the chosen physical device, the logical device with
// its single queue, and the memory allocator. Created once at startup.
#pragma once

#include <volk.h>

#include <vk_mem_alloc.h>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

class PipelineBatch;

// While the GPU draws one frame, the next one is recorded. What the GPU reads of a frame, such as its uniform data, must exist so many times.
constexpr uint32_t kFramesInFlight = 2;

struct Gpu {
    VkInstance instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT messenger = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    uint32_t queue_family = 0;
    VkQueue queue = VK_NULL_HANDLE;   // one queue for graphics and present
    uint32_t beside_family = UINT32_MAX;
    uint32_t families[2] = {};        // both, for what they share
    VkQueue beside = VK_NULL_HANDLE;  // computes and copies while the other one draws (beside.h); null if the card has no such queue
    VmaAllocator allocator = VK_NULL_HANDLE;
    std::string name;
    bool present_wait = false;        // can tell when a picture has reached the screen
    bool bc_textures = false;         // can read block-compressed textures (BC1 to BC7; every desktop GPU)
    bool dlss_extensions = false;     // everything DLSS asked for is enabled (GpuDesc::dlss)
    bool dlss_rr_extensions = false;  // the same for its Ray Reconstruction
    bool micromaps = false;           // opacity micromaps: holes decided without a shader
    bool rays_before_ada = false;     // an NVIDIA card with ray tracing hardware older than Ada's, see fast_worth_it
    bool quads_share = false;         // the four pixels that are drawn together can read each other's results
    bool shader_stats = false;        // compute_pipeline_create asks what became of each shader (shader_stats.h)
    bool memory_budget = false;       // the driver tells how much memory is taken, and how much this program may take
    PipelineBatch* pipelines = nullptr;     // if there is one, it makes all pipelines (pipeline_batch.h)
    // How long gpu_run_commands waits before it ends the program; 0 = for
    // ever. For tests: see there.
    uint32_t wait_limit_seconds = 0;
    bool out_of_memory = false;       // testing: no buffer or image can be made
};

struct GpuDesc {
    bool validate = false;            // enable the validation layers if present
    bool validate_required = false;   // fail instead of warn when they are missing
    bool validate_shaders = false;    // synchronisation validation also looks at what shaders read and write
    bool present = true;              // false = never shows anything: no window system needed
    std::string selector;             // empty = auto; all digits = index; else part of the name
    bool shader_stats = false;        // log what the driver tells about each compute shader, if it does
    bool dlss = false;                // enable what DLSS needs, where offered; never a reason to fail
};

// With desc.present, glfwInit() must have been called. Logs every GPU and the one selected.
// On failure logs the reason, cleans up and returns false.
bool gpu_create(const GpuDesc& desc, Gpu& out);
void gpu_destroy(Gpu& gpu);

// The card's own memory, in bytes: what this program has taken, and how much the driver thinks it may take while others need some, too. Without
// Gpu::memory_budget only what our allocator knows of, which leaves out NVIDIA's network. Cheap enough for every frame.
struct GpuMemory {
    uint64_t taken = 0, allowed = 0;
    uint64_t size = 0;                // all that the card has: the same at every start, whoever else is running
    uint64_t blocks = 0, used = 0;    // what our allocator holds, and how much of it is handed out: a block only goes back when nothing is in it
};
GpuMemory gpu_memory(const Gpu& gpu);

// Records commands with `record`, submits them and blocks until the GPU has
// finished them. For setup and read-back, not for per-frame work. Commands
// that validation objects to while they are recorded are not submitted.
bool gpu_run_commands(Gpu& gpu, const std::function<void(VkCommandBuffer)>& record);

// Testing the safety net itself (--inject-error). "validation" reports a
// fake validation error through the debug messenger; "sync" records two
// unsynchronised writes to one buffer, which only synchronisation validation
// notices; "many" does that 20 times. Each must end the run with exit code 3.
void gpu_inject_error(Gpu& gpu, std::string_view kind);

// Number of validation-layer errors reported so far in this process.
uint32_t validation_error_count();

// Whether a message is about NVIDIA's library alone: it accuses the library
// of not waiting for itself, on images that the library made. We can neither
// cause nor repair that, so it is logged but not counted as an error. As soon
// as one image of ours is involved, it counts.
bool validation_is_vendors_own(std::string_view origin, std::string_view id, std::string_view text);

// Whether a message says no more than that two dispatches write the same image or buffer without a
// barrier between them. The layer cannot know which pixels each of them writes. Ours write different
// ones, and do not wait for each other on purpose. Only asked for with validate_shaders.
bool validation_is_side_by_side(std::string_view id, std::string_view text);

// While one of these exists, validation messages from this thread also name
// `what`: for libraries that make Vulkan calls of their own on our device.
// Their errors count like ours, with the one exception above.
class ValidationOrigin {
public:
    explicit ValidationOrigin(const char* what);
    ~ValidationOrigin();
    ValidationOrigin(const ValidationOrigin&) = delete;
    ValidationOrigin& operator=(const ValidationOrigin&) = delete;

private:
    const char* before_;
};
