#include "base/model_data.h"

#include "base/model_places.h"

#include "base/image_io.h"
#include "base/load_warnings.h"
#include "base/log.h"
#include "base/platform.h"
#include "base/share_work.h"
#include "base/tangents.h"
#include "base/texture_cache.h"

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
#include <array>
#include <atomic>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>

namespace fs = std::filesystem;

namespace {

// Extensions a file may ask for. Those for materials and textures can be
// used in ways we cannot show; that is found out when they are read.
constexpr std::string_view kKnownExtensions[] = {
    "EXT_mesh_gpu_instancing", "KHR_materials_anisotropy", "KHR_materials_clearcoat", "KHR_materials_diffuse_transmission",
    "KHR_materials_dispersion", "KHR_materials_emissive_strength", "KHR_materials_ior", "KHR_materials_iridescence",
    "KHR_materials_pbrSpecularGlossiness", "KHR_materials_sheen", "KHR_materials_specular",
    "KHR_materials_transmission", "KHR_materials_unlit", "KHR_materials_volume", "KHR_mesh_quantization",
    "KHR_texture_transform",
};

bool is_known(const char* extension)
{
    return std::find(std::begin(kKnownExtensions), std::end(kKnownExtensions), std::string_view(extension)) !=
           std::end(kKnownExtensions);
}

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
// nesting, so a small hostile file could keep it busy for minutes. This has to
// divide the text as the parser does: a word such as 1" goes on to the next
// blank, comma or closing bracket, and its quote begins no string.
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
        } else if (!std::strchr("\t\r\n :,", c)) {
            while (i + 1 < end && !std::strchr("\t\r\n ,]}", bytes[i + 1])) ++i;
        }
    }
    return false;
}

// How deep nodes hang on each other, before anybody follows them: cgltf_validate
// climbs from every node to the top. The levels are also those of the calls that
// find where a joint is (people.cpp), and a thread of Windows has 1 MB for them.
constexpr uint32_t kMaxLevels = 1024;
bool hang_too_deep(const cgltf_data& data)
{
    // Down from the top, a level at a time. Nodes that go round in a circle have no top; cgltf_validate finds them.
    std::vector<const cgltf_node*> level, below;
    for (size_t i = 0; i < data.nodes_count; ++i) if (!data.nodes[i].parent) level.push_back(&data.nodes[i]);
    for (uint32_t levels = 1; !level.empty(); ++levels) {
        if (levels > kMaxLevels) return true;
        below.clear();
        for (const cgltf_node* node : level) below.insert(below.end(), node->children, node->children + node->children_count);
        std::swap(level, below);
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
constexpr size_t kMaxKeys = 1u << 22;              // of all animations together
// Meshes with skins. Each placement has vertices of its own, so a small file
// that places one mesh many times would grow without these. And every part is
// a piece of work for the GPU in every frame.
constexpr size_t kMaxBentVertices = 1u << 21;
constexpr size_t kMaxBentParts = 4096;
constexpr size_t kMaxJoints = 1u << 16;            // of one skin: a vertex names them with 16 bits

// Which texture coordinates a texture uses, and how it moves them
// (KHR_texture_transform). Our vertices carry one pair of coordinates, so
// one mapping per material is applied to them while loading.
struct UvMapping {
    int set = 0;
    glm::mat3x2 transform = glm::mat3x2(1.0f);
    bool operator==(const UvMapping&) const = default;
};

// What a primitive needs to know of its material, apart from what the
// renderer sees.
struct MaterialUse {
    UvMapping uv;
    bool textured = false;
    bool unlit = false;
};

struct Loader {
    fs::path file;
    std::string name;   // of the file, for messages
    cgltf_data* data = nullptr;
    ModelData& out;
    const PictureSettings& settings;
    uint32_t only_animation = kAllAnimations;
    bool cast = false;                    // kEveryAnimation: its movements never play together, one of them is chosen later

    LoadWarnings warnings;
    std::set<std::string, std::less<>> lacking;   // extensions used in a way we cannot show

    // (image, srgb, wrap u, wrap v, nearest) -> index in out.textures
    std::map<std::tuple<const cgltf_image*, bool, int, int, bool>, int> texture_index;
    std::map<std::string_view, cgltf_image*> image_files;   // the first image that names a file

    // Each picture with the textures made of it.
    std::vector<std::pair<cgltf_image*, std::vector<int>>> pictures;
    std::map<const cgltf_image*, size_t> picture_index;
    std::vector<const cgltf_image*> texture_images;   // of each texture
    std::atomic<size_t> next_picture = 0;             // or next texture, when baking
    std::atomic<size_t> baked_new = 0;
    std::atomic<uint64_t> uncompressed_bytes = 0;
    std::mutex uncompressed_mutex;                    // guards out.uncompressed
    std::atomic<bool> pictures_ok = true;
    std::vector<std::jthread> threads;   // last, so that they end before what they use

    std::vector<MaterialUse> uses;       // per material of the file, then the default
    std::vector<bool> skinned_mesh;      // per mesh of the file: some node gives it a skin
    std::vector<SkinWeights> weights;    // per vertex in out.vertices, if there are skins at all
    std::map<std::pair<uint32_t, std::array<float, 4>>, uint32_t> tinted;   // copies of materials with a vertex colour

    // A primitive on its way from the file into `out`: read one after the other, completed side by side.
    struct Part {
        const cgltf_primitive* source = nullptr;
        const MaterialUse* use = nullptr;
        std::vector<ModelVertex> vertices;
        std::vector<uint32_t> indices;
        std::vector<SkinWeights> skin;          // of each vertex in the file, if there is a skin,
        std::vector<uint32_t> of_file;          // and which of those each corner had
        uint32_t material = 0;
        std::string mesh_name;
        bool has_normals = false, has_tangents = false;
        uint64_t budget = 0;                    // for exact tangents
        bool averaged = false;                  // they were too expensive
        uint32_t zero_area = 0;
    };
    std::vector<Part> parts;
    size_t part_vertices = 0, part_indices = 0;

    int texture(const cgltf_texture_view& view, bool srgb, TextureUse use);
    void texture_roles();
    void unsupported_extensions(const cgltf_material& source, bool glass, const MaterialData& leaf);
    void leaf_from(const cgltf_material& source, MaterialData& m);
    bool glass_from(const cgltf_material& source, MaterialData& m);
    void clear_body(const cgltf_material& source, MaterialData& m);
    bool materials();
    void decode_pictures();
    bool bake(size_t number, uint32_t cores);
    void bake_textures();
    size_t picture_work() const { return settings.bake ? out.textures.size() : pictures.size(); }
    void images_begin();
    bool images_end();
    const char* unreadable(const cgltf_accessor& accessor, cgltf_type type, std::vector<float>& values) const;
    bool attribute(const cgltf_accessor* accessor, cgltf_type type, std::vector<float>& values, const char* thing = "a vertex attribute");
    bool material_of(const cgltf_primitive& source, const char* mesh_name, uint32_t& material);
    bool primitive(const cgltf_primitive& source, const char* mesh_name, bool skinned);
    bool wants_exact_tangents(const Part& part) const { return !(part.has_tangents && part.has_normals) && out.materials[part.material].tex_normal >= 0; }
    void complete(Part& part) const;
    bool append_all();
    std::string read(Part& part) const;
    bool complete_all();
    bool weights_of(const cgltf_primitive& source, const char* mesh_name, std::vector<SkinWeights>& of);
    bool skins(const std::vector<uint32_t>& moving_of);
    bool animations(std::vector<uint32_t>& pose_of);
    void keep_what_shows();
    void find_travellers();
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
int Loader::texture(const cgltf_texture_view& view, bool srgb, TextureUse use)
{
    if (!view.texture || !view.texture->image) return -1;
    SamplerDesc sampler;
    if (const cgltf_sampler* s = view.texture->sampler) {
        sampler = {wrap_mode(s->wrap_s), wrap_mode(s->wrap_t), s->mag_filter == cgltf_filter_type_nearest};
    }
    cgltf_image* image = view.texture->image;
    if (image->uri && std::strncmp(image->uri, "data:", 5) != 0) {
        image = image_files.try_emplace(image->uri, image).first->second;   // the same file listed twice
    }
    const auto key = std::make_tuple(image, srgb, int(sampler.u), int(sampler.v), sampler.nearest);
    const auto [it, added] = texture_index.try_emplace(key, static_cast<int>(out.textures.size()));
    if (added) {
        out.textures.push_back({.srgb = srgb, .sampler = sampler});
        const auto [picture, first] = picture_index.try_emplace(image, pictures.size());
        if (first) pictures.push_back({image, {}});
        pictures[picture->second].second.push_back(it->second);
        texture_images.push_back(image);
    }
    out.textures[static_cast<size_t>(it->second)].role.uses |= use;
    return it->second;
}

// book-begin: uv-mapping
UvMapping uv_mapping(const cgltf_texture_view& view)
{
    UvMapping m = {.set = view.texcoord};
    if (view.has_transform) {
        const cgltf_texture_transform& t = view.transform;
        if (t.has_texcoord) m.set = t.texcoord;
        const float c = std::cos(t.rotation), s = std::sin(t.rotation);
        // Scaled, then turned, then moved. Columns: what u, v and 1 become.
        // The extension's formula turns the other way than its own example;
        // this is the example's way and that of Khronos' viewer.
        m.transform = glm::mat3x2(c * t.scale[0], -s * t.scale[0], s * t.scale[1], c * t.scale[1], t.offset[0], t.offset[1]);
    }
    return m;
}
// book-end: uv-mapping

// Extensions that make a material look different from what we draw. Values
// that change nothing (a clear coat of strength 0) are fine.
void Loader::unsupported_extensions(const cgltf_material& m, bool glass, const MaterialData& leaf)
{
    const auto lack = [&](bool used, const char* extension, const char* effect) {
        if (!used) return;
        lacking.insert(extension);
        warnings.add(std::format("{} is not supported, {}", extension, effect), m.name);
    };
    const cgltf_pbr_metallic_roughness& pbr = m.pbr_metallic_roughness;
    // These speak about what is not metal.
    const bool all_metal = !(m.has_pbr_specular_glossiness && !m.has_pbr_metallic_roughness) &&
                           (!m.has_pbr_metallic_roughness || (pbr.metallic_factor >= 1.0f && !pbr.metallic_roughness_texture.texture));
    const auto any = [](const float (&colour)[3], float neutral) {
        return colour[0] != neutral || colour[1] != neutral || colour[2] != neutral;
    };
    const cgltf_specular& s = m.specular;
    lack(m.has_ior && !all_metal && !glass && m.ior.ior != 1.5f, "KHR_materials_ior", "drawn with the usual index of refraction 1.5");
    lack(m.has_specular && !all_metal && !leaf.bare &&
             (s.specular_factor != 1.0f || any(s.specular_color_factor, 1.0f) || s.specular_texture.texture || s.specular_color_texture.texture),
         "KHR_materials_specular", "drawn with the usual reflection of 4 %");
    lack(m.has_clearcoat && m.clearcoat.clearcoat_factor != 0.0f, "KHR_materials_clearcoat", "drawn without the coat");
    lack(m.has_transmission && !all_metal && !glass && m.transmission.transmission_factor != 0.0f, "KHR_materials_transmission", "drawn opaque");
    lack(m.has_diffuse_transmission && !all_metal && !(leaf.leaf > 0.0f) && m.diffuse_transmission.diffuse_transmission_factor != 0.0f,
         "KHR_materials_diffuse_transmission", "drawn opaque");
    lack(m.has_volume && !all_metal && !glass && m.volume.thickness_factor != 0.0f, "KHR_materials_volume", "drawn as a surface");
    lack(m.has_sheen && any(m.sheen.sheen_color_factor, 0.0f), "KHR_materials_sheen", "drawn without it");
    lack(m.has_iridescence && m.iridescence.iridescence_factor != 0.0f, "KHR_materials_iridescence", "drawn without it");
    lack(m.has_anisotropy && m.anisotropy.anisotropy_strength != 0.0f, "KHR_materials_anisotropy", "drawn equally rough in all directions");
    lack(m.has_dispersion && m.dispersion.dispersion != 0.0f, "KHR_materials_dispersion", "drawn without it");
    lack(m.has_pbr_specular_glossiness && !m.has_pbr_metallic_roughness, "KHR_materials_pbrSpecularGlossiness",
         "drawn as if nothing were said about the surface");
}

// book-begin: load-pane
// Glass that is thin and clear, all of it: light goes straight through. What
// else a file may do with it (a picture that says where it is clear, holes,
// a glow) leaves it as solid as it would be without the extension. With a
// thickness (KHR_materials_volume) it is no sheet but a closed body, and bends light.
bool Loader::glass_from(const cgltf_material& source, MaterialData& m)
{
    const cgltf_transmission& t = source.transmission;
    if (!source.has_transmission || source.unlit || !(t.transmission_factor >= 0.5f) || t.transmission_texture.texture || m.alpha_mask ||
        m.metallic >= 1.0f || m.emissive != glm::vec3(0.0f)) {
        return false;
    }
    if (t.transmission_factor < 1.0f) warnings.add("glass that lets only part of the light through is drawn as clear as glass can be", source.name);
    float refraction = source.has_ior ? source.ior.ior : 1.5f;
    if (!(refraction >= 1.0f && refraction <= kMostRefraction)) {
        warnings.add("glass has an index of refraction that no glass has; 1.5 is used", source.name);
        refraction = 1.5f;
    }
    // A tint takes light away. And a pane has no back.
    for (int c = 0; c < 3; ++c) m.base_color[c] = std::clamp(m.base_color[c], 0.0f, 1.0f);
    m.base_color.a = 1.0f;
    m.metallic = m.porosity = m.grain = 0.0f;
    if (source.has_volume && source.volume.thickness_factor > 0.0f && std::isfinite(source.volume.thickness_factor)) {
        if (out.materials.size() <= kMostClearMaterial) {
            m.clear = refraction;
            clear_body(source, m);
            return true;
        }
        warnings.add("solid glass is drawn as a thin pane: only the first 1000 materials of a file may be solid glass", source.name);
    }
    m.pane = refraction;
    m.double_sided = true;
    return true;
}
// book-end: load-pane
// book-begin: load-clear
// A file says after which way through the glass which colour is left. By the law of Beer and
// Lambert twice the way takes the same share twice, so that is a power of what one
// centimetre leaves, and that is what we keep. The base colour is meant to tint each face; we
// spread it over the thickness that the file names.
void Loader::clear_body(const cgltf_material& source, MaterialData& m)
{
    const cgltf_volume& v = source.volume;
    if (v.thickness_texture.texture) warnings.add("the thickness of a clear body is that of its shape, not that of a picture", source.name);
    if (source.normal_texture.texture || source.pbr_metallic_roughness.base_color_texture.texture) warnings.add("pictures on a clear body are left out", source.name);
    for (int c = 0; c < 3; ++c) {
        float left = std::pow(m.base_color[c], 0.01f / v.thickness_factor);
        if (v.attenuation_distance > 0.0f) left *= std::pow(std::clamp(v.attenuation_color[c], 0.0f, 1.0f), 0.01f / v.attenuation_distance);
        m.base_color[c] = std::isfinite(left) ? std::clamp(left, 0.0f, 1.0f) : 1.0f;
    }
    m.double_sided = false;
}
// book-end: load-clear
// book-begin: load-leaf
// Leaves, petals, paper: part of the light goes through and is scattered on the far side. The file gives that light a colour of its own, picture included. Ours has
// the picture of the base colour, times a tint, which is what a leaf needs. And things without a skin: of a meadow half a kilometre away
// no blade mirrors the horizon as a flat sheet would.
void Loader::leaf_from(const cgltf_material& source, MaterialData& m)
{
    const cgltf_diffuse_transmission& t = source.diffuse_transmission;
    const cgltf_specular& s = source.specular;
    const bool lets_through = source.has_diffuse_transmission && t.diffuse_transmission_factor > 0.0f, bare = source.has_specular && s.specular_factor == 0.0f && !s.specular_texture.texture;
    if (!(lets_through || bare) || source.unlit || m.metallic >= 1.0f) return;
    if (m.emissive != glm::vec3(0.0f) || out.materials.size() > kMostLeafMaterial) {
        warnings.add("a leaf that glows, or is not among the first 2000 materials, is drawn like any other surface", source.name);
        return;
    }
    m.bare = bare;
    m.metallic = 0.0f;
    if (!lets_through) return;
    m.leaf = std::min(t.diffuse_transmission_factor, 1.0f);
    const cgltf_texture* picture = source.has_pbr_metallic_roughness ? source.pbr_metallic_roughness.base_color_texture.texture : nullptr;
    if (t.diffuse_transmission_texture.texture || t.diffuse_transmission_color_texture.texture != picture) {
        warnings.add("the light that a leaf lets through has the picture of its base colour, not one of its own", source.name);
    }
    for (int c = 0; c < 3; ++c) {
        const float tint = t.diffuse_transmission_color_factor[c] / m.base_color[c];
        m.leaf_tint[c] = std::isfinite(tint) ? std::clamp(tint, 0.0f, 16.0f) : 0.0f;
    }
}
// book-end: load-leaf

// glTF has no words for what rain does to a material, so our own files use
// "extras", which anybody may fill with anything.
float number_in(const char* extras, std::string_view quoted_name, float otherwise)
{
    const char* at = extras ? std::strstr(extras, quoted_name.data()) : nullptr;
    if (!at) return otherwise;
    at += quoted_name.size();
    at += std::strspn(at, " \t\r\n:");
    char* end = nullptr;
    const float value = std::strtof(at, &end);
    return end != at && std::isfinite(value) ? value : otherwise;
}

// What a mesh says about wind. cgltf copies the "extras" of everything but meshes; of those it only tells where they are.
Windy windy_of(const cgltf_data& data, const cgltf_mesh& mesh)
{
    const size_t begin = mesh.extras.start_offset, end = mesh.extras.end_offset;
    if (!data.json || begin >= end || end > data.json_size) return Windy::No;
    const float windy = number_in(std::string(data.json + begin, end - begin).c_str(), "\"windy\"", 0.0f);
    return windy == 1.0f ? Windy::Grass : windy == 2.0f ? Windy::Tree : Windy::No;
}

bool Loader::materials()
{
    for (size_t i = 0; i < data->materials_count; ++i) {
        const cgltf_material& source = data->materials[i];
        const cgltf_pbr_metallic_roughness& pbr = source.pbr_metallic_roughness;
        MaterialData m;
        MaterialUse use = {.unlit = source.unlit != 0};
        if (source.has_pbr_metallic_roughness) {
            m.base_color = {pbr.base_color_factor[0], pbr.base_color_factor[1], pbr.base_color_factor[2],
                            pbr.base_color_factor[3]};
            m.metallic = pbr.metallic_factor;
            m.roughness = pbr.roughness_factor;
        }
        m.emissive = {source.emissive_factor[0], source.emissive_factor[1], source.emissive_factor[2]};
        if (source.has_emissive_strength) m.emissive *= source.emissive_strength.emissive_strength;
        m.normal_scale = source.normal_texture.texture ? source.normal_texture.scale : 1.0f;
        m.occlusion_strength = source.occlusion_texture.texture ? source.occlusion_texture.scale : 1.0f;
        m.alpha_mask = source.alpha_mode == cgltf_alpha_mode_mask;
        m.alpha_cutoff = source.alpha_cutoff;
        m.double_sided = source.double_sided != 0;
        // Without a word: what is rough and no metal is porous.
        m.porosity = std::clamp(number_in(source.extras.data, "\"porosity\"", (1.0f - m.metallic) * glm::smoothstep(0.4f, 0.8f, m.roughness)), 0.0f, 1.0f);
        m.grain = std::clamp(number_in(source.extras.data, "\"grain\"", 0.0f), 0.0f, 1.0f);
        m.sheltered = number_in(source.extras.data, "\"sheltered\"", 0.0f) > 0.0f;
        m.soft = number_in(source.extras.data, "\"soft\"", m.alpha_mask ? 1.0f : 0.0f) > 0.0f;
        const bool glass = glass_from(source, m);
        if (!glass) leaf_from(source, m);
        if (source.alpha_mode == cgltf_alpha_mode_blend && !glass) warnings.add("a transparent material is drawn opaque", source.name);

        // The first texture there is decides about the coordinates. One that
        // needs others would land in the wrong places: better none.
        const auto fits_in = [&](const cgltf_texture_view& view, const char* label) {
            if (!view.texture) return false;
            if (!view.texture->image) {
                warnings.add("a texture has no PNG or JPEG image and is ignored", source.name);
                return false;
            }
            const UvMapping uv = uv_mapping(view);
            if (!use.textured) {
                use.textured = true;
                use.uv = uv;
            }
            if (uv == use.uv) return true;
            if (uv.transform != use.uv.transform) lacking.insert("KHR_texture_transform");
            warnings.add(std::format("the {} texture is placed differently from the material's first texture (another "
                                     "KHR_texture_transform or set of coordinates), which is not supported; left out", label),
                         source.name);
            return false;
        };
        if (source.has_pbr_metallic_roughness && fits_in(pbr.base_color_texture, "base colour")) {
            m.tex_base_color = texture(pbr.base_color_texture, true, kUseColor);
        }
        if (source.unlit) {
            // Always in its own colour. Nearest to that comes black metal,
            // which reflects next to nothing, glowing in that colour.
            warnings.add("KHR_materials_unlit is drawn as a black surface that glows, so exposure changes it", source.name);
            m.emissive = glm::vec3(m.base_color);
            m.tex_emissive = m.tex_base_color;
            m.base_color = glm::vec4(0, 0, 0, m.base_color.a);
            m.metallic = m.roughness = m.normal_scale = m.occlusion_strength = 1.0f;
        } else {
            unsupported_extensions(source, glass, m);
            if (source.has_pbr_metallic_roughness && pbr.metallic_roughness_texture.texture) {
                if (fits_in(pbr.metallic_roughness_texture, "roughness")) {
                    m.tex_metal_rough = texture(pbr.metallic_roughness_texture, false, kUseMetalRough);
                } else if (pbr.metallic_roughness_texture.texture->image) {
                    m.metallic = 0.0f;   // the texture would have said where; most things are not metal
                }
            }
            if (fits_in(source.normal_texture, "normal")) m.tex_normal = texture(source.normal_texture, false, kUseNormal);
            if (fits_in(source.emissive_texture, "emissive")) m.tex_emissive = texture(source.emissive_texture, true, kUseColor);
            else if (source.emissive_texture.texture && source.emissive_texture.texture->image) m.emissive = glm::vec3(0.0f);
            if (fits_in(source.occlusion_texture, "occlusion")) m.tex_occlusion = texture(source.occlusion_texture, false, kUseOcclusion);
            if (m.tex_normal < 0) m.normal_scale = 1.0f;
            if (m.tex_occlusion < 0) m.occlusion_strength = 1.0f;
            if (m.clear > 0.0f) {
                m.tex_base_color = m.tex_metal_rough = m.tex_normal = m.tex_occlusion = -1;
                m.normal_scale = m.occlusion_strength = 1.0f;
            }
        }
        // Written so that NaN fails too.
        const auto sane = [](std::initializer_list<float> values) {
            return std::all_of(values.begin(), values.end(), [](float v) { return std::abs(v) <= kMaxNumber; });
        };
        if (!sane({m.base_color.r, m.base_color.g, m.base_color.b, m.base_color.a, m.emissive.r, m.emissive.g, m.emissive.b,
                   m.metallic, m.roughness, m.normal_scale, m.occlusion_strength, m.alpha_cutoff})) {
            log_error("cannot load '{}': material '{}' has an impossible value", name, printable(source.name));
            return false;
        }
        if (source.name) m.name = source.name;
        out.materials.push_back(std::move(m));
        uses.push_back(use);
    }
    out.materials.push_back({});   // for primitives without one
    uses.push_back({});
    texture_roles();

    // "Required" means: rather not at all than wrongly.
    for (size_t i = 0; i < data->extensions_required_count; ++i) {
        if (lacking.contains(std::string_view(data->extensions_required[i]))) {
            log_error("cannot load '{}': it needs the glTF extension {} in a way that is not supported", name,
                      data->extensions_required[i]);
            return false;
        }
    }
    return true;
}

// The file of one picture, wherever it is stored, and a name for messages.
bool picture_bytes(const fs::path& gltf_file, const cgltf_image& image, std::vector<uint8_t>& bytes, std::string& label)
{
    label = image.name ? image.name : image.uri && std::strlen(image.uri) < 200 ? image.uri : "(embedded)";
    if (image.buffer_view) {
        const uint8_t* data = cgltf_buffer_view_data(image.buffer_view);
        if (data) bytes.assign(data, data + image.buffer_view->size);
        return data != nullptr;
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
        void* unpacked = nullptr;
        if (cgltf_load_buffer_base64(&options, size, text, &unpacked) != cgltf_result_success) return false;
        const std::unique_ptr<void, decltype(&std::free)> owner(unpacked, std::free);
        bytes.assign(static_cast<const uint8_t*>(unpacked), static_cast<const uint8_t*>(unpacked) + size);
        return true;
    }
    std::string uri = image.uri;
    uri.resize(cgltf_decode_uri(uri.data()));      // %20 and the like; the result is UTF-8
    const fs::path path = gltf_file.parent_path() / path_from_text(uri);
    label = path_text(path);
    if (read_file(path, bytes)) return true;
    log_error("cannot read image '{}': the file cannot be opened", label);
    return false;
}

struct Picture {
    std::vector<uint8_t> file;       // as stored: PNG or JPEG
    std::string label;
    std::vector<uint8_t> rgba;
    uint32_t width = 0, height = 0;
    bool open(const fs::path& gltf_file, const cgltf_image& image) { return picture_bytes(gltf_file, image, file, label); }
    bool unpack() { return read_image_memory(file.data(), file.size(), label.c_str(), width, height, rgba); }
    Pixels pixels() const { return {rgba.data(), width, height}; }
};

// What is known about the use of each texture once all materials are read.
void Loader::texture_roles()
{
    std::vector<bool> paired(out.textures.size());
    for (const MaterialData& m : out.materials) {
        if (m.alpha_mask && m.tex_base_color >= 0) {
            TextureRole& role = out.textures[static_cast<size_t>(m.tex_base_color)].role;
            // Several materials may cut the same texture differently; the first wins.
            if (!(role.uses & kUseMask)) role.alpha_cutoff = m.base_color.a > 0.0f ? m.alpha_cutoff / m.base_color.a : 2.0f;
            role.uses |= kUseMask;
        }
        if (m.tex_metal_rough >= 0) {
            // Small levels take in the roughness that their normal map lost.
            // Only if every material pairs the two alike.
            const size_t number = static_cast<size_t>(m.tex_metal_rough);
            TextureRole wanted = out.textures[number].role;
            wanted.normal_map = m.tex_normal;
            wanted.normal_scale = m.normal_scale;
            wanted.roughness = m.roughness;
            TextureRole& role = out.textures[number].role;
            if (!paired[number]) role = wanted;
            else if (!(role == wanted)) role.normal_map = -1;
            paired[number] = true;
        }
    }
}

// Raised whenever the same picture and role lead to other bytes than before.
constexpr uint64_t kBakeVersion = 1;

// book-begin: bake
// One texture, ready for the GPU: from the cache if it has been made before,
// and then the picture is not even unpacked.
bool Loader::bake(size_t number, uint32_t cores)
{
    TextureData& texture = out.textures[number];
    const TextureRole& role = texture.role;
    Picture picture, normals;
    if (!picture.open(file, *texture_images[number])) return false;
    const bool with_normals = role.normal_map >= 0;
    if (with_normals && !normals.open(file, *texture_images[static_cast<size_t>(role.normal_map)])) return false;

    // The key: everything that has a say in the result.
    std::string key;
    if (!settings.cache.empty()) {
        const std::string rest = std::format("{} {} {} {} {} {} {} {}", kBakeVersion, settings.compress, texture.srgb, role.uses,
                                             role.uses & kUseMask ? role.alpha_cutoff : 0.0f, with_normals,
                                             with_normals ? role.normal_scale : 0.0f, with_normals ? role.roughness : 0.0f);
        for (uint64_t seed : {1, 2}) {
            uint64_t h = hash_bytes({reinterpret_cast<const uint8_t*>(rest.data()), rest.size()}, seed);
            h = hash_bytes(picture.file, h);
            if (with_normals) h = hash_bytes(normals.file, h);
            key += std::format("{:016x}", h);
        }
        if (texture_cache_load(settings.cache, key, texture.baked)) {
            const TextureLevel& first = texture.baked.levels[0];
            texture.width = first.width;
            texture.height = first.height;
            if (texture.baked.srgb == texture.srgb &&
                texture.baked.format == texture_format(role, first.width, first.height, settings.compress)) {
                return true;
            }
        }
    }
    if (!picture.unpack() || (with_normals && !normals.unpack())) return false;
    if (std::max(picture.width, picture.height) > kMaxTextureSize) {
        log_error("cannot use image '{}': more than {} pixels a side", picture.label, kMaxTextureSize);
        return false;
    }
    texture.width = picture.width;
    texture.height = picture.height;
    ++baked_new;
    const TextureFormat format = texture_format(role, picture.width, picture.height, settings.compress);
    if (settings.impatient && !key.empty() && format != TextureFormat::Rgba8) {
        texture.baked = texture_bake(picture.pixels(), texture.srgb, role, normals.pixels(), false, cores);
        if ((uncompressed_bytes += texture.baked.bytes.size()) <= kMostUncompressed) {
            const std::lock_guard lock(uncompressed_mutex);
            out.uncompressed.push_back({static_cast<uint32_t>(number), format, std::move(key)});
            return true;
        }
        texture.baked = texture_compress(texture.baked, format, cores);
    } else {
        texture.baked = texture_bake(picture.pixels(), texture.srgb, role, normals.pixels(), settings.compress, cores);
    }
    if (!key.empty()) texture_cache_store(settings.cache, key, texture.baked);
    return true;
}
// book-end: bake

// Takes textures until none is left. A model with few textures leaves cores
// idle; they help with the blocks of each.
void Loader::bake_textures()
{
    const uint32_t cores = work_threads();
    const uint32_t each = std::max(cores / static_cast<uint32_t>(std::max<size_t>(out.textures.size(), 1)), 1u);
    for (size_t i = next_picture++; i < out.textures.size() && pictures_ok; i = next_picture++) {
        try {
            if (!bake(i, each)) pictures_ok = false;
        } catch (const std::exception& e) {   // an exception leaving a thread would end the program
            log_error("{}: a texture cannot be loaded: {}", name, e.what());
            pictures_ok = false;
        }
    }
}

// Takes pictures until none is left. The same picture used as a colour and
// as data is unpacked once and copied, which costs next to nothing.
void Loader::decode_pictures()
{
    if (settings.bake) return bake_textures();
    for (size_t i = next_picture++; i < pictures.size() && pictures_ok; i = next_picture++) {
        const auto& [image, users] = pictures[i];
        // An exception leaving a thread would end the program.
        try {
            TextureData& first = out.textures[static_cast<size_t>(users[0])];
            Picture picture;
            if (!picture.open(file, *image) || !picture.unpack()) pictures_ok = false;
            first.width = picture.width;
            first.height = picture.height;
            first.rgba = std::move(picture.rgba);
            for (size_t k = 1; k < users.size(); ++k) {
                TextureData& other = out.textures[static_cast<size_t>(users[k])];
                other.width = first.width;
                other.height = first.height;
                other.rgba = first.rgba;
            }
        } catch (const std::exception& e) {
            log_error("{}: a texture cannot be loaded: {}", name, e.what());
            pictures_ok = false;
        }
    }
}

// Unpacking PNG and JPEG is most of the loading time and each picture is
// independent, so the processor cores share the work, while this thread
// goes on with the geometry.
void Loader::images_begin()
{
    const size_t count = std::clamp<size_t>(std::thread::hardware_concurrency(), 2, 16) - 1;
    for (size_t i = 0; i < std::min(count, picture_work()); ++i) threads.emplace_back([this] { decode_pictures(); });
}

bool Loader::images_end()
{
    decode_pictures();
    threads.clear();   // waits for them
    if (!pictures_ok) log_error("cannot load '{}': a texture is missing or damaged", name);
    return pictures_ok;
}

const cgltf_accessor* find_attribute(const cgltf_primitive& primitive, cgltf_attribute_type type, int set = 0)
{
    for (size_t i = 0; i < primitive.attributes_count; ++i) {
        if (primitive.attributes[i].type == type && primitive.attributes[i].index == set) return primitive.attributes[i].data;
    }
    return nullptr;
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

// All values of one attribute, whatever they are stored as. Null, or why they
// cannot be had.
const char* Loader::unreadable(const cgltf_accessor& from, cgltf_type type, std::vector<float>& values) const
{
    const cgltf_accessor* accessor = &from;
    if (accessor->type != type) return "has the wrong type";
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
    if (!ok) return "cannot be read";
    // Written so that NaN fails too.
    const bool plain = std::all_of(values.begin(), values.end(), [](float v) { return std::abs(v) <= kMaxNumber; });
    return plain ? nullptr : "has an impossible value (infinite, undefined or huge)";
}

// The same for what a model cannot do without.
bool Loader::attribute(const cgltf_accessor* accessor, cgltf_type type, std::vector<float>& values, const char* thing)
{
    const char* problem = accessor ? unreadable(*accessor, type, values) : nullptr;
    if (problem) log_error("cannot load '{}': {} {}", name, thing, problem);
    return !problem;
}

// The number of a primitive's material. If all its vertices have the same
// colour, that is a copy of the material with this colour in it.
bool Loader::material_of(const cgltf_primitive& source, const char* mesh_name, uint32_t& material)
{
    material = static_cast<uint32_t>(source.material ? cgltf_material_index(data, source.material) : data->materials_count);
    const cgltf_accessor* accessor = find_attribute(source, cgltf_attribute_type_color);
    if (!accessor) return true;
    std::vector<float> values;
    const size_t components = accessor->type == cgltf_type_vec4 ? 4 : 3;
    if (!attribute(accessor, components == 4 ? cgltf_type_vec4 : cgltf_type_vec3, values)) return false;
    std::array<float, 4> colour = {1, 1, 1, 1};
    for (size_t i = 0; i < values.size(); ++i) {
        const float value = std::clamp(values[i], 0.0f, 1.0f);
        if (i < components) colour[i] = value;
        if (std::abs(value - colour[i % components]) > 1e-4f) {
            warnings.add("vertex colours that differ within one part of a mesh are not supported and ignored", mesh_name);
            return true;
        }
    }
    if (colour == std::array<float, 4>{1, 1, 1, 1}) return true;
    if (out.materials[material].clear > 0.0f && out.materials.size() > kMostClearMaterial) return true;      // its copy would be no clear body
    const auto [it, added] = tinted.try_emplace({material, colour}, static_cast<uint32_t>(out.materials.size()));
    if (added) {
        MaterialData m = out.materials[material];
        m.base_color *= glm::make_vec4(colour.data());
        if (uses[material].unlit) m.emissive *= glm::make_vec3(colour.data());   // where its colour went
        out.materials.push_back(m);
    }
    material = it->second;
    return true;
}

// On which joints each vertex of the file hangs.
bool Loader::weights_of(const cgltf_primitive& source, const char* mesh_name, std::vector<SkinWeights>& of)
{
    const cgltf_accessor* joints = find_attribute(source, cgltf_attribute_type_joints);
    const cgltf_accessor* weights_in = find_attribute(source, cgltf_attribute_type_weights);
    std::vector<float> j_values, w_values;
    if (!attribute(joints, cgltf_type_vec4, j_values, "the joints of a skin") || !attribute(weights_in, cgltf_type_vec4, w_values, "the weights of a skin")) {
        return false;
    }
    if (find_attribute(source, cgltf_attribute_type_joints, 1)) {
        warnings.add("more than four joints per vertex: the others are ignored", mesh_name);
    }
    if (!joints || !weights_in) {
        warnings.add("a mesh with a skin says nothing about its joints, all of it hangs on the first", mesh_name);
        for (SkinWeights& w : of) w.weights[0] = 65535;
        return true;
    }
    bool all = true;
    for (size_t i = 0; i < of.size(); ++i) all = skin_weights(&j_values[i * 4], &w_values[i * 4], of[i]) && all;
    if (!all) warnings.add("vertices without usable weights hang on the first joint of their skin", mesh_name);
    return true;
}

// One after the other: what depends on the order, and whether all of it may be read at all.
bool Loader::primitive(const cgltf_primitive& source, const char* mesh_name, bool skinned)
{
    const MaterialUse& use = uses[source.material ? cgltf_material_index(data, source.material) : data->materials_count];
    uint32_t material = 0;
    if (!material_of(source, mesh_name, material)) return false;
    if (source.indices && (source.indices->is_sparse || !source.indices->buffer_view)) {
        log_error("cannot load '{}': mesh '{}' has indices stored in a way that is not supported", name, mesh_name);
        return false;
    }
    if (use.textured && !find_attribute(source, cgltf_attribute_type_texcoord, use.uv.set)) {
        warnings.add("a textured part of a mesh lacks the texture coordinates its material asks for", mesh_name);
    }
    const size_t vertex_count = find_attribute(source, cgltf_attribute_type_position)->count, corners = (source.indices ? source.indices->count : vertex_count) / 3 * 3;
    const bool has_normals = find_attribute(source, cgltf_attribute_type_normal) != nullptr;
    // Several primitives may share their vertices, so a small file could ask for any amount.
    part_vertices += has_normals ? vertex_count : corners;
    part_indices += corners;
    if (vertex_count > kMaxVertices || part_vertices > kMaxVertices || part_indices > kMaxVertices * 3) {
        log_error("cannot load '{}': more than {} vertices", name, kMaxVertices);
        return false;
    }
    std::vector<SkinWeights> skin(skinned ? vertex_count : 0);
    if (skinned && !weights_of(source, mesh_name, skin)) return false;
    parts.push_back({
        .source = &source,
        .use = &use,
        .skin = std::move(skin),
        .material = material,
        .mesh_name = mesh_name,
        .has_normals = has_normals,
        .has_tangents = find_attribute(source, cgltf_attribute_type_tangent) != nullptr,
    });
    return true;
}

// Side by side: the numbers themselves. Returns why they cannot be had, or nothing.
std::string Loader::read(Part& part) const
{
    const cgltf_primitive& source = *part.source;
    const cgltf_accessor* uvs = find_attribute(source, cgltf_attribute_type_texcoord, part.use->uv.set);
    std::vector<float> p_values, n_values, t_values, uv_values;
    const struct { const cgltf_accessor* from; cgltf_type type; std::vector<float>& to; } wanted[] = {
        {find_attribute(source, cgltf_attribute_type_position), cgltf_type_vec3, p_values}, {find_attribute(source, cgltf_attribute_type_normal), cgltf_type_vec3, n_values},
        {find_attribute(source, cgltf_attribute_type_tangent), cgltf_type_vec4, t_values}, {uvs, cgltf_type_vec2, uv_values}};
    for (const auto& w : wanted) {
        if (const char* why = w.from ? unreadable(*w.from, w.type, w.to) : nullptr) return std::format("a vertex attribute {}", why);
    }

    const size_t vertex_count = p_values.size() / 3;
    std::vector<uint32_t>& indices = part.indices;
    indices.resize((source.indices ? source.indices->count : vertex_count) / 3 * 3);
    const size_t all = source.indices ? source.indices->count : vertex_count;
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

// What a file has left out. Needs nothing but the part itself, so many can be completed at the same time.
void Loader::complete(Part& part) const
{
    std::vector<ModelVertex>& vertices = part.vertices;
    std::vector<uint32_t>& indices = part.indices;
    if (part.has_tangents && part.has_normals) {
        // Files are not always careful; a zero tangent would give NaN.
        for (ModelVertex& v : vertices) {
            v.tangent = glm::vec4(usable_tangent(v.normal, glm::vec3(v.tangent)), v.tangent.w < 0.0f ? -1.0f : 1.0f);
        }
    } else {
        // Only a normal map makes the exact tangents worth their time and
        // the vertices they may add.
        TangentResult result = TangentResult::NoTextureCoordinates;
        if (wants_exact_tangents(part)) result = tangents_mikktspace(vertices, indices, part.budget);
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
bool Loader::complete_all()
{
    std::vector<uint32_t> order(parts.size());
    std::iota(order.begin(), order.end(), 0u);
    std::ranges::stable_sort(order, std::greater<>(), [&](uint32_t i) { return parts[i].source->indices ? parts[i].source->indices->count : find_attribute(*parts[i].source, cgltf_attribute_type_position)->count; });
    const uint32_t count = static_cast<uint32_t>(parts.size());
    std::vector<std::string> problems(count);
    share_work(count, work_threads(), [&](uint32_t i) {
        Part& part = parts[order[i]];
        problems[order[i]] = read(part);
        if (!problems[order[i]].empty()) return;
        if (!part.has_normals) flatten(part.vertices, part.indices);
        if (wants_exact_tangents(part)) part.budget = tangents_steps(part.vertices, part.indices);
    });
    if (const auto first = std::ranges::find_if(problems, [](const std::string& p) { return !p.empty(); }); first != problems.end()) {
        log_error("cannot load '{}': {}", name, *first);
        return false;
    }
    uint64_t left = kTangentBudget;
    for (Part& part : parts) {
        if (part.budget > left) part.budget = 0;
        left -= part.budget;
    }
    share_work(count, work_threads(), [&](uint32_t i) { complete(parts[order[i]]); });
    return append_all();
}

// One after the other in the model's buffers.
bool Loader::append_all()
{
    size_t vertices = out.vertices.size(), indices = out.indices.size();
    const size_t first = out.primitives.size();
    for (Part& part : parts) {
        if (part.averaged) warnings.add("too many triangles meet in one place for exact tangents; averaged ones are used", part.mesh_name.c_str());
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
        if (vertices > kMaxVertices || indices > kMaxVertices * 3) {
            log_error("cannot load '{}': more than {} vertices", name, kMaxVertices);
            return false;
        }
    }
    out.vertices.resize(vertices);
    out.indices.resize(indices);
    share_work(static_cast<uint32_t>(parts.size()), work_threads(), [&](uint32_t i) {
        Part& part = parts[i];
        Primitive& p = out.primitives[first + i];
        if (!part.vertices.empty()) p.min = p.max = part.vertices[0].position;
        for (const ModelVertex& v : part.vertices) p.min = glm::min(p.min, v.position), p.max = glm::max(p.max, v.position);
        std::ranges::copy(part.vertices, out.vertices.begin() + p.first_vertex);
        std::ranges::copy(part.indices, out.indices.begin() + p.first_index);
        part = {};
    });
    return true;
}
// book-end: complete-all

// Reads all keys. pose_of: which of the poses each node of the file has, kNoNode
// for most. A model can be shown without its movement, so channels with damaged
// keys are left out with a warning. What a file names many times is read,
// checked and corrected once.
bool Loader::animations(std::vector<uint32_t>& pose_of)
{
    AnimationData& a = out.animation;
    pose_of.assign(data->nodes_count, kNoNode);
    // Channels often share their times, and copies of an object their values.
    struct Known {
        uint32_t first = 0, count = 0;
        const char* problem = nullptr;
    };
    std::map<const cgltf_accessor*, Known> known_times;
    std::map<std::tuple<const cgltf_accessor*, bool, bool>, Known> known_values;       // for rotations; for cubic splines
    std::vector<float> numbers;
    const auto times_of = [&](const cgltf_accessor* input) {
        const auto [known, is_new] = known_times.try_emplace(input);
        Known& k = known->second;
        if (!is_new) return k;
        k = {static_cast<uint32_t>(a.times.size()), static_cast<uint32_t>(std::min(input->count, kMaxKeys)), nullptr};
        if (input->count == 0) k.problem = "it has no keys";
        else if (input->count > kMaxKeys - a.times.size()) k.problem = "there are too many keys";
        else if (unreadable(*input, cgltf_type_scalar, numbers)) k.problem = "its times cannot be read";
        else if (!std::is_sorted(numbers.begin(), numbers.end())) k.problem = "its keys are not in the order of time";
        else a.times.insert(a.times.end(), numbers.begin(), numbers.end());
        return k;
    };
    const auto values_of = [&](const cgltf_accessor* output, bool rotation, bool cubic) {
        const auto [known, is_new] = known_values.try_emplace({output, rotation, cubic});
        Known& k = known->second;
        if (!is_new) return k;
        k = {static_cast<uint32_t>(a.values.size()), static_cast<uint32_t>(std::min(output->count, 3 * kMaxKeys)), nullptr};
        if (output->count > 3 * kMaxKeys - a.values.size()) k.problem = "there are too many keys";
        else if (unreadable(*output, rotation ? cgltf_type_vec4 : cgltf_type_vec3, numbers)) k.problem = "its keys cannot be read";
        if (k.problem) return k;
        for (size_t n = 0; n < output->count; ++n) {
            const float* v = &numbers[n * (rotation ? 4 : 3)];
            glm::vec4 value(v[0], v[1], v[2], rotation ? v[3] : 0.0f);
            // glTF asks for quaternions of length 1; rounded numbers miss that
            // a little. Between the values of a cubic spline lie slopes.
            if (rotation && (!cubic || n % 3 == 1)) {
                if (!(glm::length(value) > 1e-3f)) {
                    a.values.resize(k.first);
                    k.problem = "it has a rotation with no direction";
                    return k;
                }
                value = glm::normalize(value);
            }
            a.values.push_back(value);
        }
        return k;
    };
    cast = only_animation == kEveryAnimation;
    if (cast) only_animation = kAllAnimations;
    if (only_animation != kAllAnimations && only_animation >= data->animations_count) {
        warnings.add(std::format("there is no animation {}, the file has {}; it is shown as without a choice", only_animation, data->animations_count), nullptr);
        only_animation = kAllAnimations;
    }
    for (size_t i = 0; i < data->animations_count; ++i) {
        if (only_animation != kAllAnimations && i != only_animation) continue;
        const cgltf_animation& source = data->animations[i];
        std::vector<const cgltf_animation_channel*> channels;
        bool taken = false;             // by an earlier animation that plays
        for (size_t k = 0; k < source.channels_count; ++k) {
            const cgltf_animation_channel& c = source.channels[k];
            if (c.target_path == cgltf_animation_path_type_weights) {
                warnings.add("an animation of a mesh's shape (morph targets) is ignored", source.name);
            } else if (!c.target_node || c.target_path == cgltf_animation_path_type_invalid) {
                warnings.add("an animation of something other than place, rotation and size is ignored", source.name);
            } else if (c.target_node->has_matrix) {   // which glTF does not allow
                warnings.add("an animation of an object that is placed by a matrix is ignored", source.name);
            } else {
                channels.push_back(&c);
                taken = taken || pose_of[cgltf_node_index(data, c.target_node)] != kNoNode;
            }
        }
        if (taken && !cast) {
            warnings.add("only the first of several animations of an object is played", source.name);
            continue;
        }
        AnimationClip clip = {.name = printable(source.name)};
        for (const cgltf_animation_channel* c : channels) {
            const bool rotation = c->target_path == cgltf_animation_path_type_rotation;
            const bool cubic = c->sampler->interpolation == cgltf_interpolation_type_cubic_spline;
            const Known times = times_of(c->sampler->input);
            const Known values = times.problem ? Known{} : values_of(c->sampler->output, rotation, cubic);
            const bool enough = uint64_t{times.count} * (cubic ? 3 : 1) <= values.count;
            const char* problem = times.problem ? times.problem : values.problem ? values.problem : enough ? nullptr : "it has fewer values than keys";
            if (problem) {
                warnings.add(std::format("a damaged part of an animation is left out: {}", problem), source.name);
                continue;
            }
            uint32_t& pose = pose_of[cgltf_node_index(data, c->target_node)];
            if (pose == kNoNode) {
                const cgltf_node& n = *c->target_node;
                pose = static_cast<uint32_t>(a.rest.size());
                a.rest.push_back({{n.translation[0], n.translation[1], n.translation[2]},
                                  glm::quat(n.rotation[3], n.rotation[0], n.rotation[1], n.rotation[2]),
                                  {n.scale[0], n.scale[1], n.scale[2]}});
            }
            clip.channels.push_back({
                .pose = pose,
                .target = rotation                                                  ? KeyTarget::Rotation
                          : c->target_path == cgltf_animation_path_type_translation ? KeyTarget::Translation
                                                                                    : KeyTarget::Scale,
                .step = cubic                                                        ? KeyStep::Cubic
                        : c->sampler->interpolation == cgltf_interpolation_type_step ? KeyStep::Step
                                                                                     : KeyStep::Linear,
                .first_key = times.first,
                .key_count = times.count,
                .first_value = values.first,
            });
            clip.length = std::max(clip.length, a.times[times.first + times.count - 1]);
        }
        if (!clip.channels.empty()) a.clips.push_back(std::move(clip));
    }
    return true;
}

// book-begin: load-skins
// Every placed mesh with a skin becomes a mesh of its own, whose vertices are
// in the world: where the joints put them at the start. If joints move, the
// undeformed vertices are kept as well. moving_of: which of the moving nodes
// each node of the file has become; joints all have.
bool Loader::skins(const std::vector<uint32_t>& moving_of)
{
    AnimationData& a = out.animation;
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    animation_worlds(a, 0.0, poses, worlds);
    std::vector<bool> moves(a.nodes.size());
    for (size_t i = 0; i < a.nodes.size(); ++i) moves[i] = a.nodes[i].pose != kNoNode || (a.nodes[i].parent != kNoNode && moves[a.nodes[i].parent]);

    std::vector<uint32_t> placed(out.meshes.size());   // how often
    for (const NodeData& node : out.nodes) ++placed[node.mesh];
    struct Known {
        SkinData skin;
        std::vector<JointMatrix> now;
        float side = 1.0f;
        bool moves = false;
        uint32_t number = kNoSkin;                      // in out.skins
    };
    std::vector<std::unique_ptr<Known>> known(data->skins_count);
    size_t bent_vertices = 0, bent_parts = 0;
    uint32_t in_world = kNoNode;                        // a moving node that never leaves the origin
    std::vector<ModelVertex> rest;
    std::vector<uint32_t> corners;
    for (NodeData& node : out.nodes) {
        if (node.skin == kNoSkin) continue;
        const cgltf_skin& source = data->skins[node.skin];
        std::unique_ptr<Known>& k = known[node.skin];
        if (!k) {
            k = std::make_unique<Known>();
            // Only as many as there are joints are read, however many the file
            // claims to have: skins can share them.
            std::vector<float> matrices;
            if (const cgltf_accessor* all = source.inverse_bind_matrices) {
                cgltf_accessor needed = *all;
                if (needed.is_sparse && needed.count > source.joints_count) {
                    log_error("cannot load '{}': a skin has more matrices than joints", name);
                    return false;
                }
                needed.count = std::min(needed.count, source.joints_count);
                if (!attribute(&needed, cgltf_type_mat4, matrices, "a skin's inverse bind matrix")) return false;
            }
            if (source.joints_count == 0 || source.joints_count > kMaxJoints || (!matrices.empty() && matrices.size() < source.joints_count * 16)) {
                log_error("cannot load '{}': a skin with {} joints", name, source.joints_count);
                return false;
            }
            for (size_t i = 0; i < source.joints_count; ++i) {
                const uint32_t joint = moving_of[cgltf_node_index(data, source.joints[i])];
                if (joint == kNoNode) {
                    log_error("cannot load '{}': a skin hangs on a node that is not in the scene", name);
                    return false;
                }
                k->skin.joints.push_back(joint);
                k->skin.inverse_bind.push_back(matrices.empty() ? glm::mat4(1.0f) : glm::make_mat4(&matrices[i * 16]));
                k->now.push_back(joint_matrix(worlds[joint], k->skin.inverse_bind.back()));
                k->moves = k->moves || moves[joint];
                if (!joint_usable(k->now.back())) {
                    log_error("cannot load '{}': a joint has an impossible position or size", name);
                    return false;
                }
            }
            k->side = skin_side(k->now);
            if (k->moves) {
                k->number = static_cast<uint32_t>(out.skins.size());
                out.skins.push_back(k->skin);
            }
        }
        const float side = k->side;
        const MeshRange from = out.meshes[node.mesh];
        const bool copy = placed[node.mesh] > 1 || side < 0.0f;     // somebody else needs it as it is
        MeshRange to = from;
        if (copy) to.first_primitive = static_cast<uint32_t>(out.primitives.size());
        for (uint32_t i = 0; i < from.primitive_count; ++i) {
            Primitive p = out.primitives[from.first_primitive + i];
            bent_vertices += std::max<size_t>(p.vertex_count, p.index_count / 3);
            if (++bent_parts > kMaxBentParts || bent_vertices > kMaxBentVertices) {
                log_error("cannot load '{}': more than {} vertices or {} parts of meshes hang on skins", name, kMaxBentVertices, kMaxBentParts);
                return false;
            }
            const auto first = out.vertices.begin() + p.first_vertex;
            rest.assign(first, first + p.vertex_count);
            const std::vector<SkinWeights> hangs(weights.begin() + p.first_vertex, weights.begin() + p.first_vertex + p.vertex_count);
            for (const SkinWeights& w : hangs) {
                for (const uint16_t joint : w.joints) {
                    if (joint < k->skin.joints.size()) continue;
                    log_error("cannot load '{}': a vertex hangs on joint {} of {}", name, joint, k->skin.joints.size());
                    return false;
                }
            }
            if (copy) {
                if (out.vertices.size() + p.vertex_count > kMaxVertices || out.indices.size() + p.index_count > kMaxVertices * 3) {
                    log_error("cannot load '{}': more than {} vertices", name, kMaxVertices);
                    return false;
                }
                p.first_vertex = static_cast<uint32_t>(out.vertices.size());
                out.vertices.insert(out.vertices.end(), rest.begin(), rest.end());
            }
            if (side < 0.0f) {
                // Turned inside out by its joints: the corners the other way
                // round, and front is front again for everybody.
                corners.assign(out.indices.begin() + p.first_index, out.indices.begin() + p.first_index + p.index_count);
                for (size_t c = 0; c + 2 < corners.size(); c += 3) std::swap(corners[c + 1], corners[c + 2]);
                p.first_index = static_cast<uint32_t>(out.indices.size());
                out.indices.insert(out.indices.end(), corners.begin(), corners.end());
            }
            for (uint32_t v = 0; v < p.vertex_count; ++v) {
                const ModelVertex there = skin_vertex(rest[v], hangs[v], k->now, side);
                out.vertices[p.first_vertex + v] = there;
                p.min = v == 0 ? there.position : glm::min(p.min, there.position);
                p.max = v == 0 ? there.position : glm::max(p.max, there.position);
            }
            const uint32_t number = copy ? static_cast<uint32_t>(out.primitives.size()) : from.first_primitive + i;
            if (copy) out.primitives.push_back(p);
            else out.primitives[number] = p;
            if (k->moves) {
                out.skinned.push_back({number, k->number, static_cast<uint32_t>(out.rest.size()), side});
                out.rest.insert(out.rest.end(), rest.begin(), rest.end());
                out.weights.insert(out.weights.end(), hangs.begin(), hangs.end());
            }
        }
        if (copy) {
            node.mesh = static_cast<uint32_t>(out.meshes.size());
            out.meshes.push_back(to);
        }
        node.world = glm::mat4(1.0f);
        node.skin = k->number;
        node.moving = kNoNode;
        if (k->moves) {
            if (in_world == kNoNode) {
                in_world = static_cast<uint32_t>(a.nodes.size());
                a.nodes.push_back({});
                a.names.emplace_back();
            }
            node.moving = in_world;
        }
    }
    return true;
}
// book-end: load-skins

// Forgets the movement of nodes that show nothing, carry nothing that does,
// and are no joints of a skin that moves.
void Loader::keep_what_shows()
{
    AnimationData& a = out.animation;
    // An object moves if a key moves it, or something it hangs on. Being a
    // joint is not enough: those are all among the moving nodes, so that their
    // places are known, also when no key ever touches them.
    std::vector<bool> keyed(a.nodes.size());
    for (size_t i = 0; i < a.nodes.size(); ++i) keyed[i] = a.nodes[i].pose != kNoNode || (a.nodes[i].parent != kNoNode && keyed[a.nodes[i].parent]);
    for (NodeData& node : out.nodes) {
        if (node.skin == kNoSkin && node.moving != kNoNode && !keyed[node.moving]) node.moving = kNoNode;
    }
    std::vector<bool> shows(a.nodes.size()), moves(a.rest.size());
    for (const NodeData& node : out.nodes) {
        if (node.moving != kNoNode) shows[node.moving] = true;
    }
    for (const SkinData& skin : out.skins) {
        for (const uint32_t joint : skin.joints) shows[joint] = true;
    }
    for (size_t i = a.nodes.size(); i-- > 0;) {       // children before parents
        if (!shows[i]) continue;
        if (a.nodes[i].parent != kNoNode) shows[a.nodes[i].parent] = true;
        if (a.nodes[i].pose != kNoNode) moves[a.nodes[i].pose] = true;
    }
    std::vector<uint32_t> number(a.nodes.size(), kNoNode);
    std::vector<MovingNode> kept;
    std::vector<std::string> names;
    for (size_t i = 0; i < a.nodes.size(); ++i) {
        if (!shows[i]) continue;
        number[i] = static_cast<uint32_t>(kept.size());
        kept.push_back(a.nodes[i]);
        names.push_back(std::move(a.names[i]));
        if (kept.back().parent != kNoNode) kept.back().parent = number[kept.back().parent];
    }
    a.nodes = std::move(kept);
    a.names = std::move(names);
    for (NodeData& node : out.nodes) {
        if (node.moving != kNoNode) node.moving = number[node.moving];
    }
    for (SkinData& skin : out.skins) {
        for (uint32_t& joint : skin.joints) joint = number[joint];
    }
    for (AnimationClip& clip : a.clips) std::erase_if(clip.channels, [&](const AnimationChannel& c) { return !moves[c.pose]; });
    std::erase_if(a.clips, [](const AnimationClip& clip) { return clip.channels.empty(); });
    if (a.clips.empty()) {
        a = {};
        for (NodeData& node : out.nodes) node.moving = kNoNode;      // of what is no longer there
    }
}

// book-begin: travellers
// Most of what moves stays where it is: lanterns sway, leaves tremble, and their
// shadows hardly change. A thing travels if its middle is ever more than half a
// metre from where it was. Whatever has a skin is taken for somebody who walks.
constexpr float kTravels = 0.5f;           // metres
constexpr uint32_t kLooks = 240;           // at so many moments
void Loader::find_travellers()
{
    if (cast) return;          // whoever is taken from it travels
    float length = 0;
    for (const AnimationClip& clip : out.animation.clips) length = std::max(length, clip.length);
    struct Reach {
        glm::vec3 middle, min, max;
    };
    std::vector<Reach> reach(out.nodes.size());
    for (size_t i = 0; i < out.nodes.size(); ++i) {
        const auto [first, count, windy] = out.meshes[out.nodes[i].mesh];
        glm::vec3 min(FLT_MAX), max(-FLT_MAX);
        for (uint32_t p = first; p < first + count; ++p) {
            min = glm::min(min, out.primitives[p].min);
            max = glm::max(max, out.primitives[p].max);
        }
        reach[i] = {(min + max) * 0.5f, glm::vec3(FLT_MAX), glm::vec3(-FLT_MAX)};
    }
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    for (uint32_t look = 0; look < kLooks; ++look) {
        animation_worlds(out.animation, length * look / kLooks, poses, worlds);
        for (size_t i = 0; i < out.nodes.size(); ++i) {
            if (out.nodes[i].moving == kNoNode) continue;
            const glm::vec3 at = worlds[out.nodes[i].moving] * glm::vec4(reach[i].middle, 1.0f);
            reach[i].min = glm::min(reach[i].min, at);
            reach[i].max = glm::max(reach[i].max, at);
        }
    }
    for (size_t i = 0; i < out.nodes.size(); ++i) {
        NodeData& node = out.nodes[i];
        node.travels = node.moving != kNoNode && (node.skin != kNoSkin || glm::distance(reach[i].min, reach[i].max) > kTravels);
    }
}
// book-end: travellers

bool Loader::scene()
{
    // Room for everything at once, so that the arrays need not move while
    // they grow. Several parts may share the same data, so the counts in a
    // file can add up to far more than it holds; its size is the limit.
    size_t bytes = 0, vertices = 0, indices = 0;
    for (size_t i = 0; i < data->buffers_count; ++i) bytes += data->buffers[i].size;
    for (size_t i = 0; i < data->meshes_count; ++i) {
        for (size_t k = 0; k < data->meshes[i].primitives_count; ++k) {
            const cgltf_primitive& source = data->meshes[i].primitives[k];
            const cgltf_accessor* positions = find_attribute(source, cgltf_attribute_type_position);
            const size_t count = positions ? std::min(positions->count, kMaxVertices) : 0;
            vertices = std::min(vertices + count, kMaxVertices);
            indices = std::min(indices + (source.indices ? std::min(source.indices->count, kMaxVertices * 3) : count), kMaxVertices * 3);
        }
    }
    out.vertices.reserve(std::min(vertices, bytes / 12));   // a position is at least that, in all but odd files
    out.indices.reserve(std::min(indices, bytes));

    skinned_mesh.resize(data->meshes_count);
    std::vector<bool> is_joint(data->nodes_count), known_skin(data->skins_count);
    for (size_t i = 0; i < data->nodes_count; ++i) {
        const cgltf_node& node = data->nodes[i];
        if (!node.skin || !node.mesh) continue;
        skinned_mesh[cgltf_mesh_index(data, node.mesh)] = true;
        // Many nodes may share a skin, and a skin may have many joints.
        const size_t skin = cgltf_skin_index(data, node.skin);
        if (known_skin[skin]) continue;
        known_skin[skin] = true;
        if (node.skin->joints_count > kMaxJoints) {
            log_error("cannot load '{}': a skin with {} joints", name, node.skin->joints_count);
            return false;
        }
        for (size_t k = 0; k < node.skin->joints_count; ++k) is_joint[cgltf_node_index(data, node.skin->joints[k])] = true;
    }
    // Panes and clear bodies are meshes of their own, behind the rest of the mesh.
    const auto kind_of = [&](const cgltf_primitive& p) {
        if (!p.material) return 0;
        const MaterialData& m = out.materials[cgltf_material_index(data, p.material)];
        return m.pane > 0.0f ? 1 : m.clear > 0.0f ? 2 : 0;
    };
    std::vector<std::array<MeshRange, 2>> glass;     // of each mesh in the file: its panes, its clear bodies
    for (size_t i = 0; i < data->meshes_count; ++i) {
        const cgltf_mesh& mesh = data->meshes[i];
        const uint32_t first = static_cast<uint32_t>(parts.size());
        const std::string mesh_name = printable(mesh.name);
        std::vector<const cgltf_primitive*> sources(mesh.primitives_count);
        for (size_t k = 0; k < sources.size(); ++k) sources[k] = &mesh.primitives[k];
        std::stable_sort(sources.begin(), sources.end(), [&](const cgltf_primitive* a, const cgltf_primitive* b) { return kind_of(*a) < kind_of(*b); });
        MeshRange of_kind[3] = {{first, 0}, {}, {}};
        for (size_t k = 0; k < sources.size(); ++k) {
            const cgltf_primitive& source = *sources[k];
            if (source.type != cgltf_primitive_type_triangles || !find_attribute(source, cgltf_attribute_type_position)) {
                warnings.add("a part of a mesh is not made of triangles and is skipped", mesh_name.c_str());
                continue;
            }
            if ((source.indices ? source.indices : find_attribute(source, cgltf_attribute_type_position))->count < 3) continue;
            const uint32_t before = static_cast<uint32_t>(parts.size());
            if (!primitive(source, mesh_name.c_str(), skinned_mesh[i])) return false;
            MeshRange& range = of_kind[kind_of(source)];
            if (range.primitive_count == 0) range.first_primitive = before;
            range.primitive_count += static_cast<uint32_t>(parts.size()) - before;
        }
        of_kind[0].windy = windy_of(*data, mesh);                      // glass does not bend
        out.meshes.push_back(of_kind[0]);
        glass.push_back({of_kind[1], of_kind[2]});
    }
    if (!complete_all()) return false;
    // Behind the meshes of the file, whose numbers stay as they are.
    std::vector<std::array<uint32_t, 2>> glass_of(glass.size(), {UINT32_MAX, UINT32_MAX});
    for (size_t i = 0; i < glass.size(); ++i) {
        for (size_t kind = 0; kind < 2; ++kind) {
            if (glass[i][kind].primitive_count == 0) continue;
            glass_of[i][kind] = static_cast<uint32_t>(out.meshes.size());
            out.meshes.push_back(glass[i][kind]);
        }
    }

    std::vector<uint32_t> pose_of;
    if (!animations(pose_of)) return false;

    // Walk the node tree of the scene; every node with a mesh places it.
    // Each with its parent's place, so no node has to look upwards.
    struct Visit {
        const cgltf_node* node;
        glm::mat4 parent;
        uint32_t moving;                // the parent's number among the moving nodes
    };
    std::vector<Visit> stack;
    std::vector<glm::mat4> places;
    std::vector<uint32_t> moving_of(data->nodes_count, kNoNode);
    bool any_skin = false;
    const glm::mat4 origin(1.0f);
    if (const cgltf_scene* s = data->scene ? data->scene : data->scenes_count ? &data->scenes[0] : nullptr) {
        for (size_t i = s->nodes_count; i-- > 0;) stack.push_back({s->nodes[i], origin, kNoNode});
    } else {
        for (size_t i = data->nodes_count; i-- > 0;) {
            if (!data->nodes[i].parent) stack.push_back({&data->nodes[i], origin, kNoNode});
        }
    }
    // An object that the scene lists twice is there twice, with all that hangs on it. A small file can multiply that.
    size_t visits = 0;
    while (!stack.empty()) {
        if (++visits > data->nodes_count + kMaxInstances) {
            log_error("cannot load '{}': its scene lists the same objects again and again, more than {} times", name, kMaxInstances);
            return false;
        }
        auto [node, parent, moving] = stack.back();
        stack.pop_back();
        glm::mat4 local;
        cgltf_node_transform_local(node, &local[0][0]);
        const glm::mat4 world = parent * local;
        if (const uint32_t pose = pose_of[cgltf_node_index(data, node)]; pose != kNoNode || moving != kNoNode || is_joint[cgltf_node_index(data, node)]) {
            if (out.animation.nodes.size() == kMaxInstances) {
                log_error("cannot load '{}': more than {} moving objects", name, kMaxInstances);
                return false;
            }
            // With keys the pose takes the place of `local`.
            const glm::mat4 above = moving == kNoNode ? parent : origin;
            out.animation.nodes.push_back({moving, pose, pose == kNoNode ? above * local : above});
            out.animation.names.push_back(printable(node->name));
            moving = static_cast<uint32_t>(out.animation.nodes.size() - 1);
            moving_of[cgltf_node_index(data, node)] = moving;
        }
        if (node->mesh) {
            for (int i = 0; i < 16; ++i) {
                if (!(std::abs(world[i / 4][i % 4]) <= kMaxNumber)) {
                    log_error("cannot load '{}': an object has an impossible position or size", name);
                    return false;
                }
            }
            places.assign(1, origin);
            if (node->has_mesh_gpu_instancing) {
                const std::string wrong = moving != kNoNode || node->skin ? "places its mesh many times and moves" : model_places(*node, kMaxInstances, places);
                if (!wrong.empty()) {
                    log_error("cannot load '{}': the object '{}' {}", name, printable(node->name), wrong);
                    return false;
                }
            }
            // What is bent by the wind also counts as leaning in it, if only a little.
            const bool bent = windy_of(*data, *node->mesh) != Windy::No;
            const float sways = std::clamp(number_in(node->extras.data, "\"sways\"", 0.0f), bent ? 1e-3f : 0.0f, kMostSway);
            const size_t in_file = cgltf_mesh_index(data, node->mesh);
            const uint32_t skin = node->skin ? static_cast<uint32_t>(cgltf_skin_index(data, node->skin)) : kNoSkin;
            for (const uint32_t mesh : {static_cast<uint32_t>(in_file), glass_of[in_file][0], glass_of[in_file][1]}) {
                if (mesh == UINT32_MAX || out.meshes[mesh].primitive_count == 0) continue;
                const auto [first, count, windy] = out.meshes[mesh];
                if (out.instances.size() + places.size() * count > kMaxInstances) {
                    log_error("cannot load '{}': more than {} objects", name, kMaxInstances);
                    return false;
                }
                any_skin = any_skin || skin != kNoSkin;
                for (const glm::mat4& place : places) {
                    const glm::mat4 there = node->has_mesh_gpu_instancing ? world * place : world;
                    out.nodes.push_back({mesh, static_cast<uint32_t>(out.instances.size()), there, moving, skin});
                    out.nodes.back().name = printable(node->name);
                    if (moving == kNoNode && skin == kNoSkin) out.nodes.back().sways = sways;
                    for (uint32_t i = 0; i < count; ++i) out.instances.push_back({first + i, there});
                }
            }
        }
        for (size_t i = node->children_count; i-- > 0;) stack.push_back({node->children[i], world, moving});
    }
    if (out.instances.empty()) {
        log_error("cannot load '{}': there is nothing to show in it", name);
        return false;
    }
    if (any_skin && !skins(moving_of)) return false;
    if (!out.animation.nodes.empty() || !out.animation.clips.empty()) {
        keep_what_shows();
        // The matrices of what stands above a moving node are not from a key.
        if (const std::string problem = animation_problem(out.animation); !problem.empty()) {
            log_error("cannot load '{}': {}", name, problem);
            return false;
        }
        find_travellers();
        model_moving_last(out);
    } else if (std::ranges::any_of(out.nodes, [](const NodeData& n) { return n.sways > 0.0f; })) {
        model_moving_last(out);
    }
    return true;
}

}   // namespace

// book-begin: moving-last
// Numbers the objects so that all that can move come last: whatever is kept
// for moving things only is then one piece, and one comparison tells which
// is which. Among them those that travel come last, and of these the deformed
// ones, for the same reason.
void model_moving_last(ModelData& data)
{
    // What only sways in the wind stands between those that never move and those that do.
    const auto rank = [](const NodeData& n) { return n.moving == kNoNode ? (n.sways > 0.0f ? 1 : 0) : !n.travels ? 2 : n.skin == kNoSkin ? 3 : 4; };
    std::stable_sort(data.nodes.begin(), data.nodes.end(), [&](const NodeData& a, const NodeData& b) { return rank(a) < rank(b); });
    data.instances.clear();
    data.swaying_instances = data.moving_instances = data.travelling_instances = 0;
    for (NodeData& node : data.nodes) {
        const auto [first, count, windy] = data.meshes[node.mesh];
        node.first_instance = static_cast<uint32_t>(data.instances.size());
        for (uint32_t i = 0; i < count; ++i) data.instances.push_back({first + i, node.world});
        if (node.moving != kNoNode) data.moving_instances += count;
        else if (node.sways > 0.0f) data.swaying_instances += count;
        if (node.travels) data.travelling_instances += count;
    }
}
// book-end: moving-last

static bool load(const fs::path& file, ModelData& out, const PictureSettings& pictures, uint32_t animation)
{
    const auto start = std::chrono::steady_clock::now();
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
            if (!is_known(extension)) {
                log_error("cannot load '{}': it needs the glTF extension {}", name, printable(extension));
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
        if (hang_too_deep(*data)) {
            log_error("cannot load '{}': objects hang on each other more than {} deep", name, kMaxLevels);
            return false;
        }
        result = cgltf_validate(data.get());
    }
    if (result != cgltf_result_success) {
        log_error("cannot load '{}': {}", name, result_text(result));
        return false;
    }

    const auto parsed_at = std::chrono::steady_clock::now();
    Loader loader = {.file = file, .name = name, .data = data.get(), .out = out, .settings = pictures, .only_animation = animation};
    for (size_t i = 0; i < data->extensions_used_count; ++i) {
        if (!is_known(data->extensions_used[i])) {
            loader.warnings.add("a glTF extension is not supported and ignored", data->extensions_used[i]);
        }
    }
    bool ok = loader.materials();
    if (ok) {
        loader.images_begin();
        ok = loader.scene();
        if (!ok) loader.next_picture = loader.picture_work();   // no more of them
    }
    const auto geometry_at = std::chrono::steady_clock::now();
    ok = ok && loader.images_end();
    const auto images_at = std::chrono::steady_clock::now();
    loader.warnings.log(name);
    if (!ok) return false;
    if (out.zero_area_triangles > 0) log_info("{}: {} triangles have no area", name, out.zero_area_triangles);
    const auto ms = [](auto from, auto to) { return std::chrono::duration<double, std::milli>(to - from).count(); };
    log_info("loaded {}: {} triangles, {} instances, {} materials, {} textures; {:.0f} ms reading, {:.0f} ms geometry, "
             "{:.0f} ms more for the pictures", name, out.indices.size() / 3, out.instances.size(), data->materials_count,
             out.textures.size(), ms(start, parsed_at), ms(parsed_at, geometry_at), ms(geometry_at, images_at));
    for (const AnimationClip& clip : out.animation.clips) log_info("animation '{}': {:.2f} s, {} channels", clip.name, clip.length, clip.channels.size());
    if (out.moving_instances > 0) log_info("{} of {} instances can move, {} of them leave their place", out.moving_instances, out.instances.size(), out.travelling_instances);
    if (!out.skins.empty()) {
        size_t joints = 0;
        for (const SkinData& skin : out.skins) joints += skin.joints.size();
        log_info("{} parts of meshes are deformed by {} joints, {} vertices", out.skinned.size(), joints, out.rest.size());
    }
    if (pictures.bake) {
        size_t total = 0;
        for (const TextureData& t : out.textures) total += t.baked.bytes.size();
        log_info("textures for the GPU: {:.1f} MiB, {} of {} made anew, {} of them not compressed yet", static_cast<double>(total) / (1024.0 * 1024.0),
                 loader.baked_new.load(), out.textures.size(), out.uncompressed.size());
    }
    return true;
}

bool model_load(const fs::path& file, ModelData& out, const PictureSettings& pictures, uint32_t animation)
{
    out = {};
    bool ok = false;
    try {
        ok = load(file, out, pictures, animation);
    } catch (const std::exception& e) {   // out of memory, above all
        log_error("cannot load the model: {}", e.what());
    }
    if (!ok) out = {};
    return ok;
}
