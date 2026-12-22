#include "base/model_data.h"

#include "base/image_io.h"
#include "base/log.h"
#include "base/platform.h"

#define CGLTF_IMPLEMENTATION
#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include <cgltf.h>
#ifdef _MSC_VER
#pragma warning(pop)
#endif

#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <exception>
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

// cgltf opens files through these, so names work in any language. Paths
// arrive as UTF-8.
cgltf_result open_file(const cgltf_memory_options*, const cgltf_file_options*, const char* path, cgltf_size* size, void** data)
{
    std::vector<uint8_t> bytes;
    if (!read_file(path_from_text(path), bytes)) return cgltf_result_file_not_found;
    if (size && *size > bytes.size()) return cgltf_result_data_too_short;   // a size asked for
    *data = std::malloc(std::max<size_t>(bytes.size(), 1));
    if (!*data) return cgltf_result_out_of_memory;
    if (!bytes.empty()) std::memcpy(*data, bytes.data(), bytes.size());
    if (size && *size == 0) *size = bytes.size();
    return cgltf_result_success;
}

void close_file(const cgltf_memory_options*, const cgltf_file_options*, void* data)
{
    std::free(data);
}

// book-begin: ranges
// `count` items of `size` bytes, `stride` apart, starting at `offset`: do
// they lie inside `available` bytes? The obvious formula, offset + stride *
// (count - 1) + size, can overflow and come out small, so nothing here
// multiplies or adds a number from the file before it is known to be small.
bool fits(size_t offset, size_t stride, size_t count, size_t size, size_t available)
{
    if (count == 0) return true;
    if (offset > available || size > available - offset) return false;
    return count == 1 || (stride > 0 && count - 1 <= (available - offset - size) / stride);
}

// Whether every accessor stays inside its data. Also limits those that have
// no data (they mean "all zero"), whose count would otherwise decide how
// much memory we ask for.
const char* find_range_error(const cgltf_data& data)
{
    constexpr size_t kMaxZeros = 1u << 20;
    for (size_t i = 0; i < data.buffer_views_count; ++i) {
        const cgltf_buffer_view& view = data.buffer_views[i];
        if (!view.buffer || !view.buffer->data) return "a buffer has no data";
        if (!fits(view.offset, 0, 1, view.size, view.buffer->size)) return "a buffer view reaches past its buffer";
    }
    for (size_t i = 0; i < data.accessors_count; ++i) {
        const cgltf_accessor& a = data.accessors[i];
        const size_t size = cgltf_calc_size(a.type, a.component_type);
        if (size == 0) return "an accessor has an unknown type";
        if (!a.buffer_view && a.count > kMaxZeros) return "an accessor without data is unreasonably large";
        if (a.buffer_view && !fits(a.offset, a.stride, a.count, size, a.buffer_view->size)) {
            return "an accessor reaches past its buffer view";
        }
        if (a.is_sparse) {
            const cgltf_accessor_sparse& s = a.sparse;
            const size_t index_size = cgltf_component_size(s.indices_component_type);
            if (!s.indices_buffer_view || !s.values_buffer_view || index_size == 0 || s.count > a.count ||
                !fits(s.indices_byte_offset, index_size, s.count, index_size, s.indices_buffer_view->size) ||
                !fits(s.values_byte_offset, size, s.count, size, s.values_buffer_view->size)) {
                return "a sparse accessor reaches past its data";
            }
        }
    }
    return nullptr;
}
// book-end: ranges

// How deep brackets are nested. The parser needs quadratic time for deep
// nesting, so a small hostile file could keep it busy for minutes.
bool nested_too_deeply(const std::vector<uint8_t>& bytes)
{
    size_t begin = 0, end = bytes.size();
    if (end >= 20 && std::memcmp(bytes.data(), "glTF", 4) == 0) {   // GLB: the JSON follows two headers
        uint32_t length = 0;
        std::memcpy(&length, bytes.data() + 12, 4);
        begin = 20;
        end = begin + std::min<size_t>(length, end - begin);
    }
    int depth = 0;
    bool in_string = false;
    for (size_t i = begin; i < end; ++i) {
        const uint8_t c = bytes[i];
        if (in_string) {
            if (c == '\\') ++i;
            else if (c == '"') in_string = false;
        } else if (c == '"') {
            in_string = true;
        } else if (c == '[' || c == '{') {
            if (++depth > 256) return true;
        } else if (c == ']' || c == '}') {
            --depth;
        }
    }
    return false;
}

// A file name as a model may use it: next to the model, not somewhere on
// the machine or the network.
bool is_local(const char* uri)
{
    if (std::strncmp(uri, "data:", 5) == 0) return true;
    std::string name = uri;
    name.resize(cgltf_decode_uri(name.data()));
    return !path_from_text(name).has_root_path();
}

constexpr float kMaxNumber = 1e9f;                 // larger coordinates leave no precision for anything
constexpr size_t kMaxVertices = 1u << 25;          // 33 million, 1.6 GB
constexpr size_t kMaxInstances = 1u << 20;

struct Loader {
    fs::path file;
    std::string name;   // of the file, for messages
    cgltf_data* data = nullptr;
    ModelData& out;

    // (image, srgb, wrap u, wrap v, nearest) -> index in out.textures
    std::map<std::tuple<const cgltf_image*, bool, int, int, bool>, int> texture_index;
    std::vector<cgltf_image*> texture_images;   // source of each texture

    int texture(const cgltf_texture_view& view, bool srgb);
    void materials();
    bool images();
    bool attribute(const cgltf_accessor* accessor, cgltf_type type, std::vector<float>& values);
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
    if (!view.texture) return -1;
    if (!view.texture->image) {
        log_warn("{}: a texture has no PNG or JPEG image; ignored", name);
        return -1;
    }
    if (view.texcoord != 0 || view.has_transform) {
        log_warn("{}: a second texture coordinate set or a texture transform is ignored", name);
    }
    SamplerDesc sampler;
    if (const cgltf_sampler* s = view.texture->sampler) {
        sampler = {wrap_mode(s->wrap_s), wrap_mode(s->wrap_t), s->mag_filter == cgltf_filter_type_nearest};
    }
    cgltf_image* image = view.texture->image;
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
            log_warn("{}: material '{}' is transparent; drawn opaque", name, source.name ? source.name : "");
        }
        out.materials.push_back(m);
    }
    out.materials.push_back({});   // for primitives without one
}

// Decodes one picture, wherever it is stored.
bool decode_image(const fs::path& gltf_file, cgltf_image& image, TextureData& out)
{
    const char* label = image.name ? image.name : image.uri && std::strlen(image.uri) < 200 ? image.uri : "(embedded)";
    if (image.buffer_view) {
        const uint8_t* bytes = cgltf_buffer_view_data(image.buffer_view);
        return bytes && read_image_memory(bytes, image.buffer_view->size, label, out.width, out.height, out.rgba);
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
        const bool ok = read_image_memory(static_cast<const uint8_t*>(bytes), size, label, out.width, out.height, out.rgba);
        std::free(bytes);
        return ok;
    }
    std::string uri = image.uri;
    uri.resize(cgltf_decode_uri(uri.data()));      // %20 and the like; the result is UTF-8
    return read_image(gltf_file.parent_path() / path_from_text(uri), out.width, out.height, out.rgba);
}

// Unpacking PNG and JPEG is most of the loading time and each picture is
// independent, so all processor cores share the work.
bool Loader::images()
{
    std::atomic<size_t> next = 0;
    std::atomic<bool> ok = true;
    const auto work = [&] {
        for (size_t i = next++; i < out.textures.size(); i = next++) {
            // An exception leaving a thread would end the program.
            try {
                if (!decode_image(file, *texture_images[i], out.textures[i])) ok = false;
            } catch (const std::exception& e) {
                log_error("{}: a texture cannot be loaded: {}", name, e.what());
                ok = false;
            }
        }
    };
    const size_t count = std::clamp<size_t>(std::thread::hardware_concurrency(), 1, 8);
    std::vector<std::thread> threads;
    for (size_t i = 1; i < std::min(count, out.textures.size()); ++i) threads.emplace_back(work);
    work();
    for (std::thread& thread : threads) thread.join();
    if (!ok) log_error("cannot load '{}': a texture is missing or damaged", name);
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

// All values of one attribute, whatever they are stored as.
bool Loader::attribute(const cgltf_accessor* accessor, cgltf_type type, std::vector<float>& values)
{
    if (!accessor) return true;
    if (accessor->type != type) {
        log_error("cannot load '{}': a vertex attribute has the wrong type", name);
        return false;
    }
    const size_t components = cgltf_num_components(type);
    const auto unpack = [&](cgltf_accessor part, std::vector<float>& to) {
        part.is_sparse = 0;
        to.resize(part.count * components);
        return cgltf_accessor_unpack_floats(&part, to.data(), to.size()) == to.size();
    };
    bool ok = unpack(*accessor, values);
    if (ok && accessor->is_sparse) {
        // "All as above except these". Done here because cgltf steps through
        // the replacements with the stride of the base data, although they
        // are packed: wrong values, and reads past the end.
        const cgltf_accessor_sparse& sparse = accessor->sparse;
        cgltf_accessor part = *accessor;
        part.buffer_view = sparse.values_buffer_view;
        part.offset = sparse.values_byte_offset;
        part.count = sparse.count;
        part.stride = cgltf_calc_size(accessor->type, accessor->component_type);
        cgltf_accessor index = {};
        index.buffer_view = sparse.indices_buffer_view;
        index.offset = sparse.indices_byte_offset;
        index.count = sparse.count;
        index.type = cgltf_type_scalar;
        index.component_type = sparse.indices_component_type;
        index.stride = cgltf_component_size(sparse.indices_component_type);
        std::vector<float> replacements;
        ok = unpack(part, replacements);
        for (size_t i = 0; ok && i < sparse.count; ++i) {
            const size_t target = cgltf_accessor_read_index(&index, i);
            ok = target < accessor->count;
            if (ok) std::copy_n(&replacements[i * components], components, &values[target * components]);
        }
    }
    if (!ok) {
        log_error("cannot load '{}': a vertex attribute cannot be read", name);
        return false;
    }
    // Written so that NaN fails too.
    if (!std::all_of(values.begin(), values.end(), [](float v) { return std::abs(v) <= kMaxNumber; })) {
        log_error("cannot load '{}': a vertex has an impossible value (infinite, undefined or huge)", name);
        return false;
    }
    return true;
}

bool Loader::primitive(const cgltf_primitive& source, const char* mesh_name)
{
    const cgltf_accessor* positions = find_attribute(source, cgltf_attribute_type_position);
    const cgltf_accessor* normals = find_attribute(source, cgltf_attribute_type_normal);
    const cgltf_accessor* tangents = find_attribute(source, cgltf_attribute_type_tangent);
    const cgltf_accessor* uvs = find_attribute(source, cgltf_attribute_type_texcoord);

    std::vector<float> p_values, n_values, t_values, uv_values;
    if (!attribute(positions, cgltf_type_vec3, p_values) || !attribute(normals, cgltf_type_vec3, n_values) ||
        !attribute(tangents, cgltf_type_vec4, t_values) || !attribute(uvs, cgltf_type_vec2, uv_values)) {
        return false;
    }
    if (source.indices && (source.indices->is_sparse || !source.indices->buffer_view)) {
        log_error("cannot load '{}': mesh '{}' has indices stored in a way that is not supported", name, mesh_name);
        return false;
    }
    if (find_attribute(source, cgltf_attribute_type_color)) {
        log_warn("{}: the vertex colours of mesh '{}' are ignored", name, mesh_name);
    }

    const size_t vertex_count = positions->count;
    std::vector<uint32_t> indices(source.indices ? source.indices->count : vertex_count);
    for (size_t i = 0; i < indices.size(); ++i) {
        const size_t index = source.indices ? cgltf_accessor_read_index(source.indices, i) : i;
        if (index >= vertex_count) {
            log_error("cannot load '{}': mesh '{}' refers to vertex {} of {}", name, mesh_name, index, vertex_count);
            return false;
        }
        indices[i] = static_cast<uint32_t>(index);
    }
    indices.resize(indices.size() / 3 * 3);

    // cgltf_validate has checked that all attributes have the same count.
    std::vector<ModelVertex> vertices(vertex_count);
    for (size_t i = 0; i < vertex_count; ++i) {
        ModelVertex& v = vertices[i];
        v.position = glm::make_vec3(&p_values[i * 3]);
        if (uvs) {
            v.u = uv_values[i * 2];
            v.v = uv_values[i * 2 + 1];
        }
        const glm::vec3 n = normals ? glm::make_vec3(&n_values[i * 3]) : glm::vec3(0, 0, 1);
        v.normal = glm::dot(n, n) > 0.0f ? glm::normalize(n) : glm::vec3(0, 0, 1);
        if (tangents) v.tangent = glm::make_vec4(&t_values[i * 4]);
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

    if (out.vertices.size() + vertices.size() > kMaxVertices || out.indices.size() + indices.size() > kMaxVertices * 3) {
        log_error("cannot load '{}': more than {} vertices", name, kMaxVertices);
        return false;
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
    for (size_t i = 0; i < data->meshes_count; ++i) {
        const cgltf_mesh& mesh = data->meshes[i];
        const uint32_t first = static_cast<uint32_t>(out.primitives.size());
        for (size_t k = 0; k < mesh.primitives_count; ++k) {
            const cgltf_primitive& source = mesh.primitives[k];
            const char* mesh_name = mesh.name ? mesh.name : "";
            if (source.type != cgltf_primitive_type_triangles || !find_attribute(source, cgltf_attribute_type_position)) {
                log_warn("{}: a part of mesh '{}' is not made of triangles; skipped", name, mesh_name);
                continue;
            }
            if ((source.indices ? source.indices : find_attribute(source, cgltf_attribute_type_position))->count < 3) continue;
            if (!primitive(source, mesh_name)) return false;
        }
        out.meshes.push_back({first, static_cast<uint32_t>(out.primitives.size()) - first});
    }

    // Walk the node tree of the scene; every node with a mesh places it.
    // Each with its parent's place, so no node has to look upwards.
    std::vector<std::pair<const cgltf_node*, glm::mat4>> stack;
    const glm::mat4 origin(1.0f);
    if (const cgltf_scene* s = data->scene ? data->scene : data->scenes_count ? &data->scenes[0] : nullptr) {
        for (size_t i = s->nodes_count; i-- > 0;) stack.push_back({s->nodes[i], origin});
    } else {
        for (size_t i = data->nodes_count; i-- > 0;) {
            if (!data->nodes[i].parent) stack.push_back({&data->nodes[i], origin});
        }
    }
    while (!stack.empty()) {
        const auto [node, parent] = stack.back();
        stack.pop_back();
        glm::mat4 local;
        cgltf_node_transform_local(node, &local[0][0]);
        const glm::mat4 world = parent * local;
        if (node->mesh) {
            for (int i = 0; i < 16; ++i) {
                if (!(std::abs(world[i / 4][i % 4]) <= kMaxNumber)) {
                    log_error("cannot load '{}': an object has an impossible position or size", name);
                    return false;
                }
            }
            const uint32_t mesh = static_cast<uint32_t>(cgltf_mesh_index(data, node->mesh));
            const auto [first, count] = out.meshes[mesh];
            if (out.instances.size() + count > kMaxInstances) {
                log_error("cannot load '{}': more than {} objects", name, kMaxInstances);
                return false;
            }
            if (count > 0) out.nodes.push_back({mesh, static_cast<uint32_t>(out.instances.size()), world});
            for (uint32_t i = 0; i < count; ++i) out.instances.push_back({first + i, world});
        }
        for (size_t i = node->children_count; i-- > 0;) stack.push_back({node->children[i], world});
    }
    if (out.instances.empty()) {
        log_error("cannot load '{}': there is nothing to show in it", name);
        return false;
    }
    return true;
}

}   // namespace

static bool load(const fs::path& file, ModelData& out)
{
    const std::string name = path_text(file);
    cgltf_options options = {};
    options.file.read = open_file;
    options.file.release = close_file;
    std::vector<uint8_t> bytes;   // the parsed data points into it
    if (!read_file(file, bytes)) {
        log_error("cannot load '{}': the file cannot be opened", name);
        return false;
    }
    if (nested_too_deeply(bytes)) {
        log_error("cannot load '{}': brackets nested more than 256 deep", name);
        return false;
    }
    cgltf_data* parsed = nullptr;
    cgltf_result result = cgltf_parse(&options, bytes.data(), bytes.size(), &parsed);
    const std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(parsed, cgltf_free);

    if (result == cgltf_result_success) {
        for (size_t i = 0; i < data->extensions_required_count; ++i) {
            const char* extension = data->extensions_required[i];
            if (std::none_of(std::begin(kSupportedExtensions), std::end(kSupportedExtensions),
                             [&](const char* known) { return std::strcmp(known, extension) == 0; })) {
                log_error("cannot load '{}': it needs the glTF extension {}", name, extension);
                return false;
            }
        }
        // File names may be written with JSON's \\u escapes.
        for (size_t i = 0; i < data->buffers_count; ++i) {
            if (data->buffers[i].uri) cgltf_decode_string(data->buffers[i].uri);
        }
        for (size_t i = 0; i < data->images_count; ++i) {
            if (data->images[i].uri) cgltf_decode_string(data->images[i].uri);
        }
        bool local = true;
        for (size_t i = 0; i < data->buffers_count; ++i) local = local && (!data->buffers[i].uri || is_local(data->buffers[i].uri));
        for (size_t i = 0; i < data->images_count; ++i) local = local && (!data->images[i].uri || is_local(data->images[i].uri));
        if (!local) {
            log_error("cannot load '{}': it refers to a file by an absolute or network path", name);
            return false;
        }
        result = cgltf_load_buffers(&options, data.get(), name.c_str());
    }
    if (result == cgltf_result_success) {
        // Ranges first: cgltf's own check trusts its arithmetic.
        if (const char* error = find_range_error(*data)) {
            log_error("cannot load '{}': {}", name, error);
            return false;
        }
        result = cgltf_validate(data.get());
    }
    if (result != cgltf_result_success) {
        log_error("cannot load '{}': {}", name, result_text(result));
        return false;
    }

    Loader loader = {.file = file, .name = name, .data = data.get(), .out = out};
    loader.materials();
    if (!loader.scene() || !loader.images()) return false;
    log_info("loaded {}: {} triangles, {} instances, {} materials, {} textures", name, out.indices.size() / 3,
             out.instances.size(), out.materials.size() - 1, out.textures.size());
    return true;
}

bool model_load(const fs::path& file, ModelData& out)
{
    out = {};
    bool ok = false;
    try {
        ok = load(file, out);
    } catch (const std::exception& e) {   // out of memory, above all
        log_error("cannot load the model: {}", e.what());
    }
    if (!ok) out = {};
    return ok;
}
