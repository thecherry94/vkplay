// Triangles: from the numbers in a file to vertices with all that shaders ask for. First every primitive is noted down, one after the
// other, since names, limits and warnings go by their order. Then all are read and completed side by side.
#include "base/gltf_loader.h"

#include "base/roundness.h"
#include "base/share_work.h"
#include "base/tangents.h"

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <numeric>

namespace {

const cgltf_accessor* find_attribute(const cgltf_primitive& primitive, cgltf_attribute_type type, int set = 0)
{
    for (size_t i = 0; i < primitive.attributes_count; ++i) {
        if (primitive.attributes[i].type == type && primitive.attributes[i].index == set) return primitive.attributes[i].data;
    }
    return nullptr;
}

// Panes and clear bodies are meshes of their own, behind the rest of the mesh.
enum Kind : size_t { kSolid, kPane, kClear, kKinds };

// A primitive on its way from the file into the model.
struct Part {
    const cgltf_primitive* source = nullptr;
    const MaterialUse* use = nullptr;
    std::vector<ModelVertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<SkinWeights> skin;          // of each vertex in the file, if there is a skin,
    std::vector<uint32_t> of_file;          // and which of those each corner had
    uint32_t material = 0;
    std::string mesh_name;
    size_t corners = 0;                     // of its triangles, as the file says
    bool has_normals = false, has_tangents = false;
    uint64_t budget = 0;                    // for exact tangents
    bool averaged = false;                  // they were too expensive
    uint32_t zero_area = 0;
};

struct Geometry {
    GltfReading& in;
    const std::vector<MaterialUse>& uses;
    std::vector<Part> parts;
    size_t vertices = 0, indices = 0;       // of all parts so far
    std::map<std::pair<uint32_t, std::array<float, 4>>, uint32_t> tinted;   // copies of materials with a vertex colour

    // One after the other,
    std::string note_mesh(const cgltf_mesh& mesh, bool skinned, std::array<MeshRange, kKinds>& ranges);
    uint32_t marks_of(const std::string& extras, const std::string& mesh_name);
    std::string note_primitive(const cgltf_primitive& source, const std::string& mesh_name, bool skinned);
    std::string material_of(const cgltf_primitive& source, const std::string& mesh_name, uint32_t& material);
    std::string weights_of(const cgltf_primitive& source, const std::string& mesh_name, std::vector<SkinWeights>& of);
    // and side by side.
    std::string read_all();
    std::string append_all(std::vector<SkinWeights>& weights);

    uint32_t material_number(const cgltf_primitive& source) const { return static_cast<uint32_t>(source.material ? cgltf_material_index(in.data.get(), source.material) : in.data->materials_count); }
    Kind kind_of(const cgltf_primitive& source) const
    {
        const MaterialData& m = in.out.materials[material_number(source)];
        return m.pane > 0.0f ? kPane : m.clear > 0.0f ? kClear : kSolid;
    }
    // Only a normal map makes them worth their time and the vertices they may add.
    bool wants_exact_tangents(const Part& part) const { return !(part.has_tangents && part.has_normals) && in.out.materials[part.material].tex_normal >= 0; }
};

// ---- One after the other ------------------------------------------------------------------

// What a mesh says about wind, and about the marks it leaves. cgltf copies the "extras" of everything but meshes; of those it only tells where they are.
std::string extras_of(const cgltf_data& data, const cgltf_mesh& mesh)
{
    const size_t begin = mesh.extras.start_offset, end = mesh.extras.end_offset;
    return data.json && begin < end && end <= data.json_size ? std::string(data.json + begin, end - begin) : std::string();
}
Windy windy_of(const std::string& extras)
{
    const float windy = gltf_extra(extras.c_str(), "\"windy\"", 0.0f);
    return windy == 1.0f ? Windy::Grass : windy == 2.0f ? Windy::Tree : windy == 3.0f ? Windy::Conifer : Windy::No;
}

uint32_t Geometry::marks_of(const std::string& extras, const std::string& mesh_name)
{
    constexpr size_t kNumbers = 6;
    std::array<float, kNumbers * kMostMeshMarks> n;
    const size_t numbers = gltf_extra_list(extras.c_str(), "\"marks\"", n);
    uint32_t count = 0;
    for (size_t i = 0; i + kNumbers <= numbers; i += kNumbers) {
        const MeshMark mark = {.at = {n[i], n[i + 1], n[i + 2]}, .half_wide = n[i + 3], .length = n[i + 4], .rust = std::clamp(n[i + 5], 0.0f, 1.0f)};
        if (!(mark.half_wide > 0.0f && mark.half_wide <= 20.0f && mark.length > 0.0f && mark.length <= 20.0f)) continue;
        in.out.marks.push_back(mark);
        ++count;
    }
    if (count * kNumbers != numbers) in.warnings.add("marks that a mesh leaves on a wall are six numbers each, among them two sizes up to 20 m; others are ignored", mesh_name.c_str());
    return count;
}

std::string Geometry::note_mesh(const cgltf_mesh& mesh, bool skinned, std::array<MeshRange, kKinds>& ranges)
{
    const std::string name = printable(mesh.name);
    std::vector<const cgltf_primitive*> sources(mesh.primitives_count);
    for (size_t i = 0; i < sources.size(); ++i) sources[i] = &mesh.primitives[i];
    std::ranges::stable_sort(sources, {}, [&](const cgltf_primitive* p) { return kind_of(*p); });
    ranges[kSolid].first_primitive = static_cast<uint32_t>(parts.size());
    const std::string extras = extras_of(*in.data, mesh);
    ranges[kSolid].windy = windy_of(extras);                    // glass does not bend
    ranges[kSolid].first_mark = static_cast<uint32_t>(in.out.marks.size());
    ranges[kSolid].mark_count = marks_of(extras, name);
    for (const cgltf_primitive* source : sources) {
        const cgltf_accessor* positions = find_attribute(*source, cgltf_attribute_type_position);
        if (source->type != cgltf_primitive_type_triangles || !positions) {
            in.warnings.add("a part of a mesh is not made of triangles and is skipped", name.c_str());
            continue;
        }
        if ((source->indices ? source->indices : positions)->count < 3) continue;
        MeshRange& range = ranges[kind_of(*source)];
        if (range.primitive_count == 0) range.first_primitive = static_cast<uint32_t>(parts.size());
        if (std::string problem = note_primitive(*source, name, skinned); !problem.empty()) return problem;
        ++range.primitive_count;
    }
    return {};
}

// What depends on the order, and whether all of it may be read at all.
std::string Geometry::note_primitive(const cgltf_primitive& source, const std::string& mesh_name, bool skinned)
{
    Part part = {.source = &source, .use = &uses[material_number(source)], .mesh_name = mesh_name};
    if (std::string problem = material_of(source, mesh_name, part.material); !problem.empty()) return problem;
    if (source.indices && (source.indices->is_sparse || !source.indices->buffer_view)) return std::format("mesh '{}' has indices stored in a way that is not supported", mesh_name);
    if (part.use->textured && !find_attribute(source, cgltf_attribute_type_texcoord, part.use->uv.set)) {
        in.warnings.add("a textured part of a mesh lacks the texture coordinates its material asks for", mesh_name.c_str());
    }
    const size_t vertex_count = find_attribute(source, cgltf_attribute_type_position)->count;
    part.corners = (source.indices ? source.indices->count : vertex_count) / 3 * 3;
    part.has_normals = find_attribute(source, cgltf_attribute_type_normal) != nullptr;
    part.has_tangents = find_attribute(source, cgltf_attribute_type_tangent) != nullptr;
    // Several primitives may share their vertices, so a small file could ask for any amount.
    vertices += part.has_normals ? vertex_count : part.corners;
    indices += part.corners;
    if (vertex_count > kMaxVertices || vertices > kMaxVertices || indices > kMaxVertices * 3) return std::format("more than {} vertices", kMaxVertices);
    if (skinned) {
        part.skin.resize(vertex_count);
        if (std::string problem = weights_of(source, mesh_name, part.skin); !problem.empty()) return problem;
    }
    parts.push_back(std::move(part));
    return {};
}

// The number of a primitive's material. If all its vertices have the same
// colour, that is a copy of the material with this colour in it.
std::string Geometry::material_of(const cgltf_primitive& source, const std::string& mesh_name, uint32_t& material)
{
    std::vector<MaterialData>& materials = in.out.materials;
    material = material_number(source);
    const cgltf_accessor* accessor = find_attribute(source, cgltf_attribute_type_color);
    if (!accessor) return {};
    std::vector<float> values;
    const size_t components = accessor->type == cgltf_type_vec4 ? 4 : 3;
    if (std::string problem = gltf_numbers(accessor, components == 4 ? cgltf_type_vec4 : cgltf_type_vec3, values, "a vertex attribute"); !problem.empty()) return problem;
    std::array<float, 4> colour = {1, 1, 1, 1};
    for (size_t i = 0; i < values.size(); ++i) {
        const float value = std::clamp(values[i], 0.0f, 1.0f);
        if (i < components) colour[i] = value;
        if (std::abs(value - colour[i % components]) > 1e-4f) {
            in.warnings.add("vertex colours that differ within one part of a mesh are not supported and ignored", mesh_name.c_str());
            return {};
        }
    }
    if (colour == std::array<float, 4>{1, 1, 1, 1}) return {};
    // Pixels of clear bodies and of leaves carry the number of their material, and cannot carry a large one.
    const MaterialData& own = materials[material];
    if (materials.size() > (own.clear > 0.0f ? kMostClearMaterial : own.leaf > 0.0f || own.bare ? kMostLeafMaterial : UINT32_MAX)) {
        in.warnings.add("vertex colours of leaves and of solid glass are ignored in a file with too many materials", mesh_name.c_str());
        return {};
    }
    const auto [it, added] = tinted.try_emplace({material, colour}, static_cast<uint32_t>(materials.size()));
    if (added) {
        MaterialData m = materials[material];
        m.base_color *= glm::make_vec4(colour.data());
        if (uses[material].unlit) m.emissive *= glm::make_vec3(colour.data());   // where its colour went
        materials.push_back(m);
    }
    material = it->second;
    return {};
}

// On which joints each vertex of the file hangs.
std::string Geometry::weights_of(const cgltf_primitive& source, const std::string& mesh_name, std::vector<SkinWeights>& of)
{
    const cgltf_accessor* joints = find_attribute(source, cgltf_attribute_type_joints);
    const cgltf_accessor* weights = find_attribute(source, cgltf_attribute_type_weights);
    std::vector<float> j_values, w_values;
    if (std::string problem = gltf_numbers(joints, cgltf_type_vec4, j_values, "the joints of a skin"); !problem.empty()) return problem;
    if (std::string problem = gltf_numbers(weights, cgltf_type_vec4, w_values, "the weights of a skin"); !problem.empty()) return problem;
    if (find_attribute(source, cgltf_attribute_type_joints, 1)) {
        in.warnings.add("more than four joints per vertex: the others are ignored", mesh_name.c_str());
    }
    if (!joints || !weights) {
        in.warnings.add("a mesh with a skin says nothing about its joints, all of it hangs on the first", mesh_name.c_str());
        for (SkinWeights& w : of) w.weights[0] = 65535;
        return {};
    }
    bool all = true;
    for (size_t i = 0; i < of.size(); ++i) all = skin_weights(&j_values[i * 4], &w_values[i * 4], of[i]) && all;
    if (!all) in.warnings.add("vertices without usable weights hang on the first joint of their skin", mesh_name.c_str());
    return {};
}

// ---- Side by side ---------------------------------------------------------------------------

// The numbers of a part. Returns why they cannot be had, or nothing.
std::string read_part(Part& part)
{
    const cgltf_primitive& source = *part.source;
    const cgltf_accessor* uvs = find_attribute(source, cgltf_attribute_type_texcoord, part.use->uv.set);
    std::vector<float> p_values, n_values, t_values, uv_values;
    const struct { const cgltf_accessor* from; cgltf_type type; std::vector<float>& to; } wanted[] = {
        {find_attribute(source, cgltf_attribute_type_position), cgltf_type_vec3, p_values}, {find_attribute(source, cgltf_attribute_type_normal), cgltf_type_vec3, n_values},
        {find_attribute(source, cgltf_attribute_type_tangent), cgltf_type_vec4, t_values}, {uvs, cgltf_type_vec2, uv_values}};
    for (const auto& w : wanted) {
        if (std::string problem = gltf_numbers(w.from, w.type, w.to, "a vertex attribute"); !problem.empty()) return problem;
    }

    const size_t vertex_count = p_values.size() / 3;
    std::vector<uint32_t>& indices = part.indices;
    indices.resize(part.corners);
    const size_t all = source.indices ? source.indices->count : vertex_count;      // perhaps one or two that make no triangle
    for (size_t i = 0; i < all; ++i) {
        const size_t index = source.indices ? cgltf_accessor_read_index(source.indices, i) : i;
        if (index >= vertex_count) return std::format("mesh '{}' refers to vertex {} of {}", part.mesh_name, index, vertex_count);
        if (i < indices.size()) indices[i] = static_cast<uint32_t>(index);
    }

    // cgltf_validate has checked that all attributes have the same count.
    std::vector<ModelVertex>& vertices = part.vertices;
    vertices.resize(vertex_count);
    for (size_t i = 0; i < vertex_count; ++i) {
        ModelVertex& v = vertices[i];
        v.position = glm::make_vec3(&p_values[i * 3]);
        if (uvs) {
            const glm::vec2 uv = part.use->uv.transform * glm::vec3(uv_values[i * 2], uv_values[i * 2 + 1], 1.0f);
            if (!(std::abs(uv.x) <= kMaxNumber && std::abs(uv.y) <= kMaxNumber)) return "a texture is moved impossibly far";   // NaN fails too
            v.u = uv.x;
            v.v = uv.y;
        }
        const glm::vec3 n = part.has_normals ? glm::make_vec3(&n_values[i * 3]) : glm::vec3(0, 0, 1);
        v.normal = glm::dot(n, n) > 0.0f ? glm::normalize(n) : glm::vec3(0, 0, 1);
        if (part.has_tangents) v.tangent = glm::make_vec4(&t_values[i * 4]);
    }
    if (!part.skin.empty()) part.of_file = indices;
    return {};
}

// Triangles that cover nothing: two corners in one place, or all three on a
// line as far as a float can tell. They cost a little and show nothing.
uint32_t count_zero_area(const std::vector<ModelVertex>& vertices, const std::vector<uint32_t>& indices)
{
    uint32_t count = 0;
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const glm::dvec3 a = vertices[indices[i]].position, b = vertices[indices[i + 1]].position, c = vertices[indices[i + 2]].position;
        const glm::dvec3 ab = b - a, bc = c - b, ca = a - c, normal = glm::cross(ab, ca);
        const double longest = std::max({glm::dot(ab, ab), glm::dot(bc, bc), glm::dot(ca, ca)});
        if (glm::dot(normal, normal) <= 1e-12 * longest * longest) ++count;
    }
    return count;
}

// Without normals glTF asks for flat shading: every triangle gets its own three
// vertices with the triangle's own normal.
void flatten(std::vector<ModelVertex>& vertices, std::vector<uint32_t>& indices)
{
    std::vector<ModelVertex> flat(indices.size());
    for (size_t i = 0; i < indices.size(); i += 3) {
        for (size_t k = 0; k < 3; ++k) flat[i + k] = vertices[indices[i + k]];
        const glm::vec3 n = glm::cross(flat[i + 1].position - flat[i].position, flat[i + 2].position - flat[i].position);
        const float length = glm::length(n);
        for (size_t k = 0; k < 3; ++k) {
            flat[i + k].normal = length > 0.0f ? n / length : glm::vec3(0, 0, 1);
            indices[i + k] = static_cast<uint32_t>(i + k);
        }
    }
    vertices = std::move(flat);
}

// What a file has left out. Needs nothing but the part itself, so many can be completed at the same time.
void complete_part(Part& part, bool exact_tangents)
{
    std::vector<ModelVertex>& vertices = part.vertices;
    std::vector<uint32_t>& indices = part.indices;
    if (part.has_tangents && part.has_normals) {
        // Files are not always careful; a zero tangent would give NaN.
        for (ModelVertex& v : vertices) {
            v.tangent = glm::vec4(usable_tangent(v.normal, glm::vec3(v.tangent)), v.tangent.w < 0.0f ? -1.0f : 1.0f);
        }
    } else {
        TangentResult result = TangentResult::NoTextureCoordinates;
        if (exact_tangents) result = tangents_mikktspace(vertices, indices, part.budget);
        part.averaged = result == TangentResult::TooExpensive;
        if (result != TangentResult::Done) tangents_average(vertices, indices);
    }
    part.zero_area = count_zero_area(vertices, indices);
    // Vertices may have been split since. Corner by corner it is known where
    // each comes from; one that no triangle uses may hang anywhere.
    if (!part.skin.empty()) {
        std::vector<SkinWeights> split(vertices.size());
        for (SkinWeights& w : split) w.weights[0] = 65535;
        for (size_t i = 0; i < indices.size(); ++i) split[indices[i]] = part.skin[part.of_file[i]];
        part.skin = std::move(split);
    }
}

// book-begin: complete-all
// Nearly all the time that geometry takes goes into reading it and into tangents. The largest parts first, or
// one core would still be busy with the last of them when all others are done.
// Parts are read and completed side by side. What is the same for all of them, budgets and numbers and
// what is said about problems, goes by their order in the file: it must not depend on who is done first.
std::string Geometry::read_all()
{
    std::vector<uint32_t> order(parts.size());
    std::iota(order.begin(), order.end(), 0u);
    std::ranges::stable_sort(order, std::greater<>(), [&](uint32_t i) { return parts[i].corners; });
    const uint32_t count = static_cast<uint32_t>(parts.size());
    std::vector<std::string> problems(count);
    share_work(count, work_threads(), [&](uint32_t i) {
        Part& part = parts[order[i]];
        problems[order[i]] = read_part(part);
        if (!problems[order[i]].empty()) return;
        if (!part.has_normals) flatten(part.vertices, part.indices);
        if (wants_exact_tangents(part)) part.budget = tangents_steps(part.vertices, part.indices);
    });
    for (std::string& problem : problems) if (!problem.empty()) return problem;
    uint64_t left = kTangentBudget;
    for (Part& part : parts) {
        if (part.budget > left) part.budget = 0;
        left -= part.budget;
    }
    share_work(count, work_threads(), [&](uint32_t i) { complete_part(parts[order[i]], wants_exact_tangents(parts[order[i]])); });
    return {};
}

// One behind the other in the model's buffers. By now it is known how many vertices there really are: exact tangents may add some.
std::string Geometry::append_all(std::vector<SkinWeights>& weights)
{
    ModelData& out = in.out;
    vertices = indices = 0;
    for (Part& part : parts) {
        if (part.averaged) in.warnings.add("too many triangles meet in one place for exact tangents; averaged ones are used", part.mesh_name.c_str());
        out.zero_area_triangles += part.zero_area;
        if (!part.skin.empty()) {
            weights.resize(vertices);
            weights.insert(weights.end(), part.skin.begin(), part.skin.end());
        }
        out.primitives.push_back({
            .first_index = static_cast<uint32_t>(indices),
            .index_count = static_cast<uint32_t>(part.indices.size()),
            .first_vertex = static_cast<uint32_t>(vertices),
            .vertex_count = static_cast<uint32_t>(part.vertices.size()),
            .material = part.material,
        });
        vertices += part.vertices.size(), indices += part.indices.size();
        if (vertices > kMaxVertices || indices > kMaxVertices * 3) return std::format("more than {} vertices", kMaxVertices);
    }
    out.vertices.resize(vertices);
    out.indices.resize(indices);
    share_work(static_cast<uint32_t>(parts.size()), work_threads(), [&](uint32_t i) {
        Part& part = parts[i];
        Primitive& p = out.primitives[i];
        if (!part.vertices.empty()) p.min = p.max = part.vertices[0].position;
        for (const ModelVertex& v : part.vertices) p.min = glm::min(p.min, v.position), p.max = glm::max(p.max, v.position);
        if (may_be_coarse(out.materials[p.material])) p.rise = coarse_rise(part.vertices, part.indices);
        std::ranges::copy(part.vertices, out.vertices.begin() + p.first_vertex);
        std::ranges::copy(part.indices, out.indices.begin() + p.first_index);
        part = {};
    });
    return {};
}
// book-end: complete-all

}   // namespace

std::string gltf_meshes(GltfReading& in, const std::vector<MaterialUse>& uses, GltfMeshes& meshes)
{
    const cgltf_data& data = *in.data;
    std::vector<bool> skinned(data.meshes_count);           // some object gives it a skin
    for (size_t i = 0; i < data.nodes_count; ++i) {
        if (data.nodes[i].skin && data.nodes[i].mesh) skinned[cgltf_mesh_index(&data, data.nodes[i].mesh)] = true;
    }
    Geometry geometry = {.in = in, .uses = uses};
    std::vector<std::array<MeshRange, kKinds>> ranges(data.meshes_count);
    for (size_t i = 0; i < ranges.size(); ++i) {
        if (std::string problem = geometry.note_mesh(data.meshes[i], skinned[i], ranges[i]); !problem.empty()) return problem;
    }
    if (std::string problem = geometry.read_all(); !problem.empty()) return problem;
    if (std::string problem = geometry.append_all(meshes.weights); !problem.empty()) return problem;

    // The meshes of the file keep their numbers; what is glass comes behind them.
    std::vector<MeshRange>& to = in.out.meshes;
    for (const auto& mesh : ranges) to.push_back(mesh[kSolid]);
    for (size_t i = 0; i < ranges.size(); ++i) {
        std::array<uint32_t, kKinds>& numbers = meshes.numbers.emplace_back();
        numbers = {static_cast<uint32_t>(i), kNoMesh, kNoMesh};
        for (const Kind kind : {kPane, kClear}) {
            if (ranges[i][kind].primitive_count == 0) continue;
            numbers[kind] = static_cast<uint32_t>(to.size());
            to.push_back(ranges[i][kind]);
        }
    }
    return {};
}
