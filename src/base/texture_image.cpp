#include "base/texture_image.h"

#include <algorithm>
#include <format>

BlockSize block_size(TextureFormat format)
{
    switch (format) {
    case TextureFormat::Bc4: return {4, 8};
    case TextureFormat::Bc5: return {4, 16};
    case TextureFormat::Bc7: return {4, 16};
    default: return {1, 4};
    }
}

const char* format_name(TextureFormat format)
{
    switch (format) {
    case TextureFormat::Bc4: return "BC4";
    case TextureFormat::Bc5: return "BC5";
    case TextureFormat::Bc7: return "BC7";
    default: return "RGBA8";
    }
}

size_t level_bytes(TextureFormat format, uint32_t width, uint32_t height)
{
    const BlockSize block = block_size(format);
    return (size_t{width} + block.edge - 1) / block.edge * ((size_t{height} + block.edge - 1) / block.edge) * block.bytes;
}

TextureImage texture_image_layout(TextureFormat format, bool srgb, uint32_t width, uint32_t height)
{
    TextureImage image = {.format = format, .srgb = srgb};
    size_t offset = 0;
    for (;;) {
        const size_t size = level_bytes(format, width, height);
        image.levels.push_back({width, height, offset, size});
        offset += size;
        if (width <= 1 && height <= 1) break;
        width = std::max(width / 2, 1u);
        height = std::max(height / 2, 1u);
    }
    image.bytes.resize(offset);
    return image;
}

std::string texture_image_problem(const TextureImage& image)
{
    if (image.levels.empty()) return "a texture without contents";
    uint32_t width = image.levels[0].width, height = image.levels[0].height;
    if (width == 0 || height == 0 || width > kMaxTextureSize || height > kMaxTextureSize) return "an impossible texture size";
    const size_t alignment = block_size(image.format).bytes;
    for (size_t i = 0; i < image.levels.size(); ++i) {
        const TextureLevel& level = image.levels[i];
        if (i > 0 && width == 1 && height == 1) return "more mip levels than the size allows";
        if (i > 0) {
            width = std::max(width / 2, 1u);
            height = std::max(height / 2, 1u);
        }
        if (level.width != width || level.height != height) return std::format("mip level {} has the wrong size", i);
        if (level.size != level_bytes(image.format, width, height)) return std::format("mip level {} has the wrong number of bytes", i);
        if (level.offset % alignment != 0) return std::format("mip level {} is misaligned", i);
        if (level.offset > image.bytes.size() || level.size > image.bytes.size() - level.offset) {
            return std::format("mip level {} reaches past the data", i);
        }
    }
    return {};
}
