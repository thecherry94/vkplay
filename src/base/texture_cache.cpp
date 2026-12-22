#include "base/texture_cache.h"

#include "base/log.h"
#include "base/platform.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <fstream>
#include <random>

namespace {

constexpr uint8_t kIdentifier[12] = {0xAB, 'K', 'T', 'X', ' ', '2', '0', 0xBB, '\r', '\n', 0x1A, '\n'};
constexpr size_t kHeaderBytes = 80, kLevelEntryBytes = 24;
constexpr char kChecksumKey[] = "vkplayChecksum";    // 14 letters and the 0

// Numbers of VkFormat, which KTX2 uses.
constexpr struct {
    TextureFormat format;
    bool srgb;
    uint32_t vk;
} kFormats[] = {
    {TextureFormat::Rgba8, false, 37}, {TextureFormat::Rgba8, true, 43}, {TextureFormat::Bc4, false, 139},
    {TextureFormat::Bc5, false, 141},  {TextureFormat::Bc7, false, 145}, {TextureFormat::Bc7, true, 146},
};

// Little-endian, whatever the machine.
void put(std::vector<uint8_t>& to, uint64_t value, int bytes)
{
    for (int i = 0; i < bytes; ++i) to.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

// 0 past the end; whoever asks checks the size of what follows.
uint64_t get(std::span<const uint8_t> from, size_t at, int bytes)
{
    uint64_t value = 0;
    for (int i = 0; i < bytes; ++i) {
        if (at + i < from.size()) value |= uint64_t{from[at + i]} << (8 * i);
    }
    return value;
}

// The data format descriptor KTX2 demands: what the bits of a block mean.
// We never read it; other programs do. (Khronos Data Format 1.3, basic block.)
std::vector<uint8_t> format_descriptor(const TextureImage& image)
{
    const bool blocks = image.format != TextureFormat::Rgba8;
    struct Sample {
        uint32_t offset, length, channel, most;
    };
    std::vector<Sample> samples;
    uint32_t model = 1;                                                  // RGBSDA
    switch (image.format) {
    case TextureFormat::Bc4: model = 131; samples = {{0, 64, 0, UINT32_MAX}}; break;
    case TextureFormat::Bc5: model = 132; samples = {{0, 64, 0, UINT32_MAX}, {64, 64, 1, UINT32_MAX}}; break;
    case TextureFormat::Bc7: model = 134; samples = {{0, 128, 0, UINT32_MAX}}; break;
    default:
        // Alpha is channel 15; 0x10: linear even where the colours are sRGB.
        samples = {{0, 8, 0, 255}, {8, 8, 1, 255}, {16, 8, 2, 255}, {24, 8, 15u | (image.srgb ? 0x10u : 0u), 255}};
    }
    const uint32_t block_bytes = 24 + 16 * static_cast<uint32_t>(samples.size());
    std::vector<uint8_t> out;
    put(out, 4 + block_bytes, 4);
    put(out, 0, 4);                                                      // Khronos, basic format
    put(out, 2 | block_bytes << 16, 4);                                  // version
    put(out, model | 1u << 8 | (image.srgb ? 2u : 1u) << 16, 4);         // BT.709 primaries; sRGB or linear
    put(out, blocks ? 0x00000303 : 0, 4);                                // block of 4x4 texels, each minus 1
    put(out, block_size(image.format).bytes, 4);                         // bytes per block
    put(out, 0, 4);
    for (const Sample& s : samples) {
        put(out, s.offset | (s.length - 1) << 16 | s.channel << 24, 4);
        put(out, 0, 4);                                                  // position within the block
        put(out, 0, 4);                                                  // least
        put(out, s.most, 4);
    }
    return out;
}

std::filesystem::path cache_file(const std::filesystem::path& folder, const std::string& key)
{
    return folder / (key + ".ktx2");
}

}   // namespace

uint64_t hash_bytes(std::span<const uint8_t> bytes, uint64_t seed)
{
    constexpr uint64_t kOdd = 0x9E3779B97F4A7C15ull;
    uint64_t h = seed ^ bytes.size() * kOdd;
    const auto mix = [&](uint64_t word) {
        h = (h ^ word) * kOdd;
        h ^= h >> 32;
    };
    size_t i = 0;
    for (; i + 8 <= bytes.size(); i += 8) {
        uint64_t word;
        std::memcpy(&word, &bytes[i], 8);
        mix(word);
    }
    if (i < bytes.size()) mix(get(bytes, i, static_cast<int>(bytes.size() - i)));
    mix(0);
    return h;
}

std::vector<uint8_t> ktx2_write(const TextureImage& image)
{
    const std::vector<uint8_t> descriptor = format_descriptor(image);
    std::vector<uint8_t> keys;
    const auto add_key = [&](std::string key, const std::string& value) {
        const std::string text = key + '\0' + value + '\0';
        put(keys, text.size(), 4);
        keys.insert(keys.end(), text.begin(), text.end());
        while (keys.size() % 4 != 0) keys.push_back(0);
    };
    add_key("KTXwriter", "vkplay");
    add_key(kChecksumKey, std::format("{:016x}", hash_bytes(image.bytes, 0)));

    uint32_t vk = 0;
    for (const auto& f : kFormats) {
        if (f.format == image.format && f.srgb == image.srgb) vk = f.vk;
    }
    const size_t levels = image.levels.size(), index_end = kHeaderBytes + levels * kLevelEntryBytes;
    std::vector<uint8_t> out(std::begin(kIdentifier), std::end(kIdentifier));
    // Format, type size, width, height, depth, layers, faces, levels, supercompression.
    const uint32_t numbers[9] = {vk, 1, image.levels[0].width, image.levels[0].height, 0, 0, 1, static_cast<uint32_t>(levels), 0};
    for (uint32_t number : numbers) put(out, number, 4);
    put(out, index_end, 4);
    put(out, descriptor.size(), 4);
    put(out, index_end + descriptor.size(), 4);
    put(out, keys.size(), 4);
    put(out, 0, 8);
    put(out, 0, 8);

    // The smallest level comes first in the file, but not in the index.
    const size_t alignment = block_size(image.format).bytes;
    size_t end = index_end + descriptor.size() + keys.size();
    std::vector<size_t> offsets(levels);
    for (size_t i = levels; i-- > 0;) {
        offsets[i] = (end + alignment - 1) / alignment * alignment;
        end = offsets[i] + image.levels[i].size;
    }
    for (size_t i = 0; i < levels; ++i) {
        put(out, offsets[i], 8);
        put(out, image.levels[i].size, 8);
        put(out, image.levels[i].size, 8);
    }
    out.insert(out.end(), descriptor.begin(), descriptor.end());
    out.insert(out.end(), keys.begin(), keys.end());
    out.resize(end);
    for (size_t i = 0; i < levels; ++i) {
        std::memcpy(out.data() + offsets[i], image.bytes.data() + image.levels[i].offset, image.levels[i].size);
    }
    return out;
}

// book-begin: read
std::string ktx2_read(std::span<const uint8_t> file, TextureImage& out)
{
    out = {};
    if (file.size() < kHeaderBytes || std::memcmp(file.data(), kIdentifier, sizeof(kIdentifier)) != 0) return "not a KTX2 file";
    const auto number = [&](size_t i) { return static_cast<uint32_t>(get(file, 12 + 4 * i, 4)); };
    const auto* format = std::find_if(std::begin(kFormats), std::end(kFormats), [&](const auto& f) { return f.vk == number(0); });
    if (format == std::end(kFormats)) return "a format that is not ours";
    const uint32_t width = number(2), height = number(3);
    if (number(1) != 1 || number(4) != 0 || number(5) != 0 || number(6) != 1 || number(8) != 0) return "a kind of texture that is not ours";
    if (width == 0 || height == 0 || width > kMaxTextureSize || height > kMaxTextureSize) return "an impossible size";

    // The size decides everything else, so the rest of the file only has to
    // agree. Nothing is allocated before it is known that the file is long
    // enough to fill it.
    size_t total = 0, levels = 0;
    for (uint32_t w = width, h = height;; w = std::max(w / 2, 1u), h = std::max(h / 2, 1u)) {
        total += level_bytes(format->format, w, h);
        ++levels;
        if (w == 1 && h == 1) break;
    }
    if (number(7) != levels) return "the number of mip levels does not fit the size";
    if (file.size() < kHeaderBytes + levels * kLevelEntryBytes || file.size() < total) return "cut off";

    TextureImage image = texture_image_layout(format->format, format->srgb, width, height);
    for (size_t i = 0; i < levels; ++i) {
        const TextureLevel& level = image.levels[i];
        const size_t entry = kHeaderBytes + i * kLevelEntryBytes;
        const uint64_t offset = get(file, entry, 8), size = get(file, entry + 8, 8);
        if (size != level.size) return "a mip level of the wrong size";
        if (offset > file.size() || size > file.size() - offset) return "a mip level outside the file";
        std::memcpy(image.bytes.data() + level.offset, file.data() + offset, level.size);
    }

    // Our own checksum. Whatever the blocks hold is harmless to a GPU, but it
    // would be the wrong picture.
    const size_t keys = static_cast<size_t>(get(file, 56, 4)), keys_size = static_cast<size_t>(get(file, 60, 4));
    if (keys > file.size() || keys_size > file.size() - keys) return "its notes are outside the file";
    const std::string want = std::string(kChecksumKey) + '\0' + std::format("{:016x}", hash_bytes(image.bytes, 0));
    const std::string_view notes(reinterpret_cast<const char*>(file.data()) + keys, keys_size);
    if (notes.find(want) == std::string_view::npos) return "the checksum is wrong";
    out = std::move(image);
    return {};
}
// book-end: read

bool texture_cache_load(const std::filesystem::path& folder, const std::string& key, TextureImage& out)
{
    const std::filesystem::path file = cache_file(folder, key);
    std::error_code ec;
    if (!std::filesystem::is_regular_file(file, ec)) return false;
    std::vector<uint8_t> bytes;
    const std::string problem = read_file(file, bytes) ? ktx2_read(bytes, out) : "it cannot be read";
    if (!problem.empty()) log_warn("texture cache: {} is made again: {}", path_text(file), problem);
    return problem.empty();
}

// book-begin: store
// Under another name first: a program that stops halfway, or a second one
// that writes the same texture, must not leave half a file behind.
void texture_cache_store(const std::filesystem::path& folder, const std::string& key, const TextureImage& image)
{
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const std::filesystem::path file = cache_file(folder, key);
    std::filesystem::path part = file;
    part += std::format(".{:08x}.part", std::random_device()());
    const std::vector<uint8_t> bytes = ktx2_write(image);
    std::ofstream to(part, std::ios::binary);
    to.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    to.close();
    const bool written = static_cast<bool>(to);
    if (written) std::filesystem::rename(part, file, ec);
    if (!written || ec) {
        std::filesystem::remove(part, ec);
        log_warn("texture cache: cannot write {}; the texture will be compressed again next time", path_text(file));
    }
}
// book-end: store
