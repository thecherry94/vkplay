// Two frames are in flight at a time: while the GPU draws one, the CPU already
// writes the next. What may go wrong then goes wrong only now and then on a
// GPU, so this looks at the commands instead. No GPU is needed: every Vulkan
// function called here is made up, and writes down what it is asked to do.
#include "base/day_sky.h"
#include "base/headless.h"
#include "base/moving.h"
#include "base/skinning.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <random>
#include <set>
#include <span>
#include <string>
#include <type_traits>
#include <vector>

namespace {

int g_failures = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            ++g_failures;                                               \
        }                                                               \
    } while (0)

template <typename Handle>
Handle handle(uint64_t number) { return reinterpret_cast<Handle>(number); }
uint64_t g_handles = 0;                    // the last one given out

// ---- In which order frames are recorded and sent --------------------------------

std::string g_order;                       // "r0" recorded, "s0" sent, "!" waits for what never comes
std::set<VkFence> g_signalled;
std::vector<VkCommandBuffer> g_recorded;   // by frame

void fake_queue()
{
    vkCreateCommandPool = [](VkDevice, const VkCommandPoolCreateInfo*, const VkAllocationCallbacks*, VkCommandPool* out) {
        *out = handle<VkCommandPool>(++g_handles);
        return VK_SUCCESS;
    };
    vkCreateFence = [](VkDevice, const VkFenceCreateInfo* info, const VkAllocationCallbacks*, VkFence* out) {
        *out = handle<VkFence>(++g_handles);
        if (info->flags & VK_FENCE_CREATE_SIGNALED_BIT) g_signalled.insert(*out);
        return VK_SUCCESS;
    };
    vkAllocateCommandBuffers = [](VkDevice, const VkCommandBufferAllocateInfo*, VkCommandBuffer* out) {
        *out = handle<VkCommandBuffer>(++g_handles);
        return VK_SUCCESS;
    };
    vkWaitForFences = [](VkDevice, uint32_t, const VkFence* fence, VkBool32, uint64_t) {
        if (g_signalled.contains(*fence)) return VK_SUCCESS;
        g_order += "! ";
        return VK_TIMEOUT;
    };
    vkResetFences = [](VkDevice, uint32_t, const VkFence* fence) {
        g_signalled.erase(*fence);
        return VK_SUCCESS;
    };
    vkResetCommandPool = [](VkDevice, VkCommandPool, VkCommandPoolResetFlags) { return VK_SUCCESS; };
    vkBeginCommandBuffer = [](VkCommandBuffer, const VkCommandBufferBeginInfo*) { return VK_SUCCESS; };
    vkEndCommandBuffer = [](VkCommandBuffer) { return VK_SUCCESS; };
    vkQueueSubmit2 = [](VkQueue, uint32_t, const VkSubmitInfo2* submit, VkFence fence) {
        // The buffers take turns: it is the last frame recorded into this one.
        size_t frame = g_recorded.size();
        while (frame-- > 0 && g_recorded[frame] != submit->pCommandBufferInfos->commandBuffer) {}
        g_order += "s" + std::to_string(frame) + " ";
        g_signalled.insert(fence);
        return VK_SUCCESS;
    };
    vkDeviceWaitIdle = [](VkDevice) { return VK_SUCCESS; };
    vkDestroyFence = [](VkDevice, VkFence, const VkAllocationCallbacks*) {};
    vkDestroyCommandPool = [](VkDevice, VkCommandPool, const VkAllocationCallbacks*) {};
}

std::string order_of(uint32_t frames, bool late)
{
    Gpu gpu;
    g_order.clear();
    g_recorded.clear();
    const bool ok = headless_run(gpu, frames, [&](VkCommandBuffer cmd, uint32_t, uint64_t index) {
        g_recorded.push_back(cmd);
        g_order += "r" + std::to_string(index) + " ";
    }, late);
    return ok ? g_order : g_order + "failed";
}

// `late`: whatever a frame reads has been through the writing of the next one
// before the GPU sees it, every time and not only if the GPU is slow.
void late_frames_wait_for_the_next()
{
    fake_queue();
    CHECK(order_of(4, false) == "r0 s0 r1 s1 r2 s2 r3 s3 ");
    CHECK(order_of(4, true) == "r0 r1 s0 r2 s1 r3 s2 s3 ");
    CHECK(order_of(1, true) == "r0 s0 ");
    CHECK(order_of(0, true).empty());
}

// ---- What a frame is told to read, and what it waits for ------------------------

struct Event {
    enum { Barrier, Dispatch, Copy } kind;
    VkMemoryBarrier2 memory = {};          // Barrier
    VkDeviceAddress joints = 0;            // Dispatch
    VkPipeline pipeline = VK_NULL_HANDLE;  // Dispatch
    VkBuffer from = VK_NULL_HANDLE;        // Copy
};
std::vector<Event> g_events;
SkinPush g_push;
VkPipeline g_bound = VK_NULL_HANDLE;

std::map<VkBuffer, VkDeviceSize> g_sizes;              // of all buffers
bool g_maps = true;                                    // false: no more memory can be mapped, so writing fails
// One table on the card, as all copies so far have left it, and what the processor has written for them.
VkBuffer g_table = VK_NULL_HANDLE;
std::vector<uint8_t> g_on_card;
std::map<VkBuffer, const void*> g_written;

VkDeviceAddress address_of(VkBuffer buffer) { return reinterpret_cast<uint64_t>(buffer) << 32; }

void unexpected()
{
    std::printf("FAIL a function was called that nobody made up\n");
    std::exit(1);
}

// Memory that is only malloc: enough for buffers the CPU writes.
VmaAllocator fake_memory()
{
    VmaVulkanFunctions f = {};
    // The allocator insists on having these, but nobody here should need them.
    const auto forbid = [](auto&... functions) { ((functions = reinterpret_cast<std::remove_reference_t<decltype(functions)>>(unexpected)), ...); };
    forbid(f.vkGetInstanceProcAddr, f.vkGetDeviceProcAddr, f.vkFlushMappedMemoryRanges, f.vkInvalidateMappedMemoryRanges, f.vkBindImageMemory,
           f.vkGetImageMemoryRequirements, f.vkCreateImage, f.vkDestroyImage, f.vkCmdCopyBuffer);
    f.vkGetPhysicalDeviceProperties = [](VkPhysicalDevice, VkPhysicalDeviceProperties* out) {
        *out = {};
        out->limits.nonCoherentAtomSize = out->limits.bufferImageGranularity = 1;
        out->limits.maxMemoryAllocationCount = 4096;
    };
    f.vkGetPhysicalDeviceMemoryProperties = [](VkPhysicalDevice, VkPhysicalDeviceMemoryProperties* out) {
        *out = {.memoryTypeCount = 1, .memoryHeapCount = 1};
        out->memoryTypes[0].propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT | VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        out->memoryHeaps[0] = {.size = 1 << 28, .flags = VK_MEMORY_HEAP_DEVICE_LOCAL_BIT};
    };
    f.vkAllocateMemory = [](VkDevice, const VkMemoryAllocateInfo* info, const VkAllocationCallbacks*, VkDeviceMemory* out) {
        *out = reinterpret_cast<VkDeviceMemory>(std::calloc(1, static_cast<size_t>(info->allocationSize)));
        return *out ? VK_SUCCESS : VK_ERROR_OUT_OF_HOST_MEMORY;
    };
    f.vkFreeMemory = [](VkDevice, VkDeviceMemory memory, const VkAllocationCallbacks*) { std::free(reinterpret_cast<void*>(memory)); };
    f.vkMapMemory = [](VkDevice, VkDeviceMemory memory, VkDeviceSize, VkDeviceSize, VkMemoryMapFlags, void** out) {
        if (!g_maps) return VK_ERROR_MEMORY_MAP_FAILED;
        *out = reinterpret_cast<void*>(memory);
        return VK_SUCCESS;
    };
    f.vkUnmapMemory = [](VkDevice, VkDeviceMemory) {};
    f.vkBindBufferMemory = [](VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize) { return VK_SUCCESS; };
    f.vkCreateBuffer = [](VkDevice, const VkBufferCreateInfo* info, const VkAllocationCallbacks*, VkBuffer* out) {
        *out = handle<VkBuffer>(++g_handles);
        g_sizes[*out] = info->size;
        return VK_SUCCESS;
    };
    f.vkDestroyBuffer = [](VkDevice, VkBuffer, const VkAllocationCallbacks*) {};
    f.vkGetBufferMemoryRequirements = [](VkDevice, VkBuffer buffer, VkMemoryRequirements* out) { *out = {.size = std::max<VkDeviceSize>(4096, (g_sizes[buffer] + 15) / 16 * 16), .alignment = 16, .memoryTypeBits = 1}; };
    const VmaAllocatorCreateInfo info = {
        .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT,
        .physicalDevice = handle<VkPhysicalDevice>(1),
        .device = handle<VkDevice>(1),
        .pVulkanFunctions = &f,
        .instance = handle<VkInstance>(1),
        .vulkanApiVersion = VK_API_VERSION_1_0,
    };
    VmaAllocator out = VK_NULL_HANDLE;
    CHECK(vmaCreateAllocator(&info, &out) == VK_SUCCESS);
    return out;
}

void fake_commands()
{
    vkGetBufferDeviceAddress = [](VkDevice, const VkBufferDeviceAddressInfo* info) { return address_of(info->buffer); };
    vkCmdPipelineBarrier2 = [](VkCommandBuffer, const VkDependencyInfo* info) {
        for (uint32_t i = 0; i < info->memoryBarrierCount; ++i) g_events.push_back({.kind = Event::Barrier, .memory = info->pMemoryBarriers[i]});
    };
    vkCmdBindPipeline = [](VkCommandBuffer, VkPipelineBindPoint, VkPipeline pipeline) { g_bound = pipeline; };
    vkCmdPushConstants = [](VkCommandBuffer, VkPipelineLayout, VkShaderStageFlags, uint32_t, uint32_t size, const void* data) {
        if (size == sizeof(g_push)) std::memcpy(&g_push, data, sizeof(g_push));
    };
    vkCmdDispatch = [](VkCommandBuffer, uint32_t, uint32_t, uint32_t) { g_events.push_back({.kind = Event::Dispatch, .joints = g_push.joints, .pipeline = g_bound}); };
    vkCmdCopyBuffer = [](VkCommandBuffer, VkBuffer from, VkBuffer to, uint32_t count, const VkBufferCopy* regions) {
        g_events.push_back({.kind = Event::Copy, .from = from});
        if (to != g_table || to == VK_NULL_HANDLE) return;
        for (const VkBufferCopy& r : std::span(regions, count)) {
            const bool within = r.size > 0 && r.srcOffset + r.size <= g_sizes[from] && r.dstOffset + r.size <= g_on_card.size();
            CHECK(within);
            if (within) std::memcpy(g_on_card.data() + r.dstOffset, static_cast<const uint8_t*>(g_written.at(from)) + r.srcOffset, static_cast<size_t>(r.size));
        }
    };
}

constexpr VkPipelineStageFlags2 kCompute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, kVertex = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT,
                                kBuild = VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR, kCopy = VK_PIPELINE_STAGE_2_COPY_BIT;

// Whether event `i` makes everything in `to` wait for everything in `from`.
bool waits(size_t i, VkPipelineStageFlags2 from, VkPipelineStageFlags2 to, VkAccessFlags2 written, VkAccessFlags2 access)
{
    if (i >= g_events.size() || g_events[i].kind != Event::Barrier) return false;
    const VkMemoryBarrier2& m = g_events[i].memory;
    return (m.srcStageMask & from) == from && (m.dstStageMask & to) == to && (m.srcAccessMask & written) == written && (m.dstAccessMask & access) == access;
}

// Each frame has joints of its own; the vertices exist once, so whoever read
// them in the frame before must be done, and whoever reads them now must wait.
// With mistake 166 all frames share one list.
bool skins_keep_frames_apart(Gpu& gpu, uint32_t mistake)
{
    constexpr VkBufferUsageFlags kUsage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    MovingScene scene;
    scene.joints.resize(3);
    const VkDeviceSize bytes = scene.joints.size() * sizeof(JointMatrix);
    Model model;
    model.skins = {{.count = 100, .joint_count = 2}, {.count = 65, .first_rest = 100, .first_joint = 2, .joint_count = 1}};
    Skinning skinning;
    bool made = buffer_create(gpu, 4096, kUsage, true, model.rest) && buffer_create(gpu, 4096, kUsage, true, model.vertices) &&
                buffer_create(gpu, 4096, kUsage, true, skinning.ways);
    for (GpuBuffer& joints : skinning.joints) made = made && buffer_create(gpu, bytes, kUsage, true, joints);
    CHECK(made);
    if (!made) return false;

    bool apart = true;
    std::vector<JointMatrix> before;
    for (uint32_t frame = 0; frame < 5; ++frame) {
        const uint32_t slot = frame % kFramesInFlight;
        for (JointMatrix& joint : scene.joints) joint.rows[0].w = 1.0f + static_cast<float>(frame);
        ++scene.bent;
        g_events.clear();
        bool changed = false;
        CHECK(skinning_record(gpu, skinning, VK_NULL_HANDLE, slot, scene, model, frame == 0, mistake, changed) && changed);

        CHECK(g_events.size() == 4 && g_events[1].kind == Event::Dispatch && g_events[2].kind == Event::Dispatch);
        CHECK(waits(0, kCompute | kVertex | kBuild, kCompute, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                    VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT));
        CHECK(waits(3, kCompute, kCompute | kVertex | kBuild, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_ACCESS_2_SHADER_STORAGE_READ_BIT));
        for (const Event& e : g_events) {
            if (e.kind == Event::Dispatch) apart = apart && e.joints == address_of(skinning.joints[slot].buffer);
        }
        // The frame before may still be on its way: what it reads must stay.
        apart = apart && std::memcmp(skinning.joints[slot].mapped, scene.joints.data(), bytes) == 0;
        if (frame > 0) apart = apart && std::memcmp(skinning.joints[1 - slot].mapped, before.data(), bytes) == 0;
        before = scene.joints;
    }
    for (GpuBuffer& joints : skinning.joints) buffer_destroy(gpu, joints);
    for (GpuBuffer* buffer : {&model.rest, &model.vertices, &skinning.ways}) buffer_destroy(gpu, *buffer);
    return apart;
}

// The same for the places of rigid things: written into a piece of memory per
// frame, copied from there when the frame before has read the old ones.
bool places_keep_frames_apart(Gpu& gpu)
{
    MovingScene scene;
    scene.instances.resize(2);
    scene.movement.resize(2);
    MovingBuffers buffers;
    Model model;
    LightList lights;
    const VkDeviceSize bytes = 2 * (sizeof(GpuInstance) + sizeof(GpuMovement));
    for (GpuBuffer& upload : buffers.upload) CHECK(buffer_create(gpu, bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, upload));
    bool apart = true;
    for (uint32_t frame = 0; frame < 4; ++frame) {
        const uint32_t slot = frame % kFramesInFlight;
        g_events.clear();
        scene.movement[1].rows[0].x = static_cast<float>(frame + 1);
        CHECK(moving_upload(gpu, buffers, VK_NULL_HANDLE, slot, scene, model, lights));
        CHECK(g_events.size() == 3 && waits(0, kCompute | kVertex, kCopy, 0, VK_ACCESS_2_TRANSFER_WRITE_BIT) &&
              waits(2, kCopy, kCompute | kVertex, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_ACCESS_2_SHADER_STORAGE_READ_BIT));
        apart = apart && g_events.size() == 3 && g_events[1].kind == Event::Copy && g_events[1].from == buffers.upload[slot].buffer;
    }
    // What has not changed is not sent again.
    g_events.clear();
    CHECK(moving_upload(gpu, buffers, VK_NULL_HANDLE, 0, scene, model, lights) && std::ranges::none_of(g_events, [](const Event& e) { return e.kind == Event::Copy; }));
    moving_destroy(gpu, buffers);
    return apart;
}

// A scene whose table on the card is followed through all copies: 40 things that rest, 7 that sway, and 300 that move.
struct Followed {
    Gpu& gpu;
    MovingScene scene;
    MovingBuffers buffers;
    Model model;
    LightList lights;
    std::minstd_rand chance{7};
    uint32_t frame = 0;

    explicit Followed(Gpu& with) : gpu(with)
    {
        scene.first_instance = 40, scene.swaying = 7;
        scene.instances.resize(300), scene.movement.resize(300), scene.lamps.resize(3);
        for (GpuBuffer& upload : buffers.upload) {
            CHECK(buffer_create(gpu, 300 * (sizeof(GpuInstance) + sizeof(GpuMovement)), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, upload));
            g_written[upload.buffer] = upload.mapped;
        }
        for (GpuBuffer& lamps : buffers.lamps) {            // memory of their own, which is mapped anew for each writing: that can be made to fail
            const VkBufferCreateInfo info = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = 3 * sizeof(LightTriangle), .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
            const VmaAllocationCreateInfo how = {.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT, .usage = VMA_MEMORY_USAGE_AUTO};
            CHECK(vmaCreateBuffer(gpu.allocator, &info, &how, &lamps.buffer, &lamps.allocation, nullptr) == VK_SUCCESS);
            lamps.size = info.size;
        }
        model.instances.buffer = g_table = handle<VkBuffer>(++g_handles);
        g_on_card.assign(behind() + 64, 0xee);
    }
    ~Followed() { moving_destroy(gpu, buffers), g_table = VK_NULL_HANDLE, g_written.clear(); }

    static constexpr size_t kInstances = 40 * sizeof(GpuInstance), kMovement = 340 * sizeof(GpuInstance) + 7 * sizeof(GpuMovement);
    static constexpr size_t behind() { return kMovement + 300 * sizeof(GpuMovement); }
    size_t any(size_t below) { return chance() % below; }
    void changes(size_t many)
    {
        for (size_t i = 0; i < many; ++i) {
            if (any(2)) scene.instances[any(300)].world[any(3)].w = static_cast<float>(chance());
            else scene.movement[any(300)].rows[any(3)].y = static_cast<float>(chance());
        }
    }
    bool sends() { return g_events.clear(), moving_upload(gpu, buffers, VK_NULL_HANDLE, frame++ % kFramesInFlight, scene, model, lights); }
    // The card has what the program has, and nothing beside it has been touched.
    bool same() const
    {
        const auto untouched = [](size_t from, size_t to) { return std::all_of(g_on_card.begin() + static_cast<std::ptrdiff_t>(from), g_on_card.begin() + static_cast<std::ptrdiff_t>(to), [](uint8_t b) { return b == 0xee; }); };
        return std::memcmp(g_on_card.data() + kInstances, scene.instances.data(), 300 * sizeof(GpuInstance)) == 0 && std::memcmp(g_on_card.data() + kMovement, scene.movement.data(), 300 * sizeof(GpuMovement)) == 0 &&
               untouched(0, kInstances) && untouched(340 * sizeof(GpuInstance), kMovement) && untouched(behind(), g_on_card.size());
    }
};

// Only what has changed is sent, and after each frame the whole table on the card is right all the same.
void card_follows(Gpu& gpu)
{
    Followed f(gpu);
    uint32_t wrong = 0;
    for (int i = 0; i < 600; ++i) {
        f.changes(i % 5 == 4 ? 0 : i % 50 == 0 ? 400 : f.any(6));
        CHECK(f.sends());
        wrong += !f.same();
    }
    CHECK(wrong == 0);
}

// A frame whose lamps could not be written is not sent, and neither is what was written before them. So the next one has to bring it.
void lost_frames_are_made_up(Gpu& gpu)
{
    Followed f(gpu);
    CHECK(f.sends() && f.same());
    for (int i = 0; i < 20; ++i) {
        f.changes(4);
        g_maps = false;
        CHECK(!f.sends() && std::ranges::none_of(g_events, [](const Event& e) { return e.kind == Event::Copy; }));
        g_maps = true;
        CHECK(f.sends() && f.same());
    }
}

// Which entries have to be sent: whole blocks, neighbours together, and everything once.
void only_what_changed()
{
    std::vector<int> now(300), has;
    for (size_t i = 0; i < now.size(); ++i) now[i] = static_cast<int>(i);
    const auto runs = [&] { return changed_runs(std::span<const int>(now), has); };
    auto first = runs();
    CHECK(first.size() == 1 && first[0].first == 0 && first[0].count == 300 && has == now);
    CHECK(runs().empty());
    now[70] = now[130] = now[299] = -1;
    const auto some = runs();
    CHECK(some.size() == 2 && some[0].first == 64 && some[0].count == 128 && some[1].first == 256 && some[1].count == 44 && has == now);
    now.push_back(7);
    CHECK(runs().size() == 1 && has == now);
}

// The sky of the day is made in up to six passes, each of which reads what the one before has
// written. Validation said nothing when all waits between them were taken out: they work on buffers,
// not on images. So here: between two passes, before the first and after the last there has to be a wait.
bool sky_waits(Gpu& gpu, uint32_t mistake)
{
    constexpr VkBufferUsageFlags kUsage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    DaySky sky;
    uint64_t number = 100;
    VkPipeline* const pipelines[] = {&sky.air, &sky.paint, &sky.cells, &sky.columns, &sky.rows, &sky.chances};
    for (VkPipeline* pipeline : pipelines) *pipeline = handle<VkPipeline>(++number);
    for (GpuBuffer* buffer : {&sky.tables, &sky.view, &sky.night, &sky.environment.buffer}) buffer->buffer = handle<VkBuffer>(++number);
    for (GpuBuffer& frame : sky.frames) CHECK(buffer_create(gpu, sizeof(DayFrame), kUsage, true, frame));

    // Everything at once, then a clock that runs: slices, and the tables in every ninth frame.
    bool waited = true;
    size_t most = 0;
    for (uint32_t frame = 0; frame < 12; ++frame) {
        const float angle = 1e-4f * static_cast<float>(frame);
        DayMoment moment;
        moment.to_sun = {std::sin(angle), std::cos(angle), 0};
        g_events.clear();
        CHECK(day_sky_draw(gpu, sky, VK_NULL_HANDLE, frame % kFramesInFlight, nullptr, {}, moment, mistake));
        size_t passes = 0, last = 0;
        CHECK(!g_events.empty() && g_events.front().kind == Event::Barrier && g_events.back().kind == Event::Barrier);
        for (size_t i = 0; i < g_events.size(); ++i) {
            if (g_events[i].kind != Event::Dispatch) continue;
            const auto place = static_cast<size_t>(std::find_if(std::begin(pipelines), std::end(pipelines), [&](VkPipeline* p) { return *p == g_events[i].pipeline; }) - std::begin(pipelines));
            CHECK(place < std::size(pipelines) && (passes == 0 || place > last));       // each one once, in this order
            last = place;
            ++passes;
            const auto wait = [&](size_t at) { return waits(at, kCompute, kCompute, VK_ACCESS_2_MEMORY_WRITE_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT); };
            waited = waited && i > 0 && wait(i - 1) && wait(i + 1);
        }
        most = std::max(most, passes);
        CHECK(passes > 0);
    }
    CHECK(most == std::size(pipelines));
    for (GpuBuffer& frame : sky.frames) buffer_destroy(gpu, frame);
    return waited;
}

}   // namespace

int main()
{
    only_what_changed();
    late_frames_wait_for_the_next();

    Gpu gpu;
    gpu.allocator = fake_memory();
    fake_commands();
    CHECK(skins_keep_frames_apart(gpu, 0));
    CHECK(!skins_keep_frames_apart(gpu, 166));
    CHECK(places_keep_frames_apart(gpu));
    card_follows(gpu);
    lost_frames_are_made_up(gpu);
    CHECK(sky_waits(gpu, 0));
    CHECK(!sky_waits(gpu, kBreakSkyWaitsNot));
    vmaDestroyAllocator(gpu.allocator);
    std::printf("tests of frames in flight %s\n", g_failures ? "FAILED" : "passed");
    return g_failures;
}
