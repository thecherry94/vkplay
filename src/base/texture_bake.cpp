#include "base/texture_bake.h"

#include "base/blocks/bc4.h"
#include "base/share_work.h"

#include <bc7decomp.h>
#include <bc7enc.h>
#include <rgbcx.h>

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <mutex>

namespace {

float to_linear(float s)
{
    return s <= 0.04045f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f);
}

float to_srgb(float x)
{
    return x <= 0.0031308f ? x * 12.92f : 1.055f * std::pow(x, 1 / 2.4f) - 0.055f;
}

uint8_t to_byte(float x)
{
    return static_cast<uint8_t>(std::clamp(x, 0.0f, 1.0f) * 255.0f + 0.5f);
}

// One mip level in numbers that may be averaged.
struct Level {
    uint32_t width = 0, height = 0;
    std::vector<glm::vec4> texels;
    glm::vec4 at(uint32_t x, uint32_t y) const { return texels[size_t{y} * width + x]; }
};

// book-begin: halve
// The next smaller level: each new texel is the average of the area it
// covers. With an odd size that is more than 2x2 texels, some of them partly.
template <typename Texel>
Level halve(uint32_t width, uint32_t height, const Texel& texel)
{
    struct Part {
        uint32_t first = 0, count = 0;
        float weight[4] = {};
    };
    const auto parts = [](uint32_t from, uint32_t to) {
        std::vector<Part> all(to);
        for (uint32_t i = 0; i < to; ++i) {
            const float begin = float(i) * float(from) / float(to), end = float(i + 1) * float(from) / float(to);
            Part& p = all[i];
            p.first = static_cast<uint32_t>(begin);
            for (uint32_t k = p.first; k < from && float(k) < end && p.count < 4; ++k) {
                p.weight[p.count++] = (std::min(end, float(k + 1)) - std::max(begin, float(k))) / (end - begin);
            }
        }
        return all;
    };
    Level out = {std::max(width / 2, 1u), std::max(height / 2, 1u), {}};
    const std::vector<Part> columns = parts(width, out.width), rows = parts(height, out.height);
    out.texels.reserve(size_t{out.width} * out.height);
    for (const Part& row : rows) {
        for (const Part& column : columns) {
            glm::vec4 sum(0.0f);
            for (uint32_t y = 0; y < row.count; ++y) {
                for (uint32_t x = 0; x < column.count; ++x) {
                    sum += texel(column.first + x, row.first + y) * (row.weight[y] * column.weight[x]);
                }
            }
            out.texels.push_back(sum);
        }
    }
    return out;
}
// book-end: halve

glm::vec3 direction(const uint8_t* p)
{
    const glm::vec3 n = glm::vec3(p[0], p[1], p[2]) / 255.0f * 2.0f - 1.0f;
    const float length = glm::length(n);
    return length > 1e-3f ? n / length : glm::vec3(0, 0, 1);
}

// Keeps a hole's colour from counting, unless there is nothing but holes.
constexpr float kLeastWeight = 1.0f / 1024.0f;

// From stored bytes to numbers that may be averaged, and back. What that
// means depends on the use:
//   colours    light, not its sRGB code; under a mask weighted by alpha
//   normals    the vector itself; its average gets shorter where directions
//              differ, and that length is worth keeping
//   roughness  the variance of the slopes of the microscopic facets, which
//              is roughness to the fourth power (alpha squared)
struct Meaning {
    bool srgb;
    uint8_t uses;
    std::array<float, 256> linear;       // of a stored colour

    Meaning(bool is_srgb, uint8_t what) : srgb(is_srgb), uses(what)
    {
        for (size_t i = 0; i < linear.size(); ++i) {
            linear[i] = srgb ? to_linear(static_cast<float>(i) / 255.0f) : static_cast<float>(i) / 255.0f;
        }
    }
    bool normal() const { return uses == kUseNormal; }

    glm::vec4 read(const uint8_t* p) const
    {
        if (normal()) return glm::vec4(direction(p), 1.0f);
        glm::vec4 t(linear[p[0]], linear[p[1]], linear[p[2]], static_cast<float>(p[3]) / 255.0f);
        if (uses & kUseMetalRough) {
            t.y *= t.y;
            t.y *= t.y;
        }
        if (uses & kUseMask) t = glm::vec4(glm::vec3(t) * (t.a + kLeastWeight), t.a);
        return t;
    }

    void write(glm::vec4 t, uint8_t* p) const
    {
        if (normal()) {
            const float length = glm::length(glm::vec3(t));
            t = glm::vec4(length > 1e-3f ? glm::vec3(t) / length : glm::vec3(0, 0, 1), 1.0f) * 0.5f + 0.5f;
        } else {
            if (uses & kUseMask) t = glm::vec4(glm::vec3(t) / (t.a + kLeastWeight), t.a);
            if (uses & kUseMetalRough) t.y = std::sqrt(std::sqrt(t.y));
            if (srgb) t = {to_srgb(t.r), to_srgb(t.g), to_srgb(t.b), t.a};
        }
        for (int c = 0; c < 4; ++c) p[c] = to_byte(t[c]);
    }
};

// book-begin: coverage
// Averaging blurs a leaf's outline, and seen from afar a tree would lose its
// leaves (or a fence close its gaps). So alpha is scaled until the same share
// of texels is solid as in the original (Castano 2010).
void keep_coverage(Level& level, float cutoff, float coverage)
{
    const size_t count = level.texels.size();
    const size_t solid = static_cast<size_t>(coverage * static_cast<float>(count) + 0.5f);
    if (solid == 0 || solid >= count) return;
    std::vector<float> alphas;
    alphas.reserve(count);
    for (const glm::vec4& t : level.texels) alphas.push_back(t.a);
    // In order of alpha, the threshold belongs behind the last one that should
    // be solid. Where several have the same alpha, all of them go to one side:
    // the one that comes closer.
    std::sort(alphas.begin(), alphas.end(), std::greater<>());
    const auto [first, end] = std::equal_range(alphas.begin(), alphas.end(), alphas[solid - 1], std::greater<>());
    const size_t before = static_cast<size_t>(first - alphas.begin()), with = static_cast<size_t>(end - alphas.begin());
    const size_t cut = before > 0 && solid - before < with - solid ? before : with;
    if (cut >= count) return;
    const float threshold = (alphas[cut - 1] + alphas[cut]) * 0.5f;
    for (glm::vec4& t : level.texels) {
        const float alpha = std::min(t.a * cutoff / threshold, 1.0f);
        t = glm::vec4(glm::vec3(t) * ((alpha + kLeastWeight) / (t.a + kLeastWeight)), alpha);   // the colour stays
    }
}
// book-end: coverage

// book-begin: lost-normals
// Where a texel of a small level stands for normals that point in different
// directions, the surface seen from there is rougher than each of its points.
// The average of unit vectors is shorter than 1, the more they differ; from
// its length follows how far they spread (Toksvig 2005; the formula is that
// for the von Mises-Fisher distribution), and variances add up.
float added_variance(glm::vec3 mean, float scale)
{
    const float r = std::min(glm::length(mean), 1.0f);
    if (r > 0.99999f) return 0.0f;
    const float spread = 2.0f * (1.0f - r * r) / std::max(r * (3.0f - r * r), 1e-4f);   // 2 / kappa
    return spread * scale * scale;       // a stronger normal map has steeper slopes
}
// book-end: lost-normals

// The mean normal around the texel at (x, y) of a level of the given size.
glm::vec3 mean_normal(const Level& normals, uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
    const uint32_t nx = std::min(uint32_t((float(x) + 0.5f) / float(width) * float(normals.width)), normals.width - 1);
    const uint32_t ny = std::min(uint32_t((float(y) + 0.5f) / float(height) * float(normals.height)), normals.height - 1);
    return glm::vec3(normals.at(nx, ny));
}

void encoders_init()
{
    static std::once_flag once;
    std::call_once(once, [] {
        bc7enc_compress_block_init();
        rgbcx::init();
    });
}

// Compresses 8-bit pixels, one row of blocks per piece of work.
void encode(TextureFormat format, const uint8_t* rgba, const TextureLevel& level, uint8_t* out, uint32_t threads, const std::atomic<bool>* stop)
{
    bc7enc_compress_block_params params;
    bc7enc_compress_block_params_init(&params);
    bc7enc_compress_block_params_init_linear_weights(&params);
    const uint32_t bytes = block_size(format).bytes, columns = (level.width + 3) / 4, rows = (level.height + 3) / 4;
    share_work(rows, threads, [&](uint32_t row) {
        if (stop && *stop) return;
        for (uint32_t column = 0; column < columns; ++column) {
            // Blocks that stick out over the edge repeat the last texel.
            uint8_t texels[16][4];
            for (uint32_t i = 0; i < 16; ++i) {
                const uint32_t x = std::min(column * 4 + i % 4, level.width - 1), y = std::min(row * 4 + i / 4, level.height - 1);
                std::memcpy(texels[i], rgba + (size_t{y} * level.width + x) * 4, 4);
            }
            uint8_t* block = out + (size_t{row} * columns + column) * bytes;
            if (format == TextureFormat::Bc7) {
                bc7enc_compress_block(block, texels, &params);
                continue;
            }
            for (uint32_t channel = 0; channel < (format == TextureFormat::Bc5 ? 2u : 1u); ++channel) {
                uint8_t numbers[16];
                for (uint32_t i = 0; i < 16; ++i) numbers[i] = texels[i][channel];
                bc4_encode(numbers, block + channel * 8);
            }
        }
    });
}

}   // namespace

TextureFormat texture_format(const TextureRole& role, uint32_t width, uint32_t height, bool compress)
{
    if (!compress || uint64_t{width} * height <= kMaxPlainTexels) return TextureFormat::Rgba8;
    if (role.uses == kUseNormal) return TextureFormat::Bc5;
    if (role.uses == kUseOcclusion) return TextureFormat::Bc4;
    return TextureFormat::Bc7;
}

TextureImage texture_bake(Pixels pixels, bool srgb, const TextureRole& role, Pixels normals, bool compress, uint32_t threads)
{
    const Meaning meaning(srgb, role.uses), normal_meaning(false, kUseNormal);
    TextureImage image = texture_image_layout(TextureFormat::Rgba8, srgb, pixels.width, pixels.height);

    // Channels nobody reads would cost the others precision.
    const bool red = (role.uses & ~kUseMetalRough) != 0 || role.uses == 0, alpha = (role.uses & kUseMask) != 0;
    const auto clean = [&](uint8_t* p) {
        if (!red) p[0] = 0;
        if (!alpha && role.uses != 0) p[3] = 255;
    };

    const size_t texels = size_t{pixels.width} * pixels.height;
    size_t solid = 0;
    for (size_t i = 0; i < texels; ++i) {
        uint8_t* p = &image.bytes[i * 4];
        std::memcpy(p, pixels.rgba + i * 4, 4);
        if (meaning.normal()) meaning.write(meaning.read(p), p);   // files are not always careful
        if (static_cast<float>(p[3]) / 255.0f >= role.alpha_cutoff) ++solid;
        clean(p);
    }
    const float coverage = static_cast<float>(solid) / static_cast<float>(texels);

    // Each level comes from the one before, and the averages stay unrounded.
    Level level, normal_level;
    const bool rough = (role.uses & kUseMetalRough) && normals.rgba;
    const auto next_normals = [&] {
        if (normal_level.texels.empty()) {
            normal_level = halve(normals.width, normals.height, [&](uint32_t x, uint32_t y) {
                return normal_meaning.read(normals.rgba + (size_t{y} * normals.width + x) * 4);
            });
        } else if (normal_level.width > 1 || normal_level.height > 1) {
            normal_level = halve(normal_level.width, normal_level.height, [&](uint32_t x, uint32_t y) { return normal_level.at(x, y); });
        }
    };
    const float factor2 = role.roughness * role.roughness, factor4 = std::max(factor2 * factor2, 1e-6f);
    for (size_t i = 1; i < image.levels.size(); ++i) {
        level = i == 1 ? halve(pixels.width, pixels.height,
                               [&](uint32_t x, uint32_t y) { return meaning.read(pixels.rgba + (size_t{y} * pixels.width + x) * 4); })
                       : halve(level.width, level.height, [&](uint32_t x, uint32_t y) { return level.at(x, y); });
        // What gets stored may differ from what the next level is made of.
        Level stored = level;
        if (alpha) keep_coverage(stored, role.alpha_cutoff, coverage);
        if (rough) {
            // The normal map's level with as many texels, if it is another size.
            if (i == 1) next_normals();
            while (normal_level.width / 2 >= level.width && normal_level.height / 2 >= level.height && normal_level.width > 1) next_normals();
            for (uint32_t y = 0; y < level.height; ++y) {
                for (uint32_t x = 0; x < level.width; ++x) {
                    float& variance = stored.texels[size_t{y} * level.width + x].y;
                    variance += added_variance(mean_normal(normal_level, x, y, level.width, level.height), role.normal_scale) / factor4;
                }
            }
        }
        uint8_t* to = &image.bytes[image.levels[i].offset];
        for (size_t k = 0; k < stored.texels.size(); ++k) {
            meaning.write(stored.texels[k], to + k * 4);
            clean(to + k * 4);
        }
    }
    const TextureFormat format = texture_format(role, pixels.width, pixels.height, compress);
    return format == TextureFormat::Rgba8 ? image : texture_compress(image, format, threads);
}

TextureImage texture_compress(const TextureImage& plain, TextureFormat format, uint32_t threads, const std::atomic<bool>* stop)
{
    encoders_init();
    TextureImage image = texture_image_layout(format, plain.srgb, plain.levels[0].width, plain.levels[0].height);
    for (size_t i = 0; i < image.levels.size(); ++i) {
        encode(format, &plain.bytes[plain.levels[i].offset], image.levels[i], &image.bytes[image.levels[i].offset], threads, stop);
    }
    return stop && *stop ? TextureImage{} : image;
}

std::vector<uint8_t> texture_decode(const TextureImage& image, size_t number)
{
    encoders_init();
    const TextureLevel& level = image.levels[number];
    const uint8_t* from = image.bytes.data() + level.offset;
    if (image.format == TextureFormat::Rgba8) return {from, from + level.size};
    std::vector<uint8_t> rgba(size_t{level.width} * level.height * 4);
    const uint32_t columns = (level.width + 3) / 4, bytes = block_size(image.format).bytes;
    for (uint32_t y = 0; y < level.height; y += 4) {
        for (uint32_t x = 0; x < level.width; x += 4) {
            const uint8_t* block = from + (size_t{y / 4} * columns + x / 4) * bytes;
            bc7decomp::color_rgba texels[16];
            for (auto& t : texels) t.r = t.g = t.b = 0, t.a = 255;
            if (image.format == TextureFormat::Bc7) bc7decomp::unpack_bc7(block, texels);
            else if (image.format == TextureFormat::Bc5) rgbcx::unpack_bc5(block, texels);
            else rgbcx::unpack_bc4(block, &texels[0].r);
            for (uint32_t i = 0; i < 16; ++i) {
                if (x + i % 4 >= level.width || y + i / 4 >= level.height) continue;
                std::memcpy(&rgba[(size_t{y + i / 4} * level.width + x + i % 4) * 4], &texels[i], 4);
            }
        }
    }
    return rgba;
}
