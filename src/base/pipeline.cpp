#include "base/pipeline.h"

#include "base/log.h"
#include "base/pipeline_batch.h"
#include "base/shader.h"

#include <utility>
#include <vector>

static bool make(Gpu& gpu, const GraphicsPipelineDesc& desc, VkPipeline& out)
{
    VkShaderModule module = VK_NULL_HANDLE, other = VK_NULL_HANDLE;
    if (!shader_load(gpu, desc.shader_file, module)) return false;
    if (desc.fragment_file && !shader_load(gpu, desc.fragment_file, other)) {
        vkDestroyShaderModule(gpu.device, module, nullptr);
        return false;
    }

    // book-begin: pipeline-state
    const VkSpecializationMapEntry constant = {.constantID = 0, .offset = 0, .size = sizeof(uint32_t)};
    const VkSpecializationInfo constants = {.mapEntryCount = 1, .pMapEntries = &constant, .dataSize = sizeof(uint32_t), .pData = &desc.fragment_constant};
    // One module, two entry points, as a rule.
    const VkPipelineShaderStageCreateInfo stages[2] = {
        {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_VERTEX_BIT,
            .module = module,
            .pName = desc.vertex_entry,
        },
        {
            .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
            .module = other ? other : module,
            .pName = desc.fragment_entry,
            .pSpecializationInfo = &constants,
        },
    };

    // One vertex buffer, or none if the shader makes up its own vertices.
    const bool has_vertices = desc.vertex.stride > 0;
    const VkVertexInputBindingDescription binding = {
        .binding = 0,
        .stride = desc.vertex.stride,
        .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
    };
    const VkPipelineVertexInputStateCreateInfo vertex_input = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = has_vertices ? 1u : 0u,
        .pVertexBindingDescriptions = has_vertices ? &binding : nullptr,
        .vertexAttributeDescriptionCount = has_vertices ? static_cast<uint32_t>(desc.vertex.attributes.size()) : 0u,
        .pVertexAttributeDescriptions = has_vertices ? desc.vertex.attributes.data() : nullptr,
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
    // Our meshes are counter-clockwise seen from outside. The projection's Y
    // flip mirrors the image, and Vulkan judges winding in its own Y-down
    // framebuffer space, which mirrors it back: counter-clockwise it stays.
    const VkPipelineRasterizationStateCreateInfo rasterization = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL,
        .cullMode = desc.cull,
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
        .lineWidth = 1.0f,
    };
    const VkPipelineMultisampleStateCreateInfo multisample = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
    };
    // Reversed depth: the nearer surface has the greater value.
    const bool has_depth = desc.depth_format != VK_FORMAT_UNDEFINED;
    const VkPipelineDepthStencilStateCreateInfo depth = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .depthTestEnable = has_depth ? VK_TRUE : VK_FALSE,
        .depthWriteEnable = has_depth ? VK_TRUE : VK_FALSE,
        .depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL,
    };
    // The colour images drawn into: one, or a list.
    const std::span<const VkFormat> color_formats =
        desc.color_formats.empty() ? std::span(&desc.color_format, 1) : desc.color_formats;
    const uint32_t color_count = static_cast<uint32_t>(color_formats.size());
    const VkPipelineColorBlendAttachmentState no_blending = {
        .colorWriteMask = desc.depth_only ? 0u : VkColorComponentFlags(VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT),
    };
    // Light on light: the sum, less what is hidden.
    const VkPipelineColorBlendAttachmentState adding = {
        .blendEnable = VK_TRUE,
        .srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorBlendOp = VK_BLEND_OP_ADD,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
        .alphaBlendOp = VK_BLEND_OP_ADD,
        .colorWriteMask = no_blending.colorWriteMask,
    };
    std::vector<VkPipelineColorBlendAttachmentState> blend_attachments(color_count, desc.blend ? *desc.blend : desc.adds ? adding : no_blending);
    for (uint32_t i = desc.written_colors; i < color_count; ++i) blend_attachments[i].colorWriteMask = 0;
    const VkPipelineColorBlendStateCreateInfo blend = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .attachmentCount = color_count,
        .pAttachments = blend_attachments.data(),
    };
    const VkDynamicState dynamic_states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR,
                                             VK_DYNAMIC_STATE_CULL_MODE, VK_DYNAMIC_STATE_FRONT_FACE};
    const VkPipelineDynamicStateCreateInfo dynamic = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .dynamicStateCount = desc.dynamic_culling ? 4u : 2u,
        .pDynamicStates = dynamic_states,
    };
    // Dynamic rendering: the pipeline only needs the attachment formats.
    const VkPipelineRenderingCreateInfo rendering = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .colorAttachmentCount = color_count,
        .pColorAttachmentFormats = color_formats.data(),
        .depthAttachmentFormat = desc.depth_format,
    };
    const VkGraphicsPipelineCreateInfo pipeline_info = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &rendering,
        .stageCount = desc.depth_only ? 1u : 2u,
        .pStages = stages,
        .pVertexInputState = &vertex_input,
        .pInputAssemblyState = &input_assembly,
        .pViewportState = &viewport,
        .pRasterizationState = &rasterization,
        .pMultisampleState = &multisample,
        .pDepthStencilState = &depth,
        .pColorBlendState = &blend,
        .pDynamicState = &dynamic,
        .layout = desc.layout,
    };
    const VkResult result = vkCreateGraphicsPipelines(gpu.device, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &out);
    // book-end: pipeline-state

    // The pipeline keeps what it needs; the modules can go.
    vkDestroyShaderModule(gpu.device, module, nullptr);
    vkDestroyShaderModule(gpu.device, other, nullptr);
    if (result != VK_SUCCESS) {
        log_error("cannot create a pipeline from '{}' (VkResult {})", desc.shader_file, static_cast<int>(result));
        return false;
    }
    return true;
}

bool graphics_pipeline_create(Gpu& gpu, const GraphicsPipelineDesc& desc, VkPipeline& out)
{
    if (!gpu.pipelines) return make(gpu, desc, out);
    // The description may be gone by then, and the lists it points to as well.
    std::vector<VkFormat> formats(desc.color_formats.begin(), desc.color_formats.end());
    std::vector<VkVertexInputAttributeDescription> attributes(desc.vertex.attributes.begin(), desc.vertex.attributes.end());
    gpu.pipelines->add([=, &gpu, &out, formats = std::move(formats), attributes = std::move(attributes)] {
        GraphicsPipelineDesc own = desc;
        own.color_formats = formats;
        own.vertex.attributes = attributes;
        return make(gpu, own, out);
    }, false);
    return true;
}
