// Sends textures and buffers through a small staging ring and reads them
// back: every byte must arrive. The plans behind it are checked without a
// GPU by texture_bake, which has to pass first.
#include "base/gpu.h"
#include "base/texture_bake.h"
#include "base/upload.h"

#include <glm/glm.hpp>

#include <cstdio>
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

// The contents of an image that upload_texture made, level after level.
bool read_back(Gpu& gpu, const TextureImage& like, const GpuImage& image, std::vector<uint8_t>& bytes)
{
    bytes.assign(like.bytes.size(), 0);
    GpuBuffer to;
    if (!buffer_create(gpu, bytes.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, to)) return false;
    const bool ok = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        const VkImageMemoryBarrier2 barrier = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_COPY_BIT,
            .dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT,
            .oldLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            .newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = image.image,
            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, VK_REMAINING_MIP_LEVELS, 0, 1},
        };
        const VkDependencyInfo info = {
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
            .imageMemoryBarrierCount = 1,
            .pImageMemoryBarriers = &barrier,
        };
        vkCmdPipelineBarrier2(cmd, &info);
        std::vector<VkBufferImageCopy> regions;
        for (uint32_t i = 0; i < like.levels.size(); ++i) {
            const TextureLevel& level = like.levels[i];
            regions.push_back({.bufferOffset = level.offset,
                               .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, i, 0, 1},
                               .imageExtent = {level.width, level.height, 1}});
        }
        vkCmdCopyImageToBuffer(cmd, image.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, to.buffer,
                               static_cast<uint32_t>(regions.size()), regions.data());
    }) && buffer_read(gpu, to, bytes.data(), bytes.size());
    buffer_destroy(gpu, to);
    return ok;
}

void run(Gpu& gpu)
{
    // Every format, in sizes that are no multiple of a block.
    std::vector<TextureImage> images;
    for (TextureFormat format : {TextureFormat::Rgba8, TextureFormat::Bc4, TextureFormat::Bc5, TextureFormat::Bc7}) {
        if (format != TextureFormat::Rgba8 && !gpu.bc_textures) continue;
        for (glm::uvec2 size : {glm::uvec2(1, 1), glm::uvec2(3, 70), glm::uvec2(130, 66), glm::uvec2(256, 256)}) {
            TextureImage image = texture_image_layout(format, false, size.x, size.y);
            for (size_t i = 0; i < image.bytes.size(); ++i) image.bytes[i] = static_cast<uint8_t>(i * 31 + i / 251 + size.x);
            images.push_back(std::move(image));
        }
    }
    std::vector<uint8_t> numbers(300'000);
    for (size_t i = 0; i < numbers.size(); ++i) numbers[i] = static_cast<uint8_t>(i * 7 + i / 253);

    Uploader uploader;
    std::vector<GpuImage> on_gpu(images.size());
    GpuBuffer buffer;
    // 64 KiB: the staging memory goes round several times.
    bool ok = uploader_create(gpu, uploader, 64 << 10);
    for (size_t i = 0; i < images.size(); ++i) ok = ok && upload_texture(uploader, images[i], on_gpu[i], VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    ok = ok && upload_buffer(uploader, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, numbers, buffer);
    ok = uploader_finish(uploader) && ok;
    CHECK(ok);
    CHECK(uploader.submits > 2 * Uploader::kSegments);
    if (ok) {
        std::vector<uint8_t> back;
        for (size_t i = 0; i < images.size() && ok; ++i) {
            ok = read_back(gpu, images[i], on_gpu[i], back);
            CHECK(ok);
            if (back != images[i].bytes) {
                std::printf("FAIL %s %ux%u came back changed\n", format_name(images[i].format), images[i].levels[0].width, images[i].levels[0].height);
                ++g_failures;
            }
        }
        back.assign(numbers.size(), 0);
        CHECK(buffer_read(gpu, buffer, back.data(), back.size()));
        CHECK(back == numbers);
    }
    for (GpuImage& image : on_gpu) image_destroy(gpu, image);
    buffer_destroy(gpu, buffer);

    // Data that does not hold what it says is refused, and the rest of the
    // uploads with it; nothing is submitted.
    TextureImage bad = images[2];
    bad.bytes.pop_back();
    GpuImage none;
    Uploader refusing;
    CHECK(uploader_create(gpu, refusing, 64 << 10));
    CHECK(!upload_texture(refusing, bad, none));
    CHECK(!upload_texture(refusing, images[2], none));
    CHECK(!uploader_finish(refusing));
    CHECK(refusing.submits == 0 && none.image == VK_NULL_HANDLE);
}

}   // namespace

int main(int argc, char** argv)
{
    Gpu gpu;
    if (!gpu_create({.validate = true, .validate_required = true, .present = false, .selector = argc > 1 ? argv[1] : ""}, gpu)) return 1;
    run(gpu);
    gpu_destroy(gpu);
    const bool ok = g_failures == 0 && validation_error_count() == 0;
    if (ok) std::printf("every byte arrived\n");
    return ok ? 0 : 1;
}
