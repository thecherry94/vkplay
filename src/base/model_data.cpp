#include "base/model_data.h"

#include "base/image_io.h"
#include "base/log.h"

#define CGLTF_IMPLEMENTATION
#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include <cgltf.h>
#ifdef _MSC_VER
#pragma warning(pop)
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <thread>
#include <tuple>

namespace fs = std::filesystem;

namespace {

constexpr const char* kSupportedExtensions[] = {"KHR_materials_emissive_strength", "KHR_mesh_quantization"};

const char* result_text(cgltf_result result)
{
    switch (result) {
    case cgltf_result_file_not_found: return "file not found";
    case cgltf_result_data_too_short: return "the file is shorter than it says";
    case cgltf_result_unknown_format: return "not a glTF file";
    case cgltf_result_invalid_json: return "damaged JSON";
    case cgltf_result_invalid_gltf: return "contradictory contents";
    case cgltf_result_legacy_gltf: return "glTF 1.0 is not supported";
    case cgltf_result_out_of_memory: return "out of memory";
    default: return "cannot be read";
    }
}

struct Loader {
    fs::path file;
    cgltf_data* data = nullptr;
    ModelData& out;

    // (image, srgb, wrap u, wrap v, nearest) -> index in out.textures
    std::map<std::tuple<const cgltf_image*, bool, int, int, bool>, int> texture_index;
    std::vector<const cgltf_image*> texture_images;   // source of each texture

    int texture(const cgltf_texture_view& view, bool srgb);
    void materials();
    bool images();
    bool primitive(const cgltf_primitive& source, const char* mesh_name);
    bool scene();
};

SamplerDesc::Wrap wrap_mode(cgltf_wrap_mode mode)
{
    if (mode == cgltf_wrap_mode_clamp_to_edge) return SamplerDesc::Wrap::Clamp;
    if (mode == cgltf_wrap_mode_mirrored_repeat) return SamplerDesc::Wrap::Mirror;
    return SamplerDesc::Wrap::Repeat;
}

// The same picture used as a colour and as data becomes two textures,
// because the GPU decodes one and not the other.
int Loader::texture(const cgltf_texture_view& view, bool srgb)
{
    if (!view.texture || !view.texture->image) return -1;
    if (view.texcoord != 0 || view.has_transform) {
        log_warn("{}: a second texture coordinate set or a texture transform is ignored", file.string());
    }
    SamplerDesc sampler;
    if (const cgltf_sampler* s = view.texture->sampler) {
        sampler = {wrap_mode(s->wrap_s), wrap_mode(s->wrap_t), s->mag_filter == cgltf_filter_type_nearest};
    }
    const cgltf_image* image = view.texture->image;
    const auto key = std::make_tuple(image, srgb, int(sampler.u), int(sampler.v), sampler.nearest);
    const auto [it, added] = texture_index.try_emplace(key, static_cast<int>(out.textures.size()));
    if (added) {
        out.textures.push_back({.srgb = srgb, .sampler = sampler});
        texture_images.push_back(image);
    }
    return it->second;
}

void Loader::materials()
{
    for (size_t i = 0; i < data->materials_count; ++i) {
        const cgltf_material& source = data->materials[i];
        MaterialData m;
        if (source.has_pbr_metallic_roughness) {
            const cgltf_pbr_metallic_roughness& pbr = source.pbr_metallic_roughness;
            m.base_color = {pbr.base_color_factor[0], pbr.base_color_factor[1], pbr.base_color_factor[2],
                            pbr.base_color_factor[3]};
            m.metallic = pbr.metallic_factor;
            m.roughness = pbr.roughness_factor;
            m.tex_base_color = texture(pbr.base_color_texture, true);
            m.tex_metal_rough = texture(pbr.metallic_roughness_texture, false);
        }
        m.emissive = {source.emissive_factor[0], source.emissive_factor[1], source.emissive_factor[2]};
        if (source.has_emissive_strength) m.emissive *= source.emissive_strength.emissive_strength;
        m.tex_normal = texture(source.normal_texture, false);
        m.normal_scale = m.tex_normal >= 0 ? source.normal_texture.scale : 1.0f;
        m.tex_occlusion = texture(source.occlusion_texture, false);
        m.occlusion_strength = m.tex_occlusion >= 0 ? source.occlusion_texture.scale : 1.0f;
        m.tex_emissive = texture(source.emissive_texture, true);
        m.alpha_mask = source.alpha_mode == cgltf_alpha_mode_mask;
        m.alpha_cutoff = source.alpha_cutoff;
        m.double_sided = source.double_sided != 0;
        if (source.alpha_mode == cgltf_alpha_mode_blend) {
            log_warn("{}: material '{}' is transparent; drawn opaque", file.string(), source.name ? source.name : "");
        }
        out.materials.push_back(m);
    }
    out.materials.push_back({});   // for primitives without one
}

// Decodes one picture, wherever it is stored.
bool decode_image(const fs::path& gltf_file, const cgltf_image& image, TextureData& out)
{
    const char* name = image.name ? image.name : image.uri && std::strlen(image.uri) < 200 ? image.uri : "(embedded)";
    if (image.buffer_view) {
        const uint8_t* bytes = cgltf_buffer_view_data(image.buffer_view);
        return bytes && read_image_memory(bytes, image.buffer_view->size, name, out.width, out.height, out.rgba);
    }
    if (!image.uri) return false;
    if (std::strncmp(image.uri, "data:", 5) == 0) {
        const char* comma = std::strstr(image.uri, ";base64,");
        if (!comma) return false;
        const char* text = comma + 8;
        size_t length = std::strlen(text);
        while (length > 0 && text[length - 1] == '=') --length;
        const size_t size = length * 3 / 4;
        const cgltf_options options = {};
        void* bytes = nullptr;
        if (cgltf_load_buffer_base64(&options, size, text, &bytes) != cgltf_result_success) return false;
        const bool ok = read_image_memory(static_cast<const uint8_t*>(bytes), size, name, out.width, out.height, out.rgba);
        std::free(bytes);
        return ok;
    }
    std::string uri = image.uri;   // UTF-8 with %20 and the like
    uri.resize(cgltf_decode_uri(uri.data()));
    return read_image(gltf_file.parent_path() / fs::path(std::u8string(uri.begin(), uri.end())), out.width, out.height,
                      out.rgba);
}

// Unpacking PNG and JPEG is most of the loading time and each picture is
// independent, so all processor cores share the work.
bool Loader::images()
{
    std::atomic<size_t> next = 0;
    std::atomic<bool> ok = true;
    const auto work = [&] {
        for (size_t i = next++; i < out.textures.size(); i = next++) {
            if (!decode_image(file, *texture_images[i], out.textures[i])) ok = false;
        }
    };
    const size_t count = std::clamp<size_t>(std::thread::hardware_concurrency(), 1, 8);
    std::vector<std::thread> threads;
    for (size_t i = 1; i < std::min(count, out.textures.size()); ++i) threads.emplace_back(work);
    work();
    for (std::thread& thread : threads) thread.join();
    if (!ok) log_error("cannot load '{}': a texture is missing or damaged", file.string());
    return ok;
}

// book-begin: tangents
// A normal map stores directions relative to the surface: along the
// texture's u, along its v, and straight out. The tangent says which way u
// runs across each vertex. For each triangle it follows from how position
// and texture coordinate change along two edges; vertices take the average.
void compute_tangents(std::span<ModelVertex> vertices, std::span<const uint32_t> indices)
{
    std::vector<glm::vec3> along_u(vertices.size()), along_v(vertices.size());
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const uint32_t ids[3] = {indices[i], indices[i + 1], indices[i + 2]};
        const ModelVertex &a = vertices[ids[0]], &b = vertices[ids[1]], &c = vertices[ids[2]];
        const glm::vec3 e1 = b.position - a.position, e2 = c.position - a.position;
        const float du1 = b.u - a.u, dv1 = b.v - a.v, du2 = c.u - a.u, dv2 = c.v - a.v;
        const float area = du1 * dv2 - du2 * dv1;
        if (area == 0.0f) continue;   // the texture is not stretched over this triangle at all
        const float sign = area > 0.0f ? 1.0f : -1.0f;
        for (uint32_t id : ids) {
            along_u[id] += (e1 * dv2 - e2 * dv1) * sign;
            along_v[id] += (e2 * du1 - e1 * du2) * sign;
        }
    }
    for (size_t i = 0; i < vertices.size(); ++i) {
        const glm::vec3 n = vertices[i].normal;
        glm::vec3 t = along_u[i] - n * glm::dot(n, along_u[i]);   // into the surface plane
        if (glm::dot(t, t) < 1e-20f) {
            // No usable texture coordinates: any direction along the surface.
            t = glm::cross(n, std::abs(n.x) < 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0));
        }
        // In glTF images v runs downwards and a normal map's green points up,
        // so the bitangent is against growing v.
        t = glm::normalize(t);
        const float w = glm::dot(glm::cross(n, t), along_v[i]) > 0.0f ? -1.0f : 1.0f;
        vertices[i].tangent = glm::vec4(t, w);
    }
}
// book-end: tangents

const cgltf_accessor* find_attribute(const cgltf_primitive& primitive, cgltf_attribute_type type)
{
    for (size_t i = 0; i < primitive.attributes_count; ++i) {
        if (primitive.attributes[i].type == type && primitive.attributes[i].index == 0) return primitive.attributes[i].data;
    }
    return nullptr;
}

glm::vec4 read(const cgltf_accessor* accessor, size_t index, glm::vec4 fallback)
{
    float v[4] = {fallback.x, fallback.y, fallback.z, fallback.w};
    if (accessor && index < accessor->count) cgltf_accessor_read_float(accessor, index, v, 4);
    return {v[0], v[1], v[2], v[3]};
}

bool Loader::primitive(const cgltf_primitive& source, const char* mesh_name)
{
    const cgltf_accessor* positions = find_attribute(source, cgltf_attribute_type_position);
    const cgltf_accessor* normals = find_attribute(source, cgltf_attribute_type_normal);
    const cgltf_accessor* tangents = find_attribute(source, cgltf_attribute_type_tangent);
    const cgltf_accessor* uvs = find_attribute(source, cgltf_attribute_type_texcoord);

    const size_t vertex_count = positions->count;
    std::vector<uint32_t> indices(source.indices ? source.indices->count : vertex_count);
    for (size_t i = 0; i < indices.size(); ++i) {
        const size_t index = source.indices ? cgltf_accessor_read_index(source.indices, i) : i;
        if (index >= vertex_count) {
            log_error("cannot load '{}': mesh '{}' refers to vertex {} of {}", file.string(), mesh_name, index, vertex_count);
            return false;
        }
        indices[i] = static_cast<uint32_t>(index);
    }
    indices.resize(indices.size() / 3 * 3);

    std::vector<ModelVertex> vertices(vertex_count);
    for (size_t i = 0; i < vertex_count; ++i) {
        ModelVertex& v = vertices[i];
        const glm::vec4 uv = read(uvs, i, glm::vec4(0));
        const glm::vec3 n = read(normals, i, glm::vec4(0, 0, 1, 0));
        v.position = read(positions, i, glm::vec4(0));
        v.u = uv.x;
        v.v = uv.y;
        v.normal = glm::dot(n, n) > 0.0f ? glm::normalize(n) : glm::vec3(0, 0, 1);
        v.tangent = read(tangents, i, glm::vec4(0));
    }

    if (!normals) {
        // glTF asks for flat shading: every triangle gets its own three
        // vertices with the triangle's own normal.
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
    if (!tangents || !normals) {
        compute_tangents(vertices, indices);
    } else {
        // Files are not always careful; a zero tangent would give NaN.
        for (ModelVertex& v : vertices) {
            glm::vec3 t = glm::vec3(v.tangent);
            t -= v.normal * glm::dot(v.normal, t);
            if (glm::dot(t, t) < 1e-12f) t = glm::cross(v.normal, std::abs(v.normal.x) < 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0));
            v.tangent = glm::vec4(glm::normalize(t), v.tangent.w < 0.0f ? -1.0f : 1.0f);
        }
    }

    Primitive p = {
        .first_index = static_cast<uint32_t>(out.indices.size()),
        .index_count = static_cast<uint32_t>(indices.size()),
        .first_vertex = static_cast<uint32_t>(out.vertices.size()),
        .vertex_count = static_cast<uint32_t>(vertices.size()),
        .material = static_cast<uint32_t>(source.material ? cgltf_material_index(data, source.material) : data->materials_count),
    };
    if (!vertices.empty()) p.min = p.max = vertices[0].position;
    for (const ModelVertex& v : vertices) {
        p.min = glm::min(p.min, v.position);
        p.max = glm::max(p.max, v.position);
    }
    out.primitives.push_back(p);
    out.vertices.insert(out.vertices.end(), vertices.begin(), vertices.end());
    out.indices.insert(out.indices.end(), indices.begin(), indices.end());
    return true;
}

bool Loader::scene()
{
    // The primitives each mesh became.
    std::map<const cgltf_mesh*, std::pair<uint32_t, uint32_t>> ranges;
    for (size_t i = 0; i < data->meshes_count; ++i) {
        const cgltf_mesh& mesh = data->meshes[i];
        const uint32_t first = static_cast<uint32_t>(out.primitives.size());
        for (size_t k = 0; k < mesh.primitives_count; ++k) {
            const cgltf_primitive& source = mesh.primitives[k];
            const char* name = mesh.name ? mesh.name : "";
            if (source.type != cgltf_primitive_type_triangles || !find_attribute(source, cgltf_attribute_type_position)) {
                log_warn("{}: a part of mesh '{}' is not made of triangles; skipped", file.string(), name);
                continue;
            }
            if (!primitive(source, name)) return false;
        }
        ranges[&mesh] = {first, static_cast<uint32_t>(out.primitives.size())};
    }

    // Walk the node tree of the scene; every node with a mesh places it.
    std::vector<const cgltf_node*> stack;
    if (const cgltf_scene* s = data->scene ? data->scene : data->scenes_count ? &data->scenes[0] : nullptr) {
        for (size_t i = s->nodes_count; i-- > 0;) stack.push_back(s->nodes[i]);
    } else {
        for (size_t i = data->nodes_count; i-- > 0;) {
            if (!data->nodes[i].parent) stack.push_back(&data->nodes[i]);
        }
    }
    while (!stack.empty()) {
        const cgltf_node* node = stack.back();
        stack.pop_back();
        if (node->mesh) {
            Instance instance;
            cgltf_node_transform_world(node, &instance.world[0][0]);
            const auto [first, last] = ranges[node->mesh];
            for (instance.primitive = first; instance.primitive < last; ++instance.primitive) out.instances.push_back(instance);
        }
        for (size_t i = node->children_count; i-- > 0;) stack.push_back(node->children[i]);
    }
    if (out.instances.empty()) {
        log_error("cannot load '{}': there is nothing to show in it", file.string());
        return false;
    }
    return true;
}

}   // namespace

bool model_load(const fs::path& file, ModelData& out)
{
    out = {};
    const std::string path = file.string();
    const cgltf_options options = {};
    cgltf_data* parsed = nullptr;
    cgltf_result result = cgltf_parse_file(&options, path.c_str(), &parsed);
    const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(parsed, cgltf_free);

    if (result == cgltf_result_success) {
        for (size_t i = 0; i < data->extensions_required_count; ++i) {
            const char* name = data->extensions_required[i];
            if (std::none_of(std::begin(kSupportedExtensions), std::end(kSupportedExtensions),
                             [&](const char* known) { return std::strcmp(known, name) == 0; })) {
                log_error("cannot load '{}': it needs the glTF extension {}", path, name);
                return false;
            }
        }
        result = cgltf_load_buffers(&options, data.get(), path.c_str());
    }
    // Checks that every reference stays inside its buffer.
    if (result == cgltf_result_success) result = cgltf_validate(data.get());
    if (result != cgltf_result_success) {
        log_error("cannot load '{}': {}", path, result_text(result));
        return false;
    }

    Loader loader = {.file = file, .data = data.get(), .out = out};
    loader.materials();
    if (!loader.scene() || !loader.images()) {
        out = {};
        return false;
    }
    log_info("loaded {}: {} triangles, {} instances, {} materials, {} textures", path, out.indices.size() / 3,
             out.instances.size(), out.materials.size() - 1, out.textures.size());
    return true;
}
