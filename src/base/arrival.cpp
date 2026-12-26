#include "base/arrival.h"

#include "base/roundness.h"

#include <algorithm>
#include <bit>
#include <format>
#include <map>
#include <utility>

namespace {

// All that stands in the file, in its place there, one part for each material.
ModelData one_mesh(const ModelData& model)
{
    ModelData out;
    std::map<uint32_t, std::vector<const Instance*>> by_material;
    for (const Instance& instance : model.instances) by_material[model.primitives[instance.primitive].material].push_back(&instance);
    for (const auto& [material, instances] : by_material) {
        Primitive part = {.first_index = static_cast<uint32_t>(out.indices.size()), .first_vertex = static_cast<uint32_t>(out.vertices.size()), .material = static_cast<uint32_t>(out.materials.size()),
                          .min = glm::vec3(1e30f), .max = glm::vec3(-1e30f)};
        for (const Instance* instance : instances) {
            const Primitive& p = model.primitives[instance->primitive];
            const glm::mat3 linear(instance->world);
            const bool mirrored = is_mirrored(instance->world);
            const float side = mirrored ? -1.0f : 1.0f;
            // Exists for flattened things too, as in gpu_instance and compact_triangles.
            const glm::mat3 normal(glm::cross(linear[1], linear[2]) * side, glm::cross(linear[2], linear[0]) * side, glm::cross(linear[0], linear[1]) * side);
            const auto before = static_cast<uint32_t>(out.vertices.size()) - part.first_vertex;
            const auto unit = [](glm::vec3 v, glm::vec3 otherwise) { const float length = glm::length(v); return length > 0 && length < 1e30f ? v / length : otherwise; };
            for (uint32_t i = 0; i < p.vertex_count; ++i) {
                ModelVertex v = model.vertices[p.first_vertex + i];
                v.position = instance->world * glm::vec4(v.position, 1.0f);
                v.normal = unit(normal * v.normal, v.normal);
                v.tangent = glm::vec4(unit(linear * glm::vec3(v.tangent), glm::vec3(v.tangent)), v.tangent.w * side);
                part.min = glm::min(part.min, v.position), part.max = glm::max(part.max, v.position);
                out.vertices.push_back(v);
            }
            for (uint32_t i = 0; i + 2 < p.index_count; i += 3) {
                const uint32_t* t = &model.indices[p.first_index + i];
                // A mirror turns front and back around.
                for (const uint32_t k : {t[0], mirrored ? t[2] : t[1], mirrored ? t[1] : t[2]}) out.indices.push_back(before + k);
            }
        }
        part.index_count = static_cast<uint32_t>(out.indices.size()) - part.first_index;
        part.vertex_count = static_cast<uint32_t>(out.vertices.size()) - part.first_vertex;
        if (part.index_count == 0) continue;
        out.materials.push_back(model.materials[material]);
        if (may_be_coarse(out.materials.back())) part.rise = coarse_rise({&out.vertices[part.first_vertex], part.vertex_count}, {&out.indices[part.first_index], part.index_count});
        out.primitives.push_back(part);
    }
    out.meshes = {{0, static_cast<uint32_t>(out.primitives.size())}};
    out.nodes = {{.mesh = 0}};
    model_moving_last(out);
    return out;
}

}   // namespace

std::string arrival_from(ModelData&& model, Arrival& out)
{
    out = {};
    if (!model.skins.empty() || !model.skinned.empty()) return "a mesh with joints belongs to one body";
    if (model.moving_instances > 0) return "something moves in it";
    if (model.instances.size() > kMaxCompactTriangles) return "too much stands in it";
    uint64_t triangles = 0;
    for (const Instance& instance : model.instances) {
        const Primitive& p = model.primitives[instance.primitive];
        const MaterialData& m = model.materials[p.material];
        if (m.pane > 0 || m.clear > 0) return "glass and water cannot arrive yet";
        triangles += p.index_count / 3;
    }
    for (const MeshRange& mesh : model.meshes) if (mesh.windy != Windy::No && mesh.primitive_count > 0) return "wind would bend it, and that has to be known when the scene is loaded";
    if (triangles == 0) return "nothing in it can be seen";
    if (triangles > kMaxCompactTriangles) return std::format("{} triangles are too many", triangles);

    std::vector<TextureData> textures = std::move(model.textures);
    std::vector<UncompressedTexture> uncompressed = std::move(model.uncompressed);
    out.data = one_mesh(model);
    model = {};                                 // the memory is wanted for the rest
    out.data.textures = std::move(textures), out.data.uncompressed = std::move(uncompressed);
    if (out.data.primitives.empty()) return "nothing in it can be seen";
    if (!vertices_pack(out.data, out.packed)) return "its vertices cannot be numbered";
    if (std::string problem = vertices_problem(out.data, out.packed); !problem.empty()) return problem;
    // Once, as it is in the file: whoever stands somewhere brings a matrix.
    CompactTriangles compact;
    if (!compact_triangles(out.data, compact, ShareTriangles::Always)) return "it has too many triangles";
    if (std::string problem = compact_triangles_problem(out.data, compact); !problem.empty()) return problem;
    out.triangles = std::move(compact.triangles);
    out.first_triangle = std::move(compact.first);
    for (const Instance& instance : out.data.instances) {
        out.rows.push_back(gpu_instance(out.data, out.packed, instance));
        out.rises.push_back(rise_of(out.data, instance.primitive));
    }
    out.draws = model_draws(out.data);
    std::ranges::sort(out.draws, {}, &ModelDraw::instance);
    if (!accel_plan(out.data, out.plan) || out.plan.meshes.size() != 1 || out.plan.instances.size() != 1 || out.plan.meshes[0].baked) return "no structure can be made of it";
    return {};
}

std::string arrival_read(const std::filesystem::path& file, const PictureSettings& pictures, Arrival& out)
{
    ModelData model;
    if (!model_load(file, model, pictures)) return "it cannot be read";         // the log says why
    return arrival_from(std::move(model), out);
}

ArrivalRoom arrival_needs(const Arrival& a)
{
    const auto vertices = static_cast<uint32_t>(a.data.vertices.size());
    return {.vertices = vertices, .attributes = static_cast<uint32_t>(a.packed.words.size()) - vertices * kPositionWords, .indices = static_cast<uint32_t>(a.data.indices.size()),
            .triangles = static_cast<uint32_t>(a.triangles.size()), .materials = static_cast<uint32_t>(a.data.materials.size())};
}

void arrival_shift(Arrival& a, const ArrivalRoom& to)
{
    const auto positions = static_cast<uint32_t>(a.data.vertices.size()) * kPositionWords;      // of its own; attributes come behind them in `packed`, but lie elsewhere on the card
    for (Primitive& p : a.data.primitives) p.first_index += to.indices, p.first_vertex += to.vertices, p.material += to.materials;
    for (PackedPart& part : a.packed.parts) part.first_attribute = part.first_attribute - positions + to.attributes;
    for (GpuInstance& row : a.rows) {
        row.first_index += to.indices, row.first_vertex += to.vertices, row.first_attribute = row.first_attribute - positions + to.attributes;
        row.material_flags += to.materials;     // the lower bits are its number
    }
    for (ModelDraw& draw : a.draws) draw.first_index += to.indices, draw.material += to.materials;
    for (AccelPart& part : a.plan.meshes[0].parts) part.first_index += to.indices, part.first_vertex += to.vertices;
    for (uint32_t& first : a.first_triangle) first += to.triangles;
    for (CompactTriangle& t : a.triangles) t.uv2_density_material.w += to.materials;
}
