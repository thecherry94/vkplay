#include "base/upload.h"

#include "base/log.h"

#include <cstdlib>

namespace {

bool ok(Uploader& u, VkResult result, const char* what)
{
    if (result == VK_SUCCESS) return true;
    log_error("uploading: {} failed (VkResult {})", what, static_cast<int>(result));
    u.failed = true;
    return false;
}

void barrier(VkCommandBuffer cmd, const VkMemoryBarrier2* memory, const VkImageMemoryBarrier2* image)
{
    const VkDependencyInfo info = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .memoryBarrierCount = memory ? 1u : 0u,
        .pMemoryBarriers = memory,
        .imageMemoryBarrierCount = image ? 1u : 0u,
        .pImageMemoryBarriers = image,
    };
    vkCmdPipelineBarrier2(cmd, &info);
}

bool wait(Uploader& u, Uploader::Segment& segment)
{
    if (!segment.submitted) return true;
    const uint64_t limit = u.gpu->wait_limit_seconds ? u.gpu->wait_limit_seconds * 1'000'000'000ull : UINT64_MAX;
    const VkResult result = vkWaitForFences(u.gpu->device, 1, &segment.done, VK_TRUE, limit);
    if (result == VK_TIMEOUT) {
        // As in gpu_run_commands: nothing the GPU may still use can be released.
        log_error("the GPU has not finished an upload after {} seconds; giving up", u.gpu->wait_limit_seconds);
        std::_Exit(1);
    }
    segment.submitted = false;
    return ok(u, result, "waiting");
}

// Makes the current segment ready to be filled: waits until the GPU has
// finished with what was in it.
bool begin(Uploader& u)
{
    Uploader::Segment& segment = u.segments[u.current];
    const VkCommandBufferBeginInfo info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
    };
    u.errors_before = validation_error_count();
    return wait(u, segment) && ok(u, vkResetFences(u.gpu->device, 1, &segment.done), "resetting a fence") &&
           ok(u, vkResetCommandPool(u.gpu->device, segment.pool, 0), "resetting a command pool") &&
           ok(u, vkBeginCommandBuffer(segment.cmd, &info), "beginning a command buffer");
}

bool submit(Uploader& u)
{
    Uploader::Segment& segment = u.segments[u.current];
    if (!ok(u, vkEndCommandBuffer(segment.cmd), "recording")) return false;
    // Commands known to be wrong can hang the GPU.
    if (validation_error_count() != u.errors_before) {
        log_error("uploads not submitted: validation found errors in them");
        u.failed = true;
        return false;
    }
    const VkCommandBufferSubmitInfo cmd_info = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .commandBuffer = segment.cmd,
    };
    const VkSubmitInfo2 info = {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .commandBufferInfoCount = 1,
        .pCommandBufferInfos = &cmd_info,
    };
    if (!ok(u, vkQueueSubmit2(u.gpu->queue, 1, &info, segment.done), "submitting")) return false;
    segment.submitted = true;
    ++u.submits;
    return true;
}

// book-begin: copies
// Moves the data of each copy into the staging memory and records the copy
// with `record`. When a segment is full it goes to the GPU, and the CPU goes
// on in the next one, which has usually been emptied long ago.
template <typename Record>
bool run(Uploader& u, const std::vector<UploadCopy>& copies, const uint8_t* data, const Record& record)
{
    for (const UploadCopy& copy : copies) {
        if (copy.next_segment) {
            if (!submit(u)) return false;
            u.current = (u.current + 1) % Uploader::kSegments;
            if (!begin(u)) return false;
        }
        const VkDeviceSize place = u.current * u.cursor.segment_size + copy.staging;
        if (!ok(u, vmaCopyMemoryToAllocation(u.gpu->allocator, data + copy.source, u.staging.allocation, place, copy.size),
                "writing to staging memory")) {
            return false;
        }
        record(u.segments[u.current].cmd, copy, place);
        u.bytes += copy.size;
    }
    return true;
}
// book-end: copies

bool safe(Uploader& u, const std::string& problem)
{
    if (problem.empty()) return true;
    log_error("not uploaded: {}", problem);
    u.failed = true;
    return false;
}

}   // namespace

VkFormat texture_vk_format(TextureFormat format, bool srgb)
{
    switch (format) {
    case TextureFormat::Bc4: return VK_FORMAT_BC4_UNORM_BLOCK;
    case TextureFormat::Bc5: return VK_FORMAT_BC5_UNORM_BLOCK;
    case TextureFormat::Bc7: return srgb ? VK_FORMAT_BC7_SRGB_BLOCK : VK_FORMAT_BC7_UNORM_BLOCK;
    default: return srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
    }
}

bool uploader_create(Gpu& gpu, Uploader& out, VkDeviceSize segment_size)
{
    out.gpu = &gpu;
    out.cursor.segment_size = segment_size / kStagingAlignment * kStagingAlignment;
    if (!buffer_create(gpu, out.cursor.segment_size * Uploader::kSegments, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, out.staging)) {
        out.failed = true;
        return false;
    }
    for (Uploader::Segment& segment : out.segments) {
        const VkCommandPoolCreateInfo pool_info = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
            .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
            .queueFamilyIndex = gpu.queue_family,
        };
        const VkFenceCreateInfo fence_info = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        if (!ok(out, vkCreateCommandPool(gpu.device, &pool_info, nullptr, &segment.pool), "creating a command pool") ||
            !ok(out, vkCreateFence(gpu.device, &fence_info, nullptr, &segment.done), "creating a fence")) {
            return false;
        }
        const VkCommandBufferAllocateInfo alloc_info = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            .commandPool = segment.pool,
            .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            .commandBufferCount = 1,
        };
        if (!ok(out, vkAllocateCommandBuffers(gpu.device, &alloc_info, &segment.cmd), "allocating a command buffer")) return false;
    }
    return begin(out);
}

bool upload_buffer(Uploader& u, VkBufferUsageFlags usage, std::span<const uint8_t> data, GpuBuffer& out)
{
    if (u.failed) return false;
    const StagingCursor before = u.cursor;
    const std::vector<UploadCopy> copies = plan_buffer_upload(data.size(), u.cursor);
    if (!safe(u, upload_problem(copies, nullptr, data.size(), before))) return false;
    if (!buffer_create(*u.gpu, data.size(), usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, out)) {
        u.failed = true;
        return false;
    }
    return run(u, copies, data.data(), [&](VkCommandBuffer cmd, const UploadCopy& copy, VkDeviceSize place) {
        const VkBufferCopy region = {.srcOffset = place, .dstOffset = copy.source, .size = copy.size};
        vkCmdCopyBuffer(cmd, u.staging.buffer, out.buffer, 1, &region);
    });
}

bool upload_texture(Uploader& u, const TextureImage& image, GpuImage& out, VkImageUsageFlags also)
{
    if (u.failed) return false;
    const StagingCursor before = u.cursor;
    if (!safe(u, texture_image_problem(image))) return false;
    if (image.format != TextureFormat::Rgba8 && !u.gpu->bc_textures) return safe(u, "this GPU cannot read compressed textures");
    const VkExtent2D extent = {image.levels[0].width, image.levels[0].height};
    VkPhysicalDeviceProperties properties = {};
    vkGetPhysicalDeviceProperties(u.gpu->physical, &properties);
    if (std::max(extent.width, extent.height) > properties.limits.maxImageDimension2D) {
        return safe(u, "a texture larger than this GPU can hold");
    }
    const std::vector<UploadCopy> copies = plan_texture_upload(image, u.cursor);
    if (!safe(u, upload_problem(copies, &image, image.bytes.size(), before))) return false;
    if (!image_create(*u.gpu,
                      {.extent = extent,
                       .format = texture_vk_format(image.format, image.srgb),
                       .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | also,
                       .mip_levels = static_cast<uint32_t>(image.levels.size())},
                      out)) {
        u.failed = true;
        return false;
    }

    VkImageMemoryBarrier2 to = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_NONE,
        .dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
        .dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
        .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = out.image,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, VK_REMAINING_MIP_LEVELS, 0, 1},
    };
    barrier(u.segments[u.current].cmd, nullptr, &to);
    if (!run(u, copies, image.bytes.data(), [&](VkCommandBuffer cmd, const UploadCopy& copy, VkDeviceSize place) {
            const VkBufferImageCopy region = {
                .bufferOffset = place,
                .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, copy.level, 0, 1},
                .imageOffset = {0, static_cast<int32_t>(copy.y), 0},
                .imageExtent = {copy.width, copy.height, 1},
            };
            vkCmdCopyBufferToImage(cmd, u.staging.buffer, out.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        })) {
        return false;
    }
    to.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
    to.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    // Every kind of shader that samples textures. Ray tracing pipelines only
    // where they are switched on: naming their stage is an error otherwise.
    to.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT |
                      (u.gpu->reorder != Reorder::None ? VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR : 0);
    to.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
    to.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    to.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier(u.segments[u.current].cmd, nullptr, &to);
    return true;
}

bool uploader_finish(Uploader& u)
{
    if (!u.failed) {
        // The buffers, for whatever reads them next.
        const VkMemoryBarrier2 all = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
            .srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT,
        };
        barrier(u.segments[u.current].cmd, &all, nullptr);
        submit(u);
    }
    for (Uploader::Segment& segment : u.segments) {
        wait(u, segment);
        if (segment.done) vkDestroyFence(u.gpu->device, segment.done, nullptr);
        if (segment.pool) vkDestroyCommandPool(u.gpu->device, segment.pool, nullptr);
    }
    buffer_destroy(*u.gpu, u.staging);
    return !u.failed;
}
