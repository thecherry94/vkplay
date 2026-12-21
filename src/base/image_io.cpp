#include "base/image_io.h"

#include "base/log.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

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
