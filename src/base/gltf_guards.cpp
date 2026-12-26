// Between a file from anywhere and the rest of the loader. Nothing is believed before it has been checked, and
// nothing is checked with arithmetic that a number from the file could upset.
#include "base/gltf_loader.h"

#include "base/platform.h"

#define CGLTF_IMPLEMENTATION
#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include <cgltf.h>
#ifdef _MSC_VER
#pragma warning(pop)
#endif

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <format>
#include <iterator>

namespace {

// ---- Before the file is parsed ----------------------------------------------------------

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

// ---- Before anything in it is followed --------------------------------------------------

// Extensions a file may ask for. Those for materials and textures can be
// used in ways we cannot show; that is found out when they are read.
constexpr std::string_view kKnownExtensions[] = {
    "EXT_mesh_gpu_instancing", "KHR_lights_punctual", "KHR_materials_anisotropy", "KHR_materials_clearcoat", "KHR_materials_diffuse_transmission",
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

// A file name as a model may use it: next to the model, not somewhere on
// the machine or the network.
bool is_local(const char* uri)
{
    if (std::strncmp(uri, "data:", 5) == 0) return true;
    std::string name = uri;
    name.resize(cgltf_decode_uri(name.data()));
    return !path_from_text(name).has_root_path();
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

}   // namespace

std::string gltf_open(GltfReading& in)
{
    if (!read_file(in.path, in.bytes)) return "the file cannot be opened";
    if (nested_too_deeply(in.bytes)) return "brackets nested more than 256 deep";
    cgltf_options options = {};
    options.file.read = open_file;
    options.file.release = close_file;
    cgltf_data* parsed = nullptr;
    if (const cgltf_result r = cgltf_parse(&options, in.bytes.data(), in.bytes.size(), &parsed); r != cgltf_result_success) return result_text(r);
    in.data.reset(parsed);
    const cgltf_data& data = *parsed;

    for (size_t i = 0; i < data.extensions_required_count; ++i) {
        if (!is_known(data.extensions_required[i])) return std::format("it needs the glTF extension {}", printable(data.extensions_required[i]));
    }
    std::vector<char*> names;      // of other files
    for (size_t i = 0; i < data.buffers_count; ++i) names.push_back(data.buffers[i].uri);
    for (size_t i = 0; i < data.images_count; ++i) names.push_back(data.images[i].uri);
    for (char* name : names) {
        if (!name) continue;
        cgltf_decode_string(name);      // they may be written with JSON's \\u escapes
        if (!is_local(name)) return "it refers to a file by an absolute or network path";
    }
    if (const cgltf_result r = cgltf_load_buffers(&options, parsed, path_text(in.path).c_str()); r != cgltf_result_success) return result_text(r);

    // Ranges first: cgltf's own check trusts its arithmetic.
    if (const char* error = find_range_error(data)) return error;
    if (hang_too_deep(data)) return std::format("objects hang on each other more than {} deep", kMaxLevels);
    if (const cgltf_result r = cgltf_validate(parsed); r != cgltf_result_success) return result_text(r);

    for (size_t i = 0; i < data.extensions_used_count; ++i) {
        if (!is_known(data.extensions_used[i])) in.warnings.add("a glTF extension is not supported and ignored", data.extensions_used[i]);
    }
    return {};
}

// ---- Numbers out of it --------------------------------------------------------------------

namespace {

// As cgltf does it, without what is stored apart as `sparse`.
bool unpack(cgltf_accessor from, std::vector<float>& to)
{
    from.is_sparse = 0;
    to.resize(from.count * cgltf_num_components(from.type));
    return cgltf_accessor_unpack_floats(&from, to.data(), to.size()) == to.size();
}

// "All as above except these". Done here because cgltf steps through the replacements with the stride of the base
// data, although they are packed: wrong values, and reads past the end.
bool put_in_exceptions(const cgltf_accessor& accessor, std::vector<float>& numbers)
{
    const cgltf_accessor_sparse& sparse = accessor.sparse;
    cgltf_accessor part = accessor;
    part.buffer_view = sparse.values_buffer_view;
    part.offset = sparse.values_byte_offset;
    part.count = sparse.count;
    part.stride = cgltf_calc_size(accessor.type, accessor.component_type);
    cgltf_accessor index = {};
    index.buffer_view = sparse.indices_buffer_view;
    index.offset = sparse.indices_byte_offset;
    index.count = sparse.count;
    index.type = cgltf_type_scalar;
    index.component_type = sparse.indices_component_type;
    index.stride = cgltf_component_size(sparse.indices_component_type);
    std::vector<float> replacements;
    if (!unpack(part, replacements)) return false;
    const size_t components = cgltf_num_components(accessor.type);
    for (size_t i = 0; i < sparse.count; ++i) {
        const size_t target = cgltf_accessor_read_index(&index, i);
        if (target >= accessor.count) return false;
        std::copy_n(&replacements[i * components], components, &numbers[target * components]);
    }
    return true;
}

}   // namespace

std::string gltf_numbers(const cgltf_accessor* accessor, cgltf_type type, std::vector<float>& numbers, std::string_view thing)
{
    if (!accessor) return {};
    if (accessor->type != type) return std::format("{} has the wrong type", thing);
    if (!unpack(*accessor, numbers) || (accessor->is_sparse && !put_in_exceptions(*accessor, numbers))) return std::format("{} cannot be read", thing);
    // Written so that NaN fails too.
    const bool plain = std::ranges::all_of(numbers, [](float v) { return std::abs(v) <= kMaxNumber; });
    return plain ? std::string() : std::format("{} has an impossible value (infinite, undefined or huge)", thing);
}

float gltf_extra(const char* extras, const char* quoted_name, float otherwise)
{
    const char* at = extras ? std::strstr(extras, quoted_name) : nullptr;
    if (!at) return otherwise;
    at += std::strlen(quoted_name);
    at += std::strspn(at, " \t\r\n:");
    char* end = nullptr;
    const float value = std::strtof(at, &end);
    return end != at && std::isfinite(value) ? value : otherwise;
}

size_t gltf_extra_list(const char* extras, const char* quoted_name, std::span<float> out)
{
    const char* at = extras ? std::strstr(extras, quoted_name) : nullptr;
    if (!at) return 0;
    at += std::strlen(quoted_name);
    at += std::strspn(at, " \t\r\n:");
    if (*at++ != '[') return 0;
    size_t count = 0;
    while (count < out.size()) {
        char* end = nullptr;
        const float value = std::strtof(at, &end);
        if (end == at || !(std::abs(value) <= kMaxNumber)) break;        // the end of the list, or something else in it
        out[count++] = value;
        at = end + std::strspn(end, " \t\r\n,");
    }
    return count;
}
