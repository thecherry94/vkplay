#include "base/model.h"

#include "base/compact_triangles.h"
#include "base/log.h"
#include "base/roundness.h"
#include "base/upload.h"

#include <glm/gtc/packing.hpp>

#include <algorithm>
#include <chrono>
#include <format>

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
bool upload_textures(Gpu& gpu, Uploader& uploader, const ModelData& data, TextureTable& table, Model& out,
                     std::vector<uint32_t>& numbers)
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
        const bool uploaded = texture.baked.levels.empty()
            ? upload_texture(uploader, texture_bake({texture.rgba.data(), texture.width, texture.height}, texture.srgb, {}, {}, false), image)
            : upload_texture(uploader, texture.baked, image);
        out.textures.push_back(image);   // also a half-finished one, so that it is destroyed
        if (!uploaded) return false;
        numbers.push_back(texture_table_add(gpu, table, image.view, out.samplers[it - descs.begin()]));
        if (numbers.back() == UINT32_MAX) return false;
        out.texture_places.push_back({numbers.back(), out.samplers[static_cast<size_t>(it - descs.begin())]});
    }
    return true;
}

}   // namespace

bool is_mirrored(const glm::mat4& world)
{
    return glm::determinant(glm::mat3(world)) < 0.0f;
}

void world_box(const glm::mat4& world, glm::vec3 min, glm::vec3 max, glm::vec3& out_min, glm::vec3& out_max)
{
    out_min = glm::vec3(1e30f);
    out_max = glm::vec3(-1e30f);
    for (int corner = 0; corner < 8; ++corner) {
        const glm::vec3 local = {corner & 1 ? max.x : min.x, corner & 2 ? max.y : min.y, corner & 4 ? max.z : min.z};
        const glm::vec3 there = world * glm::vec4(local, 1.0f);
        out_min = glm::min(out_min, there);
        out_max = glm::max(out_max, there);
    }
}

std::vector<ModelDraw> model_draws(const ModelData& data)
{
    std::vector<ModelDraw> draws;
    std::vector<float> sways(data.instances.size(), 0.0f);
    for (const NodeData& node : data.nodes) std::fill_n(sways.begin() + node.first_instance, data.meshes[node.mesh].primitive_count, node.sways);
    for (const Instance& instance : data.instances) {
        const Primitive& p = data.primitives[instance.primitive];
        ModelDraw draw = {
            .first_index = p.first_index,
            .index_count = p.index_count,
            .instance = static_cast<uint32_t>(draws.size()),
            .material = p.material,
            .masked = data.materials[p.material].alpha_mask,
            .double_sided = data.materials[p.material].double_sided,
            .mirrored = is_mirrored(instance.world),
            .pane = data.materials[p.material].pane > 0.0f,
            .clear = data.materials[p.material].clear > 0.0f,
            .hidden = instance.reserved,
        };
        world_box(instance.world, p.min, p.max, draw.min, draw.max);
        if (const float gives = sways[draws.size()]; gives > 0) {           // room for where the wind takes it
            const glm::vec3 reach(sway_reach(gives, draw.max.y - draw.min.y));
            draw.min -= reach, draw.max += reach;
        }
        draws.push_back(draw);
    }
    // Parts with holes last: they are slower, and by then more of them is hidden.
    // But first of all what stands still: it leaves the image `moved` of the
    // G-buffer alone, so nothing may be in there yet where it covers something.
    const size_t first_moving = data.instances.size() - data.moving_instances - data.swaying_instances;
    std::stable_partition(draws.begin(), draws.end(), [](const ModelDraw& d) { return !d.masked; });
    std::stable_partition(draws.begin(), draws.end(), [&](const ModelDraw& d) { return d.instance < first_moving; });
    return draws;
}

bool model_has_panes(const ModelData& data)
{
    return std::ranges::any_of(data.instances, [&](const Instance& i) { return data.materials[data.primitives[i.primitive].material].pane > 0.0f; });
}

bool model_has_clear(const ModelData& data)
{
    return std::ranges::any_of(data.instances, [&](const Instance& i) { return data.materials[data.primitives[i.primitive].material].clear > 0.0f; });
}

Leafy model_leaves(const ModelData& data)
{
    Leafy most = kNoLeaves;
    for (const Instance& i : data.instances) {
        const MaterialData& m = data.materials[data.primitives[i.primitive].material];
        if (m.leaf > 0.0f) return kLeaves;
        if (m.bare) most = kOnlyBare;
    }
    return most;
}

float gpu_leaf(const MaterialData& m)
{
    if (!(m.leaf > 0.0f) && !m.bare) return 0.0f;
    return -(0.25f * std::clamp(m.leaf, 0.0f, 1.0f) + (m.bare ? 0.625f : 0.125f));
}

std::vector<GpuMaterial> gpu_materials(const ModelData& data, const std::vector<uint32_t>& numbers)
{
    const auto number = [&](int texture) {
        return texture < 0 ? uint16_t{0} : static_cast<uint16_t>(numbers[static_cast<size_t>(texture)]);
    };
    std::vector<GpuMaterial> materials;
    for (const MaterialData& m : data.materials) {
        // "alpha factor * texture < cutoff" needs one number, not two. With a
        // factor of 0 everything is a hole.
        float cutoff = 0.0f;
        if (m.alpha_mask && m.alpha_cutoff > 0.0f) cutoff = m.base_color.a > 0.0f ? m.alpha_cutoff / m.base_color.a : 1e30f;
        const glm::vec3 glow = gpu_leaf(m) < 0.0f ? m.leaf_tint : m.emissive;
        materials.push_back({
            .base_color = {m.base_color.r, m.base_color.g, m.base_color.b},
            .alpha_cutoff = cutoff,
            .emissive = {glow.r, glow.g, glow.b},
            .normal_scale = m.normal_scale,
            .metallic = m.pane > 0.0f ? -m.pane : m.clear > 0.0f ? -m.clear : gpu_leaf(m) < 0.0f ? gpu_leaf(m) : m.metallic,
            .roughness = m.roughness,
            .occlusion_strength = m.occlusion_strength,
            .tex_base_color = number(m.tex_base_color),
            .tex_metal_rough = number(m.tex_metal_rough),
            .tex_normal = number(m.tex_normal),
            .tex_occlusion = number(m.tex_occlusion),
            .tex_emissive = number(m.tex_emissive),
            .porosity = static_cast<uint8_t>(std::lround(std::clamp(m.porosity, 0.0f, 1.0f) * 255.0f)),
            .grain = m.sheltered ? kSheltered : static_cast<uint8_t>(std::min(std::lround(std::clamp(m.grain / kCoarsestGrain, 0.0f, 1.0f) * 255.0f), 254l)),
            .texture_sizes = pack_texture_sizes(data, m),
        });
    }
    return materials;
}

std::vector<uint32_t> motion_flags(const ModelData& data)
{
    // The order of ModelData: what stands still, what sways, what moves in one piece, what bends.
    std::vector<uint32_t> flags(data.instances.size(), 0);
    std::fill(flags.end() - data.moving_instances - data.swaying_instances, flags.end(), uint32_t{kInstanceMoves});
    std::fill(flags.end() - static_cast<ptrdiff_t>(data.skinned.size()), flags.end(), uint32_t{kInstanceBends});
    for (const NodeData& node : data.nodes) {
        const MeshRange& mesh = data.meshes[node.mesh];
        if (bends(mesh.windy)) std::fill_n(flags.begin() + node.first_instance, mesh.primitive_count, uint32_t{kInstanceBends});
    }
    return flags;
}

GpuInstance gpu_instance(const ModelData& data, const PackedVertices& packed, const Instance& instance, uint32_t more_flags)
{
    const Primitive& p = data.primitives[instance.primitive];
    const PackedPart& part = packed.parts[instance.primitive];
    const MaterialData& material = data.materials[p.material];
    const uint32_t flags = (material.alpha_mask ? kInstanceMasked : 0u) | (material.double_sided ? kInstanceDoubleSided : 0u) |
                           (is_mirrored(instance.world) ? kInstanceMirrored : 0u) | (part.wide_uv ? kInstanceWideUv : 0u) | more_flags |
                           (material.pane > 0.0f ? kInstancePane : 0u) | (material.clear > 0.0f ? kInstanceClear : 0u);
    const glm::mat4 rows = glm::transpose(instance.world);
    return {
        .world = {rows[0], rows[1], rows[2]},
        .first_index = p.first_index,
        .first_vertex = p.first_vertex,
        .first_attribute = part.first_attribute,
        .material_flags = p.material | (is_coarse(data, instance) ? kCoarseMesh : 0u) | flags << 24,
        .uv_offset = part.uv_offset,
        .uv_step = part.uv_step,
    };
}

// book-begin: scene-data-problem
std::string scene_data_problem(const ModelData& data, const PackedVertices& packed, const std::vector<GpuMaterial>& materials,
                               const std::vector<GpuInstance>& instances, uint32_t texture_count)
{
    if (std::string problem = vertices_problem(data, packed); !problem.empty()) return problem;
    if (materials.size() != data.materials.size() || materials.size() > kCoarseMesh) return "materials are missing or too many";
    for (size_t i = 0; i < materials.size(); ++i) {
        const GpuMaterial& m = materials[i];
        for (uint16_t texture : {m.tex_base_color, m.tex_metal_rough, m.tex_normal, m.tex_occlusion, m.tex_emissive}) {
            if (texture >= texture_count) return std::format("material {}: a texture that does not exist", i);
        }
    }
    if (instances.size() != data.instances.size()) return "objects are missing";
    for (size_t i = 0; i < instances.size(); ++i) {
        const GpuInstance& s = instances[i];
        const auto bad = [&](const char* what) { return std::format("object {}: {}", i, what); };
        if (data.instances[i].primitive >= data.primitives.size()) return bad("a part of a mesh that does not exist");
        // vertices_problem has followed these three for every primitive.
        const Primitive& p = data.primitives[data.instances[i].primitive];
        const PackedPart& part = packed.parts[data.instances[i].primitive];
        if (s.first_index != p.first_index || s.first_vertex != p.first_vertex || s.first_attribute != part.first_attribute) {
            return bad("points at another object's vertices");
        }
        if (((s.material_flags >> 24 & kInstanceWideUv) != 0) != part.wide_uv) return bad("a wrong size of its vertices");
        if ((s.material_flags & (kCoarseMesh - 1)) >= materials.size()) return bad("a material that does not exist");
    }
    return {};
}
// book-end: scene-data-problem

bool model_upload(Gpu& gpu, const ModelData& data, TextureTable& table, Model& out)
{
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    PackedVertices packed;
    if (!vertices_pack(data, packed)) return false;
    out.position_bytes = data.vertices.size() * kPositionBytes;

    std::vector<GpuInstance> instances;
    out.min = glm::vec3(1e30f);
    out.max = glm::vec3(-1e30f);
    out.draws = model_draws(data);
    for (const ModelDraw& draw : out.draws) {
        if (draw.hidden) continue;
        out.min = glm::min(out.min, draw.min);
        out.max = glm::max(out.max, draw.max);
    }
    const std::vector<uint32_t> flags = motion_flags(data);
    for (size_t i = 0; i < data.instances.size(); ++i) instances.push_back(gpu_instance(data, packed, data.instances[i], flags[i]));
    for (size_t i = 0; i < instances.size(); ++i) if (data.instances[i].reserved) out.reserved.push_back(instances[i]);
    const auto packed_at = Clock::now();

    // book-begin: upload
    Uploader uploader;
    std::vector<uint32_t> numbers;
    std::vector<GpuMaterial> materials;
    bool ok = uploader_create(gpu, uploader) && upload_textures(gpu, uploader, data, table, out, numbers);
    if (ok) {
        materials = gpu_materials(data, numbers);
        const std::string problem = scene_data_problem(data, packed, materials, instances, table.count);
        if (!problem.empty()) log_error("the model is not uploaded: {}", problem);
        ok = problem.empty();
    }
    std::vector<uint32_t> rest;
    if (ok && !data.skinned.empty()) {
        VkPhysicalDeviceProperties limits;
        vkGetPhysicalDeviceProperties(gpu.physical, &limits);
        uint32_t joints = 0;
        for (const SkinData& skin : data.skins) joints += static_cast<uint32_t>(skin.joints.size());
        rest = skin_pack(data);
        out.skins = skin_jobs(data, packed);
        const std::string problem = skin_problem(data, packed, rest, out.skins, joints, limits.limits.maxComputeWorkGroupCount[0]);
        if (!problem.empty()) log_error("the model is not uploaded: {}", problem);
        ok = problem.empty();
    }
    if (ok && data.swaying_instances > 0) {
        out.sway = sway_tables(data, packed);
        const std::string problem = sway_problem(data, packed, out.sway);
        if (!problem.empty()) log_error("the model is not uploaded: {}", problem);
        ok = problem.empty();
    }
    if (data.moving_instances + data.swaying_instances > 0) {
        out.moving.assign(instances.end() - data.moving_instances, instances.end());
        const size_t room = size_t{data.moving_instances + data.swaying_instances} * sizeof(GpuMovement);     // behind them, still zero: nothing has moved
        instances.resize(instances.size() + (room + sizeof(GpuInstance) - 1) / sizeof(GpuInstance));
    }
    const VkBufferUsageFlags shader = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    const VkBufferUsageFlags geometry = shader | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR;
    const auto upload = [&](const auto& items, VkBufferUsageFlags usage, GpuBuffer& buffer, uint64_t room = 0) {
        return upload_buffer(uploader, usage, {reinterpret_cast<const uint8_t*>(items.data()), items.size() * sizeof(items[0])}, buffer, room * sizeof(items[0]));
    };
    // Room behind what is there. A vertex is found at three times its number, whatever lies before it.
    const auto first_vertex = static_cast<uint32_t>((packed.words.size() + kPositionWords - 1) / kPositionWords);
    out.first_free = {.vertices = first_vertex, .attributes = (first_vertex + data.room.vertices) * kPositionWords, .indices = static_cast<uint32_t>(data.indices.size()), .materials = static_cast<uint32_t>(materials.size())};
    const uint64_t more_words = data.room.vertices > 0 ? uint64_t{out.first_free.attributes} + data.room.attributes - packed.words.size() : 0;
    if (ok && more_words + packed.words.size() > UINT32_MAX) {
        log_error("the model is not uploaded: too much room is wanted for vertices");
        ok = false;
    }
    ok = ok && upload(packed.words, geometry, out.vertices, more_words) &&
         upload(data.indices, geometry | VK_BUFFER_USAGE_INDEX_BUFFER_BIT, out.indices, data.room.indices) &&
         upload(materials, shader, out.materials, data.room.materials) && upload(instances, shader, out.instances) &&
         (rest.empty() || upload(rest, shader, out.rest));
    ok = uploader_finish(uploader) && ok;   // in any case
    // book-end: upload
    if (!ok) return false;

    const auto ms = [](auto from, auto to) { return std::chrono::duration<double, std::milli>(to - from).count(); };
    const auto mib = [](VkDeviceSize bytes) { return static_cast<double>(bytes) / (1024.0 * 1024.0); };
    log_info("scene data on the GPU: vertices {:.2f} MiB ({:.2f} of it positions), indices {:.2f} MiB, {} materials and {} objects "
             "{:.1f} KiB, {:.1f} MiB uploaded in {} submissions; {:.0f} ms packing, {:.0f} ms uploading",
             mib(out.vertices.size), mib(out.position_bytes), mib(out.indices.size), materials.size(), data.instances.size(),
             static_cast<double>(out.materials.size + out.instances.size) / 1024.0, mib(uploader.bytes), uploader.submits,
             ms(start, packed_at), ms(packed_at, Clock::now()));
    return true;
}

KnownTextures textures_known(const ModelData& data, const Model& model)
{
    KnownTextures known;
    const auto add = [&](const std::string& name, size_t i) {
        const TextureData& t = data.textures[i];
        if (!name.empty() && i < model.texture_places.size()) known.try_emplace(name, KnownTexture{model.texture_places[i].number, t.width, t.height, t.sampler});
    };
    for (size_t i = 0; i < data.textures.size(); ++i) add(data.textures[i].cached, i);
    for (const UncompressedTexture& t : data.uncompressed) add(t.key, t.number);        // they are exchanged for smaller ones under the same number
    return known;
}

void model_destroy(Gpu& gpu, Model& model)
{
    for (GpuBuffer* buffer : {&model.vertices, &model.indices, &model.materials, &model.instances, &model.rest}) buffer_destroy(gpu, *buffer);
    for (GpuImage& image : model.textures) image_destroy(gpu, image);
    for (VkSampler sampler : model.samplers) vkDestroySampler(gpu.device, sampler, nullptr);
    model = {};
}
