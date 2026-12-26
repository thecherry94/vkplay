// The waves that wind makes on a lake, as two square maps of slopes that repeat: one 11 m wide for the waves one sees, one of 1.3 m for
// the ripples on them. Both hold tens of thousands of waves, each running at the speed its length has, added up by a Fourier transform in every frame
// (Tessendorf, "Simulating Ocean Water", 2004). How high and how long they are follows from the wind and from how much water it has blown over.
//
// Beside the slopes stand their squares. So whoever reads a coarser level, for a pixel that covers more than one wave, learns two things in one
// read: how the water leans there on the whole, and how much the slopes in it differ from that (Olano and Baker, "LEAN Mapping", 2010).
#pragma once

#include "base/buffer.h"
#include "base/gpu.h"
#include "base/gpu_timers.h"
#include "base/image.h"

#include <glm/glm.hpp>

#include <vector>

struct LakeWind {
    float speed = 0;                    // metres per second, ten metres up; 0: none
    float from = 0;                     // degrees, 0: from the north (-z), 90: from the east
    float fetch = 400;                  // so many metres of water it has blown over
};
constexpr uint32_t kWaveMaps = 2, kWaveCells = 256, kWaveLevels = 9;
constexpr float kWaveMapSize[kWaveMaps] = {11.0f, 1.3f};        // metres
constexpr double kWavesRepeat = 512;    // seconds, after which all of it starts again: so a clock that has run for hours is as exact as a new one

// book-begin: spectrum
// How steep waves of a certain length are in this wind: the variance of their slopes for each factor e of length. `per_metre` is 2 pi / length.
// Down to 5 cm as measured on the North Sea for short ways of water (JONSWAP: Hasselmann and others, 1973); shorter ones get what is missing of the sum that Cox and
// Munk have read from the glitter of the sea (1954).
double wave_steepness(const LakeWind& wind, double per_metre);
double all_steepness(const LakeWind& wind);         // of all lengths together, by Cox and Munk
// book-end: spectrum

// One wave of a map at the start, and how fast it turns.
struct WaveStart {
    glm::vec4 height;                   // of the wave that runs along (x, z), and conjugated that of the one against it: real, imaginary each
};
struct WaveSpectrum {
    std::vector<WaveStart> start;       // kWaveMaps * kWaveCells * kWaveCells, x fastest. x: along the wind, z: across
    std::vector<float> turns;           // radians per second, a whole number of turns in kWavesRepeat
    float rest = 0;                     // variance of slopes of waves too short for the maps, in each direction
};
WaveSpectrum wave_spectrum(const LakeWind& wind, uint32_t seed = 1);
// The maps at a moment, on the processor: slopes along the wind and across, in the same order. For tests, and for what floats.
std::vector<glm::vec2> wave_slopes(const WaveSpectrum& spectrum, double clock);
glm::vec2 blows_to(const LakeWind& wind);           // x, z; length 1

struct WindWaves {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline rows = VK_NULL_HANDLE, columns = VK_NULL_HANDLE, levels = VK_NULL_HANDLE, last_levels = VK_NULL_HANDLE;
    GpuBuffer start, turns, between, slopes;    // slopes: the maps as numbers, for whoever has no samplers
    GpuImage maps[kWaveMaps];                   // xy: slopes, zw: their squares
    VkImageView views[kWaveMaps][kWaveLevels] = {};
    float rest = 0;
    double shown = -1;                          // the moment they show
};
bool wind_waves_create(Gpu& gpu, const LakeWind& wind, WindWaves& out);
void wind_waves_destroy(Gpu& gpu, WindWaves& waves);
// Leaves the maps ready to be read by compute shaders. Does nothing if they show this moment already.
void wind_waves_draw(WindWaves& waves, VkCommandBuffer cmd, GpuTimers* timers, double clock);
