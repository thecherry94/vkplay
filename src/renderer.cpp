#include "renderer.h"

#include "log.h"
#include "platform.h"

#include <cstring>
#include <fstream>

namespace {

// Linear; reads back as roughly (39, 39, 48) after sRGB encoding.
constexpr VkClearColorValue kClearColor = {{0.02f, 0.02f, 0.03f, 1.0f}};

bool read_spirv(const std::filesystem::path& file, std::vector<uint32_t>& words)
{
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in) {
        log_error("cannot open shader '{}'", file.string());
        return false;
    }
    const std::streamsize size = in.tellg();
    if (size <= 0 || size % 4 != 0) {
        log_error("shader '{}' is not a SPIR-V file", file.string());
        return false;
    }
    words.resize(static_cast<size_t>(size) / 4);
    in.seekg(0);
    in.read(reinterpret_cast<char*>(words.data()), size);
    return true;
}

bool create_display_image(Gpu& gpu, Renderer& r, VkExtent2D extent)
{
    const VkImageCreateInfo image_info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = kDisplayFormat,
        .extent = {extent.width, extent.height, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    const VmaAllocationCreateInfo alloc_info = {.usage = VMA_MEMORY_USAGE_AUTO};
    VkResult result = vmaCreateImage(gpu.allocator, &image_info, &alloc_info, &r.image, &r.allocation, nullptr);
    if (result != VK_SUCCESS) {
        log_error("cannot create the {}x{} display image (VkResult {})", extent.width, extent.height,
                  static_cast<int>(result));
        return false;
    }

    const VkImageViewCreateInfo view_info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = r.image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = kDisplayFormat,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
    };
    result = vkCreateImageView(gpu.device, &view_info, nullptr, &r.view);
    if (result != VK_SUCCESS) {
        log_error("cannot create the display image view (VkResult {})", static_cast<int>(result));
        return false;
    }
    r.extent = extent;
    return true;
}

void destroy_display_image(Gpu& gpu, Renderer& r)
{
    if (r.view) vkDestroyImageView(gpu.device, r.view, nullptr);
    if (r.image) vmaDestroyImage(gpu.allocator, r.image, r.allocation);
    r.view = VK_NULL_HANDLE;
    r.image = VK_NULL_HANDLE;
    r.allocation = VK_NULL_HANDLE;
}

bool create_pipeline(Gpu& gpu, Renderer& r)
{
    std::vector<uint32_t> spirv;
    if (!read_spirv(executable_dir() / "shaders" / "triangle.spv", spirv)) return false;

    const VkShaderModuleCreateInfo module_info = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = spirv.size() * sizeof(uint32_t),
        .pCode = spirv.data(),
    };
    VkShaderModule module = VK_NULL_HANDLE;
    if (vkCreateShaderModule(gpu.device, &module_info, nullptr, &module) != VK_SUCCESS) {
        log_error("cannot create the triangle shader module");
        return false;
    }

    const VkPipelineLayoutCreateInfo layout_info = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &r.layout);

    // One module, two entry points.
    const VkPipelineShaderStageCreateInfo stages[2] = {
        {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_VERTEX_BIT,
            .module = module,
            .pName = "vs_main",
        },
        {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
            .module = module,
            .pName = "fs_main",
        },
    };
    // No vertex buffers: the vertex shader generates the triangle.
    const VkPipelineVertexInputStateCreateInfo vertex_input = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
    };
    const VkPipelineInputAssemblyStateCreateInfo input_assembly = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    };
    // Viewport and scissor are set per frame, so a resize needs no new pipeline.
    const VkPipelineViewportStateCreateInfo viewport = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1,
        .scissorCount = 1,
    };
    const VkPipelineRasterizationStateCreateInfo rasterization = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = VK_CULL_MODE_NONE,
        .frontFace = VK_FRONT_FACE_CLOCKWISE,
        .lineWidth = 1.0f,
    };
    const VkPipelineMultisampleStateCreateInfo multisample = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
    };
    const VkPipelineColorBlendAttachmentState blend_attachment = {
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
                          VK_COLOR_COMPONENT_A_BIT,
    };
    const VkPipelineColorBlendStateCreateInfo blend = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = 1,
        .pAttachments = &blend_attachment,
    };
    const VkDynamicState dynamic_states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    const VkPipelineDynamicStateCreateInfo dynamic = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = 2,
        .pDynamicStates = dynamic_states,
    };
    // Dynamic rendering: the pipeline only needs the attachment formats.
    const VkPipelineRenderingCreateInfo rendering = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &kDisplayFormat,
    };
    const VkGraphicsPipelineCreateInfo pipeline_info = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &rendering,
        .stageCount = 2,
        .pStages = stages,
        .pVertexInputState = &vertex_input,
        .pInputAssemblyState = &input_assembly,
        .pViewportState = &viewport,
        .pRasterizationState = &rasterization,
        .pMultisampleState = &multisample,
        .pColorBlendState = &blend,
        .pDynamicState = &dynamic,
        .layout = r.layout,
    };
    const VkResult result =
        vkCreateGraphicsPipelines(gpu.device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &r.pipeline);
    vkDestroyShaderModule(gpu.device, module, nullptr);
    if (result != VK_SUCCESS) {
        log_error("cannot create the triangle pipeline (VkResult {})", static_cast<int>(result));
        return false;
    }
    return true;
}

}   // namespace

void image_barrier(VkCommandBuffer cmd, VkImage image, VkImageLayout old_layout, VkImageLayout new_layout,
                   VkPipelineStageFlags2 src_stage, VkAccessFlags2 src_access, VkPipelineStageFlags2 dst_stage,
                   VkAccessFlags2 dst_access)
{
    const VkImageMemoryBarrier2 barrier = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = src_stage,
        .srcAccessMask = src_access,
        .dstStageMask = dst_stage,
        .dstAccessMask = dst_access,
        .oldLayout = old_layout,
        .newLayout = new_layout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
    };
    const VkDependencyInfo dependency = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barrier,
    };
    vkCmdPipelineBarrier2(cmd, &dependency);
}

bool renderer_create(Gpu& gpu, VkExtent2D extent, Renderer& out)
{
    if (create_pipeline(gpu, out) && create_display_image(gpu, out, extent)) return true;
    renderer_destroy(gpu, out);
    return false;
}

bool renderer_resize(Gpu& gpu, Renderer& r, VkExtent2D extent)
{
    if (extent.width == r.extent.width && extent.height == r.extent.height) return true;
    vkDeviceWaitIdle(gpu.device);
    destroy_display_image(gpu, r);
    return create_display_image(gpu, r, extent);
}

void renderer_draw(Renderer& r, VkCommandBuffer cmd)
{
    // The previous frame's copy out of the display image must finish before
    // we overwrite it. Its old contents are not needed (UNDEFINED).
    image_barrier(cmd, r.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                  VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT,
                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);

    const VkRenderingAttachmentInfo color = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = r.view,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.color = kClearColor},
    };
    const VkRenderingInfo rendering = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, r.extent},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &color,
    };
    vkCmdBeginRendering(cmd, &rendering);

    const VkViewport viewport = {
        .x = 0.0f,
        .y = 0.0f,
        .width = static_cast<float>(r.extent.width),
        .height = static_cast<float>(r.extent.height),
        .minDepth = 0.0f,
        .maxDepth = 1.0f,
    };
    const VkRect2D scissor = {{0, 0}, r.extent};
    vkCmdSetViewport(cmd, 0, 1, &viewport);
    vkCmdSetScissor(cmd, 0, 1, &scissor);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, r.pipeline);
    vkCmdDraw(cmd, 3, 1, 0, 0);

    vkCmdEndRendering(cmd);

    image_barrier(cmd, r.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                  VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                  VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
}

bool renderer_read_pixels(Gpu& gpu, Renderer& r, std::vector<uint8_t>& rgba)
{
    const VkDeviceSize size = static_cast<VkDeviceSize>(r.extent.width) * r.extent.height * 4;

    const VkBufferCreateInfo buffer_info = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size,
        .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
    };
    const VmaAllocationCreateInfo alloc_info = {
        .flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
        .usage = VMA_MEMORY_USAGE_AUTO,
    };
    VkBuffer buffer = VK_NULL_HANDLE;
    VmaAllocation allocation = VK_NULL_HANDLE;
    VmaAllocationInfo mapped = {};
    if (vmaCreateBuffer(gpu.allocator, &buffer_info, &alloc_info, &buffer, &allocation, &mapped) != VK_SUCCESS) {
        log_error("cannot allocate {} bytes to read the image back", size);
        return false;
    }

    const bool ok = gpu_run_commands(gpu, [&](VkCommandBuffer cmd) {
        const VkBufferImageCopy region = {
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
            .imageExtent = {r.extent.width, r.extent.height, 1},
        };
        vkCmdCopyImageToBuffer(cmd, r.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer, 1, &region);
    });
    if (ok) {
        vmaInvalidateAllocation(gpu.allocator, allocation, 0, VK_WHOLE_SIZE);
        rgba.resize(static_cast<size_t>(size));
        std::memcpy(rgba.data(), mapped.pMappedData, rgba.size());
    }
    vmaDestroyBuffer(gpu.allocator, buffer, allocation);
    return ok;
}

void renderer_destroy(Gpu& gpu, Renderer& r)
{
    if (gpu.device) vkDeviceWaitIdle(gpu.device);
    destroy_display_image(gpu, r);
    if (r.pipeline) vkDestroyPipeline(gpu.device, r.pipeline, nullptr);
    if (r.layout) vkDestroyPipelineLayout(gpu.device, r.layout, nullptr);
    r = {};
}
