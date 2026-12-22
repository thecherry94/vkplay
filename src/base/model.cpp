#include "base/model.h"

#include "base/compact_triangles.h"

#include "base/log.h"

#include <algorithm>

namespace {

VkSamplerAddressMode address_mode(SamplerDesc::Wrap wrap)
{
    switch (wrap) {
    case SamplerDesc::Wrap::Clamp: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    case SamplerDesc::Wrap::Mirror: return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
    default: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
    }
}

// Table numbers of all textures, in order.
bool upload_textures(Gpu& gpu, const ModelData& data, TextureTable& table, Model& out, std::vector<uint32_t>& numbers)
{
    std::vector<SamplerDesc> descs;
    for (const TextureData& texture : data.textures) {
        auto it = std::find(descs.begin(), descs.end(), texture.sampler);
        if (it == descs.end()) {
            VkSampler sampler = VK_NULL_HANDLE;
            if (!sampler_create(gpu, sampler, address_mode(texture.sampler.u), address_mode(texture.sampler.v),
                                texture.sampler.nearest)) {
                return false;
            }
            out.samplers.push_back(sampler);
            it = descs.insert(descs.end(), texture.sampler);
        }
        GpuImage image;
        if (!texture_create(gpu, texture.rgba.data(), texture.width, texture.height, image, texture.srgb)) return false;
        out.textures.push_back(image);
        numbers.push_back(texture_table_add(gpu, table, image.view, out.samplers[it - descs.begin()]));
        if (numbers.back() == UINT32_MAX) return false;
    }
    return true;
}

}   // namespace

bool is_mirrored(const glm::mat4& world)
{
    return glm::determinant(glm::mat3(world)) < 0.0f;
}

std::vector<GpuMaterial> gpu_materials(const ModelData& data, const std::vector<uint32_t>& numbers)
{
    const auto number = [&](int texture) { return texture < 0 ? 0u : numbers[static_cast<size_t>(texture)]; };
    std::vector<GpuMaterial> materials;
    for (const MaterialData& m : data.materials) {
        materials.push_back({
            .base_color = m.base_color,
            .emissive_metallic = glm::vec4(m.emissive, m.metallic),
            .params = {m.roughness, m.normal_scale, m.occlusion_strength, m.alpha_mask ? m.alpha_cutoff : 0.0f},
            .textures = {number(m.tex_base_color), number(m.tex_metal_rough), number(m.tex_normal), number(m.tex_occlusion)},
            .more = {number(m.tex_emissive), pack_texture_sizes(data, m), 0, 0},
        });
    }
    return materials;
}

GpuInstance gpu_instance(const ModelData& data, const Instance& instance)
{
    const Primitive& p = data.primitives[instance.primitive];
    const MaterialData& material = data.materials[p.material];
    const glm::mat3 linear(instance.world);
    const bool mirrored = is_mirrored(instance.world);
    // The cofactor matrix: the inverse transpose times the determinant.
    // The shader normalises, so the factor does not matter, only its
    // sign; and unlike the inverse it exists for an object flattened to
    // a plane.
    const float sign = mirrored ? -1.0f : 1.0f;
    const glm::mat3 normal(glm::cross(linear[1], linear[2]) * sign, glm::cross(linear[2], linear[0]) * sign,
                           glm::cross(linear[0], linear[1]) * sign);
    const uint32_t flags = (material.alpha_mask ? kInstanceMasked : 0u) | (material.double_sided ? kInstanceDoubleSided : 0u) |
                           (mirrored ? kInstanceMirrored : 0u);
    return {instance.world, glm::mat4(normal), {p.first_index, p.first_vertex, p.material, flags}};
}

bool model_upload(Gpu& gpu, const ModelData& data, TextureTable& table, Model& out)
{
    std::vector<uint32_t> numbers;
    if (!upload_textures(gpu, data, table, out, numbers)) return false;
    const std::vector<GpuMaterial> materials = gpu_materials(data, numbers);

    std::vector<GpuInstance> instances;
    out.min = glm::vec3(1e30f);
    out.max = glm::vec3(-1e30f);
    for (const Instance& instance : data.instances) {
        const Primitive& p = data.primitives[instance.primitive];
        ModelDraw draw = {
            .first_index = p.first_index,
            .index_count = p.index_count,
            .first_vertex = p.first_vertex,
            .instance = static_cast<uint32_t>(instances.size()),
            .material = p.material,
            .masked = data.materials[p.material].alpha_mask,
            .double_sided = data.materials[p.material].double_sided,
            .mirrored = is_mirrored(instance.world),
            .min = glm::vec3(1e30f),
            .max = glm::vec3(-1e30f),
        };
        for (int corner = 0; corner < 8; ++corner) {
            const glm::vec3 local = {corner & 1 ? p.max.x : p.min.x, corner & 2 ? p.max.y : p.min.y,
                                     corner & 4 ? p.max.z : p.min.z};
            const glm::vec3 world = instance.world * glm::vec4(local, 1.0f);
            draw.min = glm::min(draw.min, world);
            draw.max = glm::max(draw.max, world);
        }
        out.min = glm::min(out.min, draw.min);
        out.max = glm::max(out.max, draw.max);
        out.draws.push_back(draw);
        instances.push_back(gpu_instance(data, instance));
    }
    std::stable_partition(out.draws.begin(), out.draws.end(), [](const ModelDraw& d) { return !d.masked; });

    const VkBufferUsageFlags shader = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    const VkBufferUsageFlags geometry = shader | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR;
    const auto upload = [&](const auto& items, VkBufferUsageFlags usage, GpuBuffer& buffer) {
        return buffer_create_with_data(gpu, usage, items.data(), items.size() * sizeof(items[0]), buffer);
    };
    return upload(data.vertices, geometry, out.vertices) &&
           upload(data.indices, geometry | VK_BUFFER_USAGE_INDEX_BUFFER_BIT, out.indices) &&
           upload(materials, shader, out.materials) && upload(instances, shader, out.instances);
}

void model_destroy(Gpu& gpu, Model& model)
{
    for (GpuBuffer* buffer : {&model.vertices, &model.indices, &model.materials, &model.instances}) buffer_destroy(gpu, *buffer);
    for (GpuImage& image : model.textures) image_destroy(gpu, image);
    for (VkSampler sampler : model.samplers) vkDestroySampler(gpu.device, sampler, nullptr);
    model = {};
}
