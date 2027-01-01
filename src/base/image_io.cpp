#include "base/image_io.h"

#include "base/log.h"
#include "base/platform.h"
#include "base/texture_image.h"   // kMaxTextureSize

#include <algorithm>
#include <climits>
#include <cstring>
#include <fstream>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_HDR
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

bool read_image(const std::filesystem::path& file, uint32_t& width, uint32_t& height, std::vector<uint8_t>& rgba)
{
    std::vector<uint8_t> bytes;
    if (!read_file(file, bytes)) {
        log_error("cannot read image '{}': the file cannot be opened", path_text(file));
        return false;
    }
    return read_image_memory(bytes.data(), bytes.size(), path_text(file).c_str(), width, height, rgba);
}

uint64_t image_pixels_memory(const uint8_t* data, size_t size)
{
    int w = 0, h = 0, channels = 0;
    if (size > INT_MAX || !stbi_info_from_memory(data, static_cast<int>(size), &w, &h, &channels) || static_cast<uint32_t>(std::max(w, h)) > kMaxTextureSize) return 0;
    return static_cast<uint64_t>(w) * static_cast<uint64_t>(h);
}

bool read_image_memory(const uint8_t* data, size_t size, const char* name, uint32_t& width, uint32_t& height,
                       std::vector<uint8_t>& rgba)
{
    // Since read_hdr, stb_image would turn .hdr files into 8 bits as well.
    if (size <= INT_MAX && stbi_is_hdr_from_memory(data, static_cast<int>(size))) {
        log_error("cannot read image '{}': an HDR image, not PNG or JPEG", name);
        return false;
    }
    // The size first: a file of some KB can hold a picture of some GB, and textures are unpacked by many threads at once.
    int w = 0, h = 0, channels = 0;
    if (size <= INT_MAX && stbi_info_from_memory(data, static_cast<int>(size), &w, &h, &channels) && static_cast<uint32_t>(std::max(w, h)) > kMaxTextureSize) {
        log_error("cannot read image '{}': {} x {} pixels, at most {} are supported", name, w, h, kMaxTextureSize);
        return false;
    }
    stbi_uc* pixels = size <= INT_MAX ? stbi_load_from_memory(data, static_cast<int>(size), &w, &h, &channels, 4) : nullptr;
    if (!pixels) {
        log_error("cannot read image '{}': {}", name, size <= INT_MAX ? stbi_failure_reason() : "too large");
        return false;
    }
    width = static_cast<uint32_t>(w);
    height = static_cast<uint32_t>(h);
    rgba.assign(pixels, pixels + static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
    stbi_image_free(pixels);
    return true;
}

namespace {

// Hands a file to stb_image and notices when more is asked for than there
// is: stb_image itself goes on with zeros, and a file cut in half would load
// as a picture whose lower half is black.
struct ByteReader {
    const uint8_t* data;
    size_t size;
    size_t at = 0;
    bool ran_out = false;
};

constexpr int kStbChunk = 128;   // stb_image reads ahead in pieces of this size

int reader_read(void* user, char* to, int size)
{
    ByteReader& r = *static_cast<ByteReader*>(user);
    const size_t n = std::min(r.size - r.at, static_cast<size_t>(std::max(size, 0)));
    // Reading ahead may come up short. Getting nothing may not, nor may a
    // request for exactly what is needed.
    if (n == 0 || (size != kStbChunk && n < static_cast<size_t>(size))) r.ran_out = true;
    if (n > 0) std::memcpy(to, r.data + r.at, n);
    r.at += n;
    return static_cast<int>(n);
}
void reader_skip(void* user, int n)
{
    ByteReader& r = *static_cast<ByteReader*>(user);
    if (n > 0) r.at += std::min(r.size - r.at, static_cast<size_t>(n));
}
int reader_eof(void* user)
{
    const ByteReader& r = *static_cast<ByteReader*>(user);
    return r.at == r.size;
}

}   // namespace

bool read_hdr(const std::filesystem::path& file, uint32_t max_size, uint32_t& width, uint32_t& height,
              std::vector<glm::vec3>& light)
{
    const std::string name = path_text(file);
    // Uncompressed pixels take 4 bytes; badly compressed ones a little more.
    const uint64_t max_bytes = static_cast<uint64_t>(max_size) * max_size * 5 + (1 << 20);
    std::error_code error;
    const uint64_t file_bytes = std::filesystem::file_size(file, error);
    if (!error && file_bytes > max_bytes) {
        log_error("cannot read '{}': the file is too large ({} bytes)", name, file_bytes);
        return false;
    }
    std::vector<uint8_t> bytes;
    if (error || !read_file(file, bytes)) {
        log_error("cannot read '{}': the file cannot be opened", name);
        return false;
    }
    return read_hdr_memory(bytes.data(), bytes.size(), name.c_str(), max_size, width, height, light);
}

bool read_hdr_memory(const uint8_t* data, size_t size, const char* name, uint32_t max_size, uint32_t& width,
                     uint32_t& height, std::vector<glm::vec3>& light)
{
    const stbi_io_callbacks callbacks = {reader_read, reader_skip, reader_eof};
    ByteReader probe = {data, size};
    if (size == 0 || !stbi_is_hdr_from_callbacks(&callbacks, &probe)) {
        log_error("cannot read '{}': not a Radiance .hdr file", name);
        return false;
    }
    // The size first, before stb_image allocates memory for it.
    int w = 0, h = 0, channels = 0;
    ByteReader header = {data, size};
    if (!stbi_info_from_callbacks(&callbacks, &header, &w, &h, &channels) || w <= 0 || h <= 0) {
        log_error("cannot read '{}': damaged header, or an unusual kind of .hdr file", name);
        return false;
    }
    if (static_cast<uint32_t>(w) > max_size || static_cast<uint32_t>(h) > max_size) {
        log_error("cannot read '{}': {} x {} pixels, at most {} are supported", name, w, h, max_size);
        return false;
    }
    ByteReader reader = {data, size};
    float* pixels = stbi_loadf_from_callbacks(&callbacks, &reader, &w, &h, &channels, 3);
    if (!pixels || reader.ran_out) {
        log_error("cannot read '{}': {}", name, pixels ? "the file is cut off" : stbi_failure_reason());
        stbi_image_free(pixels);
        return false;
    }
    width = static_cast<uint32_t>(w);
    height = static_cast<uint32_t>(h);
    light.resize(static_cast<size_t>(width) * height);
    for (size_t i = 0; i < light.size(); ++i) light[i] = {pixels[3 * i], pixels[3 * i + 1], pixels[3 * i + 2]};
    stbi_image_free(pixels);
    return true;
}

bool write_png(const std::filesystem::path& file, uint32_t width, uint32_t height, const uint8_t* rgba)
{
    const int ok = stbi_write_png(file.string().c_str(), static_cast<int>(width), static_cast<int>(height), 4, rgba,
                                  static_cast<int>(width) * 4);
    if (!ok) {
        log_error("cannot write '{}'", file.string());
        return false;
    }
    return true;
}

bool write_ppm(const std::filesystem::path& file, uint32_t width, uint32_t height, const uint8_t* rgba)
{
    const size_t count = static_cast<size_t>(width) * height;
    std::vector<char> rgb(3 * count);
    for (size_t i = 0; i < count; ++i) {
        for (size_t c = 0; c < 3; ++c) rgb[3 * i + c] = static_cast<char>(rgba[4 * i + c]);
    }
    std::ofstream out(file, std::ios::binary);
    out << "P6\n" << width << ' ' << height << "\n255\n";
    out.write(rgb.data(), static_cast<std::streamsize>(rgb.size()));
    if (!out.flush()) {
        log_error("cannot write '{}'", path_text(file));
        return false;
    }
    return true;
}
