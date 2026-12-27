// Collecting frame times and writing them down.
#pragma once

#include "base/gpu_timers.h"
#include "base/options.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

struct Summary {
    double median = 0.0;
    double p95 = 0.0;   // 95 of 100 samples are no larger than this
    double p99 = 0.0;   // and 99 of 100: what happens now and then, such as something that is loaded, shows only here
    double min = 0.0, max = 0.0;
    size_t max_at = 0;  // which sample was the largest: does it happen in the same frame every time?
    size_t count = 0;
};
Summary summarize(std::vector<double> samples);

struct Benchmark {
    static constexpr uint32_t kWarmupFrames = 30;   // rendered first and not counted

    struct Pass {
        std::string name;
        std::vector<double> samples;
    };
    uint32_t frames_seen = 0;
    std::vector<Pass> passes;
    std::vector<double> clock;      // ms from the beginning of one frame to that of the next, on the processor: a frame that waits for something shows here
    std::vector<double> memory;     // MiB of the card that are ours, after each frame; those to warm up included
};

// Adds one finished frame's times; the first kWarmupFrames are dropped.
void benchmark_add(Benchmark& benchmark, std::span<const PassTime> times);

struct BenchmarkInfo {
    std::string gpu, scene, camera;
    std::string model;      // file name, without the folder
    std::string settings;   // see benchmark_settings
    std::string build;      // "release" or "debug", and "+validation"
    uint32_t width = 0, height = 0;
    double wall_ms_per_frame = 0.0;   // elapsed time / frames: CPU and GPU together
    double processor_ms_per_frame = 0.0;   // of that, what the CPU needs to prepare and record a frame, without any waiting
};

// What else on the command line changes the work of a frame: how the camera
// moves, the surroundings, the --set values. Two results are only compared
// if this is the same.
std::string benchmark_settings(const Options& options);

// Logs a table and writes the same as JSON.
bool benchmark_report(const Benchmark& benchmark, const BenchmarkInfo& info, const std::filesystem::path& file);
