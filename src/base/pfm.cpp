#include "base/pfm.h"

#include "base/log.h"
#include "base/platform.h"

#include <bit>
#include <charconv>
#include <cstring>
#include <format>
#include <fstream>
#include <string>
#include <string_view>

namespace {

constexpr uint32_t kMaxSize = 16384;

// The next word of the header, and the one white-space character after it.
std::string_view next_word(const std::vector<uint8_t>& bytes, size_t& at)
{
    const auto space = [&](size_t i) { return bytes[i] == ' ' || bytes[i] == '\n' || bytes[i] == '\r' || bytes[i] == '\t'; };
    while (at < bytes.size() && space(at)) ++at;
    const size_t first = at;
    while (at < bytes.size() && at - first < 32 && !space(at)) ++at;
    const std::string_view word(reinterpret_cast<const char*>(bytes.data()) + first, at - first);
    if (at < bytes.size()) ++at;
    return word;
}

template <typename T>
bool number(std::string_view text, T& out)
{
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
    return error == std::errc() && end == text.data() + text.size() && !text.empty();
}

uint32_t swapped(uint32_t v)
{
    return v << 24 | (v & 0xff00) << 8 | (v >> 8 & 0xff00) | v >> 24;
}

}   // namespace

bool read_pfm(const std::filesystem::path& file, FloatImage& out)
{
    out = {};
    std::vector<uint8_t> bytes;
    if (!read_file(file, bytes)) {
        log_error("cannot read '{}': the file cannot be opened", path_text(file));
        return false;
    }
    size_t at = 0;
    uint32_t width = 0, height = 0;
    float scale = 0.0f;   // its sign tells the order of the bytes
    if (next_word(bytes, at) != "PF" || !number(next_word(bytes, at), width) || !number(next_word(bytes, at), height) ||
        !number(next_word(bytes, at), scale) || width == 0 || height == 0 || width > kMaxSize || height > kMaxSize || scale == 0.0f) {
        log_error("cannot read '{}': not a colour PFM file", path_text(file));
        return false;
    }
    const size_t row = size_t{width} * 3;
    if (bytes.size() - at != row * height * 4) {
        log_error("cannot read '{}': {} bytes of pixels, expected {}", path_text(file), bytes.size() - at, row * height * 4);
        return false;
    }
    const bool swap = (scale < 0.0f) != (std::endian::native == std::endian::little);
    out.width = width;
    out.height = height;
    out.rgb.resize(row * height);
    for (uint32_t y = 0; y < height; ++y) {   // the file starts with the bottom row
        std::memcpy(&out.rgb[y * row], bytes.data() + at + (height - 1 - y) * row * 4, row * 4);
    }
    if (swap) {
        for (float& v : out.rgb) v = std::bit_cast<float>(swapped(std::bit_cast<uint32_t>(v)));
    }
    return true;
}

bool write_pfm(const std::filesystem::path& file, const FloatImage& image)
{
    const size_t row = size_t{image.width} * 3;
    if (image.width == 0 || image.rgb.size() != row * image.height) {
        log_error("cannot write '{}': the picture's size does not fit its data", path_text(file));
        return false;
    }
    std::ofstream out(file, std::ios::binary);
    out << std::format("PF\n{} {}\n{}\n", image.width, image.height, std::endian::native == std::endian::little ? "-1.0" : "1.0");
    for (uint32_t y = image.height; y-- > 0;) {
        out.write(reinterpret_cast<const char*>(&image.rgb[y * row]), static_cast<std::streamsize>(row * 4));
    }
    out.close();
    if (!out) {
        log_error("cannot write '{}'", path_text(file));
        return false;
    }
    return true;
}
