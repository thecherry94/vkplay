#include "base/environment.h"

#include "base/image_io.h"
#include "base/log.h"
#include "base/platform.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <string>

namespace {

constexpr double kPi = 3.14159265358979323846;
// Texels with less than this share of all light count as black when choosing.
constexpr double kMinShare = 1e-20;

double luminance(glm::vec4 c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b; }

// book-begin: alias
// Vose's alias method. Every slot gets the same chance and is shared by at
// most two items: itself, up to a threshold, and one other. Choosing takes
// one multiplication and one comparison, however uneven the weights are.
// False if there is nothing to choose; the table then chooses evenly.
bool alias_table(std::span<const double> weights, std::span<glm::vec2> table)
{
    const size_t n = weights.size();
    double sum = 0;
    for (const double w : weights) sum += w;
    for (size_t i = 0; i < n; ++i) table[i] = {1.0f, static_cast<float>(i)};
    if (!(sum > 0)) return false;

    std::vector<double> share(n);   // 1: exactly one slot's worth
    std::vector<size_t> small, large;
    for (size_t i = 0; i < n; ++i) {
        share[i] = weights[i] * (static_cast<double>(n) / sum);
        (share[i] < 1 ? small : large).push_back(i);
    }
    while (!small.empty() && !large.empty()) {
        const size_t s = small.back(), l = large.back();
        small.pop_back();
        table[s] = {static_cast<float>(share[s]), static_cast<float>(l)};
        share[l] -= 1 - share[s];
        if (share[l] < 1) {
            large.pop_back();
            small.push_back(l);
        }
    }
    // What is left has a share of 1 up to rounding and keeps its slot. But an
    // item of weight 0 must never be chosen, not even through rounding.
    const size_t heaviest = static_cast<size_t>(std::max_element(weights.begin(), weights.end()) - weights.begin());
    for (const size_t s : small) {
        if (weights[s] == 0) table[s] = {0.0f, static_cast<float>(heaviest)};
    }
    return true;
}
// book-end: alias

}   // namespace

// The rule for extremely bright texels, such as the sun in a photograph:
// they are kept. Dimming them would quietly darken every picture lit by the
// file, and choosing by brightness is made for them. What no photograph
// contains (kMaxEnvironmentLight) is refused, not clamped. A photograph with
// a sun in it replaces the scene's own sun: do not add both.
bool environment_build(const char* name, uint32_t width, uint32_t height, const std::vector<glm::vec3>& light,
                       EnvironmentData& out)
{
    if (width < 4 || width > kMaxEnvironmentWidth || width != 2 * height) {
        log_error("environment '{}': {} x {} pixels; it must be twice as wide as high, at most {} wide", name, width,
                  height, kMaxEnvironmentWidth);
        return false;
    }
    const size_t count = static_cast<size_t>(width) * height;
    if (light.size() != count) {
        log_error("environment '{}': {} pixels instead of {}", name, light.size(), count);
        return false;
    }
    for (size_t i = 0; i < count; ++i) {
        for (int c = 0; c < 3; ++c) {
            // Written so that NaN fails too.
            if (!(light[i][c] >= 0 && light[i][c] <= kMaxEnvironmentLight)) {
                log_error("environment '{}': impossible light {} at column {}, row {}", name, light[i][c], i % width,
                          i / width);
                return false;
            }
        }
    }

    out = {};
    out.size = {width, height, 0, 0};
    out.texels.resize(count);
    out.columns.resize(count);
    out.rows.resize(2 * static_cast<size_t>(height) + 1);
    for (size_t i = 0; i < count; ++i) out.texels[i] = glm::vec4(light[i], 0.0f);

    // book-begin: weights
    // The weight of a texel is the light arriving through its cell: the
    // interpolated luminance integrated over the cell's solid angle, exactly.
    // Interpolation mixes in the neighbours. Along a row, a cell's average is
    // 1/8 left + 3/4 itself + 1/8 right. From row to row the solid angle
    // changes too; with the row's middle at angle m and half its height h, the
    // integral of r / 2h * sin(m -+ r) over r from 0 to h is a -+ b.
    const double h = kPi / (2.0 * height);
    std::vector<double> weights(count), row_weights(height), solid_angle(height);
    for (uint32_t y = 0; y < height; ++y) {
        const double m = kPi * (y + 0.5) / height, cell_width = 2 * kPi / width;
        const double a = std::sin(m) * (h * std::sin(h) + std::cos(h) - 1) / (2 * h);
        const double b = std::cos(m) * (std::sin(h) - h * std::cos(h)) / (2 * h);
        const double all = 2 * std::sin(m) * std::sin(h);
        const double share[3] = {cell_width * (a - b), cell_width * (all - 2 * a), cell_width * (a + b)};
        const uint32_t from[3] = {y > 0 ? y - 1 : 0, y, std::min(y + 1, height - 1)};
        solid_angle[y] = cell_width * all;
        for (uint32_t x = 0; x < width; ++x) {
            const uint32_t left = x > 0 ? x - 1 : width - 1, right = x + 1 < width ? x + 1 : 0;
            double sum = 0;
            for (int i = 0; i < 3; ++i) {
                const glm::vec4* row = &out.texels[static_cast<size_t>(from[i]) * width];
                sum += share[i] * (0.125 * luminance(row[left]) + 0.75 * luminance(row[x]) + 0.125 * luminance(row[right]));
            }
            weights[static_cast<size_t>(y) * width + x] = sum;
        }
    }
    // book-end: weights

    double total = 0, brightest = 0;
    for (const double w : weights) total += w;
    for (const glm::vec4& t : out.texels) brightest = std::max(brightest, luminance(t));
    out.params = {static_cast<float>(total), static_cast<float>(brightest), 0.0f, 0.0f};
    // Without any light every direction is as good as another.
    const bool black = !(total > 0);
    for (uint32_t y = 0; y < height; ++y) {
        const std::span<double> row(&weights[static_cast<size_t>(y) * width], width);
        for (double& w : row) {
            if (black) w = solid_angle[y];
            else if (w < kMinShare * total) w = 0;
            row_weights[y] += w;
        }
        alias_table(row, std::span(&out.columns[static_cast<size_t>(y) * width], width));
    }
    alias_table(row_weights, std::span(out.rows.data(), height));
    double sum = 0;
    for (const double w : row_weights) sum += w;
    for (size_t i = 0; i < count; ++i) out.texels[i].w = static_cast<float>(weights[i] / (sum * solid_angle[i / width]));

    for (uint32_t y = 0; y <= height; ++y) {
        const double s = std::sin(h * y), c = std::cos(h * y);
        out.rows[height + y] = {static_cast<float>(s * s), static_cast<float>(y == height ? 0.0 : c * c)};
    }
    return true;
}

bool environment_read(const std::filesystem::path& hdr, EnvironmentData& out)
{
    const std::string name = path_text(hdr);
    uint32_t width = 0, height = 0;
    std::vector<glm::vec3> light;
    return read_hdr(hdr, kMaxEnvironmentWidth, width, height, light) &&
           environment_build(name.c_str(), width, height, light, out);
}

// Just enough of the shading language for the function below.
namespace sky {

using float3 = glm::vec3;
float lerp(double a, double b, double t) { return static_cast<float>(a + (b - a) * t); }
float3 lerp(float3 a, float3 b, float t) { return a + (b - a) * t; }
float saturate(float x) { return std::clamp(x, 0.0f, 1.0f); }
float pow(double x, double y) { return static_cast<float>(std::pow(x, y)); }
float smoothstep(float low, float high, float x)
{
    const float t = saturate((x - low) / (high - low));
    return t * t * (3 - 2 * t);
}

// book-begin: sky
// The body is the one in shaders/sky.slang, character by character; the
// test `environment` compares the two texts.
float3 sky_light(float3 d, float blur)
{
    const float3 zenith = float3(0.22, 0.42, 0.85);
    const float3 horizon = float3(0.80, 0.88, 1.00);
    const float3 ground = float3(0.22, 0.20, 0.17);
    const float width = lerp(0.02, 1.0, blur);
    const float3 above = lerp(horizon, zenith, pow(saturate(d.y), 0.5) * lerp(1.0, 0.7, blur));
    return lerp(ground, above, smoothstep(-width, width, d.y));
}
// book-end: sky

}   // namespace sky

glm::vec3 environment_sky(glm::vec3 direction)
{
    return sky::sky_light(direction, 0);
}

bool environment_build_sky(EnvironmentData& out)
{
    constexpr uint32_t kWidth = 1024, kHeight = 512;
    std::vector<glm::vec3> light;
    light.reserve(static_cast<size_t>(kWidth) * kHeight);
    for (uint32_t y = 0; y < kHeight; ++y) {
        // The sky is the same in all compass directions.
        const double angle = kPi * (y + 0.5) / kHeight;
        light.insert(light.end(), kWidth,
                     environment_sky({static_cast<float>(std::sin(angle)), static_cast<float>(std::cos(angle)), 0.0f}));
    }
    return environment_build("computed sky", kWidth, kHeight, light, out);
}

bool environment_upload(Gpu& gpu, const EnvironmentData& data, Environment& out)
{
    const size_t texel_bytes = data.texels.size() * sizeof(glm::vec4);
    const size_t column_bytes = data.columns.size() * sizeof(glm::vec2);
    const size_t row_bytes = data.rows.size() * sizeof(glm::vec2);
    std::vector<uint8_t> bytes;
    bytes.reserve(texel_bytes + column_bytes + row_bytes);
    const auto append = [&](const void* from, size_t size) {
        bytes.insert(bytes.end(), static_cast<const uint8_t*>(from), static_cast<const uint8_t*>(from) + size);
    };
    append(data.texels.data(), texel_bytes);
    append(data.columns.data(), column_bytes);
    append(data.rows.data(), row_bytes);
    out = {.columns_offset = texel_bytes, .rows_offset = texel_bytes + column_bytes, .size = data.size, .params = data.params};
    return buffer_create_with_data(gpu, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                                   bytes.data(), bytes.size(), out.buffer);
}

bool environment_from_file(Gpu& gpu, const std::filesystem::path& hdr, Environment& out)
{
    EnvironmentData data;
    return environment_read(hdr, data) && environment_upload(gpu, data, out);
}

bool environment_from_sky(Gpu& gpu, Environment& out)
{
    EnvironmentData data;
    return environment_build_sky(data) && environment_upload(gpu, data, out);
}

EnvironmentRef environment_ref(Gpu& gpu, const Environment& environment)
{
    if (!environment.buffer.buffer) return {};   // size 0: the shader reads nothing and sees black
    const VkDeviceAddress start = buffer_address(gpu, environment.buffer);
    return {
        .texels = start,
        .rows = start + environment.rows_offset,
        .columns = start + environment.columns_offset,
        .size = environment.size,
        .params = environment.params,
    };
}

void environment_destroy(Gpu& gpu, Environment& environment)
{
    buffer_destroy(gpu, environment.buffer);
    environment = {};
}
