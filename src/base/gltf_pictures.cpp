// Pictures become textures. Unpacking PNG and JPEG, and compressing what comes out, is most of the loading time, and
// each picture is independent, so the processor's cores share the work while the geometry is read. Nothing else in the
// loader has threads.
#include "base/gltf_loader.h"

#include "base/image_io.h"
#include "base/log.h"
#include "base/platform.h"
#include "base/share_work.h"
#include "base/texture_cache.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <format>

namespace fs = std::filesystem;

namespace {

SamplerDesc::Wrap wrap_mode(cgltf_wrap_mode mode)
{
    if (mode == cgltf_wrap_mode_clamp_to_edge) return SamplerDesc::Wrap::Clamp;
    if (mode == cgltf_wrap_mode_mirrored_repeat) return SamplerDesc::Wrap::Mirror;
    return SamplerDesc::Wrap::Repeat;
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

// A picture on its way.
struct Opened {
    std::vector<uint8_t> file;       // as stored: PNG or JPEG
    std::string label;
    std::vector<uint8_t> rgba;
    uint32_t width = 0, height = 0;
    bool open(const fs::path& gltf_file, const cgltf_image& image) { return picture_bytes(gltf_file, image, file, label); }
    bool unpack() { return read_image_memory(file.data(), file.size(), label.c_str(), width, height, rgba); }
    uint64_t pixels_inside() const { return image_pixels_memory(file.data(), file.size()); }       // before it is unpacked
    Pixels pixels() const { return {rgba.data(), width, height}; }
};

// What textures that are being made may take, all files together that are read at the same time. A picture of 4096 x 4096 takes about 400 MB while its levels are made and compressed. Without a limit
// the first start of the game, with hundreds of them on every core, took more than 11 GB.
constexpr uint64_t kBakeBytes = 18, kBakeNormalBytes = 8;       // of a pixel: as it is stored, as it was unpacked, and two levels in floating point
MemoryForWork g_bake_memory(3ull << 30);

// Raised whenever the same picture and role lead to other bytes than before.
constexpr uint64_t kBakeVersion = 1;

// The name of a texture in the cache: everything that has a say in what becomes of its picture. normals: null if they have none.
std::string cache_key(const TextureData& texture, bool compress, const Opened& picture, const Opened* normals)
{
    const TextureRole& role = texture.role;
    const std::string rest = std::format("{} {} {} {} {} {} {} {}", kBakeVersion, compress, texture.srgb, role.uses, role.uses & kUseMask ? role.alpha_cutoff : 0.0f,
                                         normals != nullptr, normals ? role.normal_scale : 0.0f, normals ? role.roughness : 0.0f);
    std::string key;
    for (uint64_t seed : {1, 2}) {
        uint64_t h = hash_bytes({reinterpret_cast<const uint8_t*>(rest.data()), rest.size()}, seed);
        h = hash_bytes(picture.file, h);
        if (normals) h = hash_bytes(normals->file, h);
        key += std::format("{:016x}", h);
    }
    return key;
}

}   // namespace

GltfPictures::GltfPictures(const fs::path& gltf_file, const PictureSettings& wanted, ModelData& model) : file(gltf_file), settings(wanted), out(model) {}

GltfPictures::~GltfPictures()
{
    next = pieces();
}

// The same picture used as a colour and as data becomes two textures,
// because the GPU decodes one and not the other.
int GltfPictures::texture(const cgltf_texture_view& view, bool srgb, TextureUse use)
{
    if (!view.texture || !view.texture->image) return -1;
    SamplerDesc sampler;
    if (const cgltf_sampler* s = view.texture->sampler) {
        sampler = {wrap_mode(s->wrap_s), wrap_mode(s->wrap_t), s->mag_filter == cgltf_filter_type_nearest};
    }
    const cgltf_image* image = view.texture->image;
    if (image->uri && std::strncmp(image->uri, "data:", 5) != 0) {
        image = image_files.try_emplace(image->uri, image).first->second;   // the same file listed twice
    }
    const auto key = std::make_tuple(image, srgb, int(sampler.u), int(sampler.v), sampler.nearest);
    const auto [it, added] = texture_index.try_emplace(key, static_cast<int>(out.textures.size()));
    if (added) {
        out.textures.push_back({.srgb = srgb, .sampler = sampler});
        const auto [picture, first] = picture_index.try_emplace(image, pictures.size());
        if (first) pictures.push_back({image, {}});
        pictures[picture->second].textures.push_back(it->second);
        image_of.push_back(image);
    }
    out.textures[static_cast<size_t>(it->second)].role.uses |= use;
    return it->second;
}

void GltfPictures::begin()
{
    const size_t others = work_threads() - 1;
    for (size_t i = 0; i < std::min(others, pieces()); ++i) threads.emplace_back([this] { work(); });
}

bool GltfPictures::end()
{
    work();
    threads.clear();   // waits for them
    return all_well;
}

// Takes pieces until none is left. A model with few textures leaves cores
// idle; they help with the blocks of each.
void GltfPictures::work()
{
    const uint32_t each = std::max(work_threads() / static_cast<uint32_t>(std::max<size_t>(out.textures.size(), 1)), 1u);
    for (size_t i = next++; i < pieces() && all_well; i = next++) {
        try {
            if (!(settings.bake ? bake(i, each) : unpack(pictures[i]))) all_well = false;
        } catch (const std::exception& e) {   // an exception leaving a thread would end the program
            log_error("{}: a texture cannot be loaded: {}", path_text(file), e.what());
            all_well = false;
        }
    }
}

// The same picture used as a colour and as data is unpacked once and
// copied, which costs next to nothing.
bool GltfPictures::unpack(const Picture& picture)
{
    Opened opened;
    if (!opened.open(file, *picture.image) || !opened.unpack()) return false;
    for (const int number : picture.textures) {
        TextureData& texture = out.textures[static_cast<size_t>(number)];
        texture.width = opened.width;
        texture.height = opened.height;
        texture.rgba = number == picture.textures.back() ? std::move(opened.rgba) : opened.rgba;
    }
    return true;
}

// book-begin: bake
// One texture, ready for the GPU: from the cache if it has been made before,
// and then the picture is not even unpacked.
bool GltfPictures::bake(size_t number, uint32_t cores)
{
    TextureData& texture = out.textures[number];
    const TextureRole& role = texture.role;
    Opened picture, normals;
    if (!picture.open(file, *image_of[number])) return false;
    const bool with_normals = role.normal_map >= 0;
    if (with_normals && !normals.open(file, *image_of[static_cast<size_t>(role.normal_map)])) return false;

    std::string key;
    if (!settings.cache.empty()) {
        key = cache_key(texture, settings.compress, picture, with_normals ? &normals : nullptr);
        if (settings.known) {
            if (const auto there = settings.known->find(key); there != settings.known->end() && there->second.sampler == texture.sampler) {
                texture.width = there->second.width, texture.height = there->second.height, texture.there = there->second.number, texture.cached = std::move(key);
                return true;
            }
        }
        CachedPart part = {.side = role.uses & kUseMask ? 0 : settings.coarse};
        const bool found = part.side > 0 ? texture_cache_load_from(settings.cache, key, part, texture.baked) : texture_cache_load(settings.cache, key, texture.baked);
        if (found) {
            const TextureLevel& first = texture.baked.levels[0];
            texture.width = part.side > 0 ? part.width : first.width;
            texture.height = part.side > 0 ? part.height : first.height;
            texture.coarse = static_cast<uint8_t>(part.first);
            texture.cached = key;
            if (texture.baked.srgb == texture.srgb && texture.baked.format == texture_format(role, texture.width, texture.height, settings.compress)) return true;
        }
        texture.coarse = 0;
    }
    const MemoryForWork::Share memory(g_bake_memory, kBakeBytes * picture.pixels_inside() + (with_normals ? kBakeNormalBytes * normals.pixels_inside() : 0));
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
    texture.cached = std::move(key);
    return true;
}
// book-end: bake
