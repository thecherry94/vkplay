#include "base/image_io.h"

#include "base/log.h"
#include "base/platform.h"

#include <climits>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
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

bool read_image_memory(const uint8_t* data, size_t size, const char* name, uint32_t& width, uint32_t& height,
                       std::vector<uint8_t>& rgba)
{
    int w = 0, h = 0, channels = 0;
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
