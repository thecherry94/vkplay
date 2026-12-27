// The G-buffer: per pixel, the surface the camera sees there, written by the
// rasterizer and read by the passes that light it. The shader side, and the
// only way to read it, is shaders/gbuffer.slang.
#pragma once

#include "base/frustum.h"
#include "base/gpu.h"
#include "base/image.h"
#include "base/tonemap.h"   // kHdrFormat

#include <glm/glm.hpp>

#include <span>

// book-begin: formats
// 22 bytes per pixel, plus the HDR image.
struct GBuffer {
    GpuImage depth;              // D32_SFLOAT: near / distance, 0 = nothing there. R32_SFLOAT if view rays have written it: no shader can store into a depth buffer
    GpuImage base_metal;         // R8G8B8A8_SRGB: base colour; alpha, which stays linear: metalness
    GpuImage normal;             // R16G16_SNORM: shading normal, octahedral
    GpuImage geometric_normal;   // R16G16_SNORM: the triangle's own normal, octahedral
    GpuImage rough_occlusion;    // R8G8_UNORM: roughness, occlusion
    GpuImage motion;             // R16G16_SFLOAT: previous minus current position in pixels, y down, without jitter
    GpuImage moved;              // R16G16B16A16_SFLOAT, only where things move: how far the point has come through the
                                 //   world since the last frame, in metres. 0 where nothing that can move
                                 //   was drawn; alpha tells that from things that rest, for which it is 1
    GpuImage other_depth;        // the one of these two that is not in use; see gbuffer_open
};

constexpr VkFormat kGBufferDepthFormat = VK_FORMAT_D32_SFLOAT;
// For the pipeline that fills it, in the order of GBufferTargets in
// gbuffer.slang. Emission needs no image of its own: it goes straight into
// the HDR image, to which the lighting pass adds.
constexpr VkFormat kGBufferColorFormats[] = {
    kHdrFormat, VK_FORMAT_R8G8B8A8_SRGB, VK_FORMAT_R16G16_SNORM, VK_FORMAT_R16G16_SNORM, VK_FORMAT_R8G8_UNORM,
    VK_FORMAT_R16G16_SFLOAT, VK_FORMAT_R16G16B16A16_SFLOAT,
};
constexpr uint32_t kGBufferStillColors = 6;   // that many without `moved`
// For a G-buffer created with or without `moves`.
constexpr std::span<const VkFormat> gbuffer_color_formats(bool moves)
{
    return std::span(kGBufferColorFormats).first(moves ? std::size(kGBufferColorFormats) : kGBufferStillColors);
}
// book-end: formats

// What the HDR image needs besides being sampled later.
constexpr VkImageUsageFlags kGBufferHdrUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_STORAGE_BIT;

// Must match ViewRays in shaders/gbuffer.slang.
struct ViewRays {
    glm::vec4 camera;                 // xyz: position, w: distance of the near plane
    glm::vec4 right, down, forward;   // ray through (x, y), each -1..1: forward + x * right + y * down
    glm::uvec4 size;                  // xy: the image in pixels
    glm::vec4 ahead;                  // the viewing direction; `forward` unless the projection is jittered
};
// proj may be jittered (base/motion.h): the rays then go where the picture was
// really taken.
ViewRays view_rays(const glm::mat4& view, const glm::mat4& proj, glm::vec3 camera_position, VkExtent2D extent);
// What lies between these rays, for frustum_sees_box.
Frustum frustum_from(const ViewRays& view);

// `moves`: there are things that move by themselves, so with `moved`.
// `stored`: a compute shader may fill it as well (gbuffer_open).
bool gbuffer_create(Gpu& gpu, VkExtent2D extent, GBuffer& out, bool moves = false, bool stored = false);
void gbuffer_destroy(Gpu& gpu, GBuffer& gbuffer);

// Between these two the G-buffer is drawn: all attachments bound, depth
// cleared to infinitely far, `moved` to 0, viewport and scissor set.
// Everything else, `hdr` included, is undefined where nothing gets drawn.
// Whoever draws what stands still leaves `moved` alone (written_colors in
// base/pipeline.h). Afterwards the
// G-buffer is readable by compute shaders and `hdr` is in GENERAL, for them
// to read and write. The motion of the sky is written by sky_motion_draw
// (base/motion.h). gbuffer_push does not bind `motion` and `moved`.
void gbuffer_begin(VkCommandBuffer cmd, GBuffer& gbuffer, const GpuImage& hdr);
void gbuffer_end(VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr);

// The same for a compute shader that writes all of it, the sky included: every pixel of every image. In between it stands in the
// layout GENERAL. Bindings of the images: `first` is the depth, then `hdr` and the others in the order of GBuffer; without `moved` there are 7.
constexpr uint32_t kGBufferStored = 8;
void gbuffer_open(VkCommandBuffer cmd, GBuffer& gbuffer, const GpuImage& hdr);
void gbuffer_close(VkCommandBuffer cmd, const GBuffer& gbuffer, const GpuImage& hdr);
void gbuffer_push_stored(VkCommandBuffer cmd, VkPipelineLayout layout, uint32_t set, const GBuffer& gbuffer, const GpuImage& hdr, uint32_t first, std::span<const VkWriteDescriptorSet> more);

// The descriptor set through which compute shaders read it, given at
// recording time (push descriptors): bindings 0 to 4 the G-buffer, 5 the HDR
// image as a storage image. `more` adds the pass's own, from 6 on.
constexpr uint32_t kGBufferHdrBinding = 5, kGBufferFirstFreeBinding = 6;
// So many of them a set may have on every device (maxPushDescriptors).
constexpr uint32_t kMostPushDescriptors = 32;
bool gbuffer_set_layout_create(Gpu& gpu, VkDescriptorSetLayout& out,
                               std::span<const VkDescriptorSetLayoutBinding> more = {});
void gbuffer_push(VkCommandBuffer cmd, VkPipelineLayout layout, uint32_t set, const GBuffer& gbuffer,
                  const GpuImage& hdr, std::span<const VkWriteDescriptorSet> more = {});
