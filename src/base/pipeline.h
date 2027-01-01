// Building a graphics pipeline from a short description.
//
// A pipeline fixes everything about how triangles become pixels: shaders,
// vertex format, culling, depth test, the formats of the images drawn into.
// Vulkan wants all of it up front, in a dozen structures. Most of those
// never differ between our pipelines, so they are filled in here once and a
// scene states only what is particular to it.
#pragma once

#include "base/gpu.h"

#include <span>

// How one vertex is laid out in the vertex buffer (binding 0).
struct VertexLayout {
    uint32_t stride = 0;   // bytes per vertex; 0 = the shader needs no vertex buffer
    std::span<const VkVertexInputAttributeDescription> attributes;
};

struct GraphicsPipelineDesc {
    const char* shader_file = nullptr;          // as for shader_load, e.g. "shapes.spv"
    const char* vertex_entry = "vs_main";
    const char* fragment_entry = "fs_main";
    const char* fragment_file = nullptr;        // if the fragment shader is not in shader_file
    VertexLayout vertex;
    VkFormat color_format = VK_FORMAT_UNDEFINED;
    std::span<const VkFormat> color_formats;       // instead of color_format when several images are drawn into at once
    VkFormat depth_format = VK_FORMAT_UNDEFINED;   // UNDEFINED = no depth buffer, no depth test
    VkCullModeFlags cull = VK_CULL_MODE_BACK_BIT;
    bool depth_only = false;                       // no fragment shader; color formats are bound but not written
    uint32_t written_colors = UINT32_MAX;          // only so many of color_formats are written, the others left alone
    const VkPipelineColorBlendAttachmentState* blend = nullptr;     // how all of them are blended, if neither "not at all" nor `adds` will do; must outlive the call
    bool adds = false;                             // what is drawn is added to the picture, of which its alpha hides a share; the picture's own alpha stays
    uint32_t fragment_constant = 0;                // constant 0 of the fragment shader, if it has one: what it can do without is then left out
    bool dynamic_culling = false;                  // cull mode and front face are set while drawing instead
    VkPipelineLayout layout = VK_NULL_HANDLE;      // owned by the caller
};

// Always: triangle lists, filled, counter-clockwise front faces, no
// blending unless `adds`, viewport and scissor set while drawing (set_viewport_scissor).
// With a depth format: depth test and write, reversed depth (nearer is
// greater, see base/camera.h).
bool graphics_pipeline_create(Gpu& gpu, const GraphicsPipelineDesc& desc, VkPipeline& out);
