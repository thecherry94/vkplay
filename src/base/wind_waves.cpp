#include "base/wind_waves.h"

#include "base/compute.h"
#include "base/compute_images.h"
#include "base/layouts.h"
#include "base/log.h"
#include "base/vk_util.h"
#include "base/water.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>

namespace {

// Must match Push in shaders/wind_waves.slang.
struct Push {
    VkDeviceAddress start, turns, between, slopes;
    float clock;
    uint32_t map;
    float per_metre[kWaveMaps];
};
static_assert(sizeof(Push) == 48);

constexpr double kTurn = 2 * std::numbers::pi, kGravity = 9.81;
constexpr double kShort = kTurn / 0.05, kShortest = kTurn / 0.006;     // per metre: ripples begin at 5 cm, and end at 6 mm, where water is stiff
constexpr size_t kCells = size_t{kWaveCells} * kWaveCells;

// Angular frequency of the waves that carry most, and the lowest wave number there is.
double peak_of(const LakeWind& w) { return kTurn / (0.286 * std::cbrt(kGravity * w.fetch / (w.speed * w.speed)) * w.speed / kGravity); }
double longest(const LakeWind& w) { return peak_of(w) * peak_of(w) / kGravity * 0.55; }

double north_sea(const LakeWind& w, double k)
{
    const double peak = peak_of(w), alpha = 0.076 * std::pow(w.speed * w.speed / (w.fetch * kGravity), 0.22), o = std::sqrt(kGravity * k), wide = o < peak ? 0.07 : 0.09;
    const double by_frequency = alpha * kGravity * kGravity / std::pow(o, 5) * std::exp(-1.25 * std::pow(peak / o, 4)) *
                                std::pow(3.3, std::exp(-std::pow((o - peak) / (wide * peak), 2) / 2));
    return k * k * k * by_frequency * 0.5 * std::sqrt(kGravity / k);
}

// What the long waves have by that formula, which goes too far for a short way of water: ripples have at least a quarter.
struct Shares {
    double longer, each_ripple;         // a factor for the formula, and the steepness of all that is shorter
};
Shares shares_of(const LakeWind& w)
{
    double sum = 0;
    constexpr int kSteps = 4000;
    const double from = std::log(longest(w)), step = (std::log(kShort) - from) / kSteps;
    for (int i = 0; i < kSteps; ++i) sum += north_sea(w, std::exp(from + (i + 0.5) * step)) * step;
    const double all = all_steepness(w), longer = std::min(sum, 0.75 * all);
    return {sum > 0 ? longer / sum : 0, (all - longer) / std::log(kShortest / kShort)};
}

double steepness(const LakeWind& w, const Shares& s, double k)
{
    if (!(k >= longest(w)) || k >= kShortest) return 0;
    return k < kShort ? north_sea(w, k) * s.longer : s.each_ripple;
}

// Long waves run with the wind, ripples nearly everywhere: to how many radians on either side.
double fans_out(const LakeWind& w, double k) { return std::numbers::pi * 0.75 * std::min(1.0, 0.35 + 0.25 * std::log(k / longest(w)) / 2.3); }

// The boundary between the maps: waves of 24 cm. The large one still has five cells for each of them.
constexpr double kBoundary = kTurn / 0.24;

struct Chance {
    uint32_t state;
    double next()                       // 0 to 1, neither of them
    {
        state = state * 747796405u + 2891336453u;
        const uint32_t word = ((state >> ((state >> 28) + 4)) ^ state) * 277803737u;
        return ((word >> 22 ^ word) + 0.5) / 4294967296.0;
    }
    std::complex<double> spread()       // both parts normally spread, together of variance 1
    {
        const double r = std::sqrt(-std::log(next())), a = kTurn * next();
        return {r * std::cos(a), r * std::sin(a)};
    }
};

int signed_cell(uint32_t i) { return i < kWaveCells / 2 ? static_cast<int>(i) : static_cast<int>(i) - static_cast<int>(kWaveCells); }

void add_up(std::array<std::complex<double>, kWaveCells>& v)      // as in the shader, but in place and by another order
{
    for (uint32_t i = 1, j = 0; i < kWaveCells; ++i) {
        uint32_t bit = kWaveCells / 2;
        for (; j & bit; bit /= 2) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(v[i], v[j]);
    }
    for (uint32_t length = 2; length <= kWaveCells; length *= 2) {
        for (uint32_t k = 0; k < length / 2; ++k) {
            const std::complex<double> turn = std::polar(1.0, kTurn * k / length);
            for (uint32_t i = k; i < kWaveCells; i += length) {
                const std::complex<double> a = v[i], b = v[i + length / 2] * turn;
                v[i] = a + b;
                v[i + length / 2] = a - b;
            }
        }
    }
}

}   // namespace

double all_steepness(const LakeWind& w) { return w.speed > 0 ? 0.003 + 0.00512 * w.speed : 0; }
double wave_steepness(const LakeWind& w, double per_metre) { return w.speed > 0 ? steepness(w, shares_of(w), per_metre) : 0; }

glm::vec2 blows_to(const LakeWind& w)
{
    const float a = glm::radians(w.from);
    return {-std::sin(a), std::cos(a)};
}

// book-begin: wave-spectrum
WaveSpectrum wave_spectrum(const LakeWind& wind, uint32_t seed)
{
    WaveSpectrum s;
    s.start.resize(kWaveMaps * kCells);
    s.turns.resize(kWaveMaps * kCells);
    if (!(wind.speed > 0)) return s;
    const Shares shares = shares_of(wind);
    std::vector<std::complex<double>> heights(kCells);
    for (uint32_t map = 0; map < kWaveMaps; ++map) {
        Chance chance = {seed * 7919 + map};
        const double cell = kTurn / kWaveMapSize[map], low = map == 0 ? 0 : kBoundary, high = map == 0 ? kBoundary : 1e9;
        for (uint32_t z = 0; z < kWaveCells; ++z) {
            for (uint32_t x = 0; x < kWaveCells; ++x) {
                const size_t at = size_t{z} * kWaveCells + x;
                const double kx = signed_cell(x) * cell, kz = signed_cell(z) * cell, k = std::hypot(kx, kz);
                const std::complex<double> by_chance = chance.spread();     // always drawn, so that another wind has the same waves, only higher
                heights[at] = 0;
                // The waves at the very edge of the table have no partner that runs against them.
                if (k == 0 || k < low || k >= high || x == kWaveCells / 2 || z == kWaveCells / 2) continue;
                const double half = fans_out(wind, k), aside = std::abs(std::atan2(kz, kx));
                if (aside > half) continue;
                const double slopes = steepness(wind, shares, k) / (2 * half) * cell * cell / (k * k);        // variance of slopes that this cell of the table brings
                heights[at] = by_chance * std::sqrt(slopes / (2 * k * k));      // half of it from the wave, half from its mirror image
                s.turns[map * kCells + at] = 0;
            }
        }
        for (uint32_t z = 0; z < kWaveCells; ++z) {
            for (uint32_t x = 0; x < kWaveCells; ++x) {
                const size_t at = size_t{z} * kWaveCells + x, against = size_t{(kWaveCells - z) % kWaveCells} * kWaveCells + (kWaveCells - x) % kWaveCells;
                const double k = std::hypot(signed_cell(x) * cell, signed_cell(z) * cell);
                s.start[map * kCells + at] = {glm::vec4(heights[at].real(), heights[at].imag(), heights[against].real(), -heights[against].imag())};
                s.turns[map * kCells + at] = static_cast<float>(std::round(wave_speed(k, 100) * kWavesRepeat / kTurn) * kTurn / kWavesRepeat);
            }
        }
    }
    // What is finer than the small map can draw, along and across alike.
    const double finest = kTurn / kWaveMapSize[1] * kWaveCells / 2;
    s.rest = static_cast<float>(0.5 * shares.each_ripple * std::max(std::log(kShortest / finest), 0.0));
    return s;
}
// book-end: wave-spectrum

std::vector<glm::vec2> wave_slopes(const WaveSpectrum& s, double clock)
{
    std::vector<glm::vec2> slopes(kWaveMaps * kCells);
    std::vector<std::complex<double>> all(kCells);
    std::array<std::complex<double>, kWaveCells> lane;
    const double now = std::fmod(clock, kWavesRepeat);
    for (uint32_t map = 0; map < kWaveMaps; ++map) {
        const double cell = kTurn / kWaveMapSize[map];
        for (uint32_t z = 0; z < kWaveCells; ++z) {
            for (uint32_t x = 0; x < kWaveCells; ++x) {
                const size_t at = map * kCells + size_t{z} * kWaveCells + x;
                const glm::vec4 h = s.start[at].height;
                const std::complex<double> turn = std::polar(1.0, double{s.turns[at]} * now), height = std::complex<double>(h.x, h.y) * std::conj(turn) + std::complex<double>(h.z, h.w) * turn;
                lane[x] = std::complex<double>(-signed_cell(z) * cell, signed_cell(x) * cell) * height;
            }
            add_up(lane);
            std::ranges::copy(lane, all.begin() + static_cast<std::ptrdiff_t>(size_t{z} * kWaveCells));
        }
        for (uint32_t x = 0; x < kWaveCells; ++x) {
            for (uint32_t z = 0; z < kWaveCells; ++z) lane[z] = all[size_t{z} * kWaveCells + x];
            add_up(lane);
            for (uint32_t z = 0; z < kWaveCells; ++z) slopes[map * kCells + size_t{z} * kWaveCells + x] = {lane[z].real(), lane[z].imag()};
        }
    }
    return slopes;
}

bool wind_waves_create(Gpu& gpu, const LakeWind& wind, WindWaves& out)
{
    const WaveSpectrum spectrum = wave_spectrum(wind);
    out.rest = spectrum.rest;
    // In the card's own memory: all of it is read in every frame.
    const VkBufferUsageFlags by_address = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    if (!buffer_create_with_data(gpu, by_address, spectrum.start.data(), spectrum.start.size() * sizeof(WaveStart), out.start) ||
        !buffer_create_with_data(gpu, by_address, spectrum.turns.data(), spectrum.turns.size() * sizeof(float), out.turns) ||
        !buffer_create(gpu, kWaveMaps * kCells * sizeof(glm::vec2), by_address, false, out.between) || !buffer_create(gpu, kWaveMaps * kCells * sizeof(glm::vec2), by_address | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, out.slopes)) {
        return false;
    }
    for (uint32_t map = 0; map < kWaveMaps; ++map) {
        if (!image_create(gpu, {.extent = {kWaveCells, kWaveCells}, .format = VK_FORMAT_R16G16B16A16_SFLOAT, .usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                                .mip_levels = kWaveLevels},
                          out.maps[map])) {
            return false;
        }
        for (uint32_t level = 0; level < kWaveLevels; ++level) {
            const VkImageViewCreateInfo view = {
                .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                .image = out.maps[map].image,
                .viewType = VK_IMAGE_VIEW_TYPE_2D,
                .format = VK_FORMAT_R16G16B16A16_SFLOAT,
                .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, level, 1, 0, 1},
            };
            if (vkCreateImageView(gpu.device, &view, nullptr, &out.views[map][level]) != VK_SUCCESS) return false;
        }
    }
    VkDescriptorSetLayoutBinding levels = set_binding(0, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE);
    levels.descriptorCount = kWaveLevels;
    const VkDescriptorSetLayoutBinding bindings[] = {levels};
    if (!push_set_layout_create(gpu, bindings, out.set_layout)) return false;
    const VkDescriptorSetLayout sets[] = {out.set_layout};
    return pipeline_layout_create(gpu, sets, VK_SHADER_STAGE_COMPUTE_BIT, sizeof(Push), out.layout) && compute_pipeline_create(gpu, "wind_waves.spv", "cs_wave_rows", out.layout, out.rows) &&
           compute_pipeline_create(gpu, "wind_waves.spv", "cs_wave_columns", out.layout, out.columns) && compute_pipeline_create(gpu, "wind_waves.spv", "cs_wave_levels", out.layout, out.levels) &&
           compute_pipeline_create(gpu, "wind_waves.spv", "cs_wave_last", out.layout, out.last_levels);
}

void wind_waves_destroy(Gpu& gpu, WindWaves& w)
{
    for (VkPipeline pipeline : {w.rows, w.columns, w.levels, w.last_levels}) {
        if (pipeline) vkDestroyPipeline(gpu.device, pipeline, nullptr);
    }
    if (w.layout) vkDestroyPipelineLayout(gpu.device, w.layout, nullptr);
    if (w.set_layout) vkDestroyDescriptorSetLayout(gpu.device, w.set_layout, nullptr);
    for (uint32_t map = 0; map < kWaveMaps; ++map) {
        for (VkImageView view : w.views[map]) {
            if (view) vkDestroyImageView(gpu.device, view, nullptr);
        }
        image_destroy(gpu, w.maps[map]);
    }
    for (GpuBuffer* buffer : {&w.start, &w.turns, &w.between, &w.slopes}) buffer_destroy(gpu, *buffer);
    w = {};
}

// book-begin: draw-waves
void wind_waves_draw(WindWaves& w, VkCommandBuffer cmd, GpuTimers* timers, double clock)
{
    const double now = std::fmod(std::max(clock, 0.0), kWavesRepeat);
    if (now == w.shown) return;
    const uint32_t timer = gpu_timer_begin(timers, cmd, "waves");
    constexpr VkPipelineStageFlags2 kCompute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    constexpr VkAccessFlags2 kBoth = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    Push push = {w.start.address, w.turns.address, w.between.address, w.slopes.address, static_cast<float>(now), 0, {}};
    for (uint32_t map = 0; map < kWaveMaps; ++map) push.per_metre[map] = static_cast<float>(kTurn / kWaveMapSize[map]);
    const auto send = [&] { vkCmdPushConstants(cmd, w.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push); };
    send();
    // The frame before may still be reading what it made of them.
    for (const GpuImage& map : w.maps) {
        image_barrier(cmd, map.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, kCompute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_READ_BIT, kCompute, kBoth);
    }
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, w.rows);
    vkCmdDispatch(cmd, 1, kWaveCells, kWaveMaps);
    memory_barrier(cmd, kCompute, kBoth, kCompute, kBoth);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, w.columns);
    vkCmdDispatch(cmd, 1, kWaveCells, kWaveMaps);
    memory_barrier(cmd, kCompute, kBoth, kCompute, kBoth);
    for (const VkPipeline pipeline : {w.levels, w.last_levels}) {
        vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
        for (push.map = 0; push.map < kWaveMaps; ++push.map) {
            VkDescriptorImageInfo infos[kWaveLevels];
            for (uint32_t level = 0; level < kWaveLevels; ++level) infos[level] = {.imageView = w.views[push.map][level], .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
            VkWriteDescriptorSet entry = image_entry(0, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, infos[0]);
            entry.descriptorCount = kWaveLevels;
            vkCmdPushDescriptorSet(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, w.layout, 0, 1, &entry);
            send();
            const uint32_t groups = pipeline == w.levels ? kWaveCells / 32 : 1;
            vkCmdDispatch(cmd, groups, groups, 1);
        }
        if (pipeline == w.levels) memory_barrier(cmd, kCompute, kBoth, kCompute, kBoth);
    }
    for (const GpuImage& map : w.maps) {
        image_barrier(cmd, map.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, kCompute, kBoth, kCompute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }
    memory_barrier(cmd, kCompute, kBoth, kCompute, kBoth);         // and for whoever reads the numbers
    gpu_timer_end(timers, cmd, timer);
    w.shown = now;
}
// book-end: draw-waves
