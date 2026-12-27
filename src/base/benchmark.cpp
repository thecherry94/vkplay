#include "base/benchmark.h"

#include "base/log.h"
#include "base/platform.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <fstream>

// book-begin: summarize
Summary summarize(std::vector<double> samples)
{
    if (samples.empty()) return {};
    const size_t max_at = static_cast<size_t>(std::max_element(samples.begin(), samples.end()) - samples.begin());
    std::sort(samples.begin(), samples.end());
    const size_t n = samples.size();
    const auto no_larger = [&](size_t of_100) { return samples[(of_100 * n + 99) / 100 - 1]; };
    return {
        .median = (samples[(n - 1) / 2] + samples[n / 2]) * 0.5,
        .p95 = no_larger(95),
        .p99 = no_larger(99),
        .min = samples.front(),
        .max = samples.back(),
        .max_at = max_at,
        .count = n,
    };
}
// book-end: summarize

void benchmark_add(Benchmark& benchmark, std::span<const PassTime> times)
{
    if (benchmark.frames_seen++ < Benchmark::kWarmupFrames) return;
    for (const PassTime& time : times) {
        auto it = std::find_if(benchmark.passes.begin(), benchmark.passes.end(),
                               [&](const Benchmark::Pass& pass) { return pass.name == time.name; });
        if (it == benchmark.passes.end()) it = benchmark.passes.insert(it, {time.name, {}});
        it->samples.push_back(time.ms);
    }
}

std::string benchmark_settings(const Options& options)
{
    std::string settings;
    const auto add = [&](const std::string& name, const std::string& value) { settings += (settings.empty() ? "" : " ") + name + "=" + value; };
    const auto file_name = [](const std::string& file) { return path_text(path_from_text(file).filename()); };   // folders differ between machines
    if (!options.path.empty()) add("path", options.path);
    if (!options.flight.empty()) add("flight", file_name(options.flight));
    if (!options.environment.empty()) add("environment", file_name(options.environment));
    for (const Setting& s : options.settings) add(s.name, std::format("{}{}", s.value, s.frame > 0 ? std::format("@{}", s.frame) : ""));
    return settings;
}

static std::string json_string(const std::string& text)
{
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        out += static_cast<unsigned char>(c) < 0x20 ? ' ' : c;
    }
    return out + '"';
}

// Frame by frame, for whoever asks what the dear ones have in common.
static std::string json_numbers(std::span<const double> numbers)
{
    std::string out = "[";
    for (const double n : numbers) out += std::format("{}{:.3f}", out.size() > 1 ? ", " : "", n);
    return out + "]";
}

bool benchmark_report(const Benchmark& benchmark, const BenchmarkInfo& info, const std::filesystem::path& file)
{
    if (benchmark.passes.empty()) {
        log_error("the benchmark collected no times");
        return false;
    }
    std::string passes;
    for (const Benchmark::Pass& pass : benchmark.passes) {
        const Summary s = summarize(pass.samples);
        log_info("  {:<12} median {:8.3f} ms   p95 {:8.3f} ms   p99 {:8.3f} ms   min {:8.3f}   max {:8.3f} in frame {}", pass.name, s.median, s.p95, s.p99,
                 s.min, s.max, s.max_at);
        passes += std::format("{}    {{ \"name\": {}, \"median_ms\": {:.6f}, \"p95_ms\": {:.6f}, \"p99_ms\": {:.6f}, \"min_ms\": {:.6f}, "
                              "\"max_ms\": {:.6f}, \"max_at\": {}, \"each_ms\": {} }}",
                              passes.empty() ? "" : ",\n", json_string(pass.name), s.median, s.p95, s.p99, s.min, s.max, s.max_at, json_numbers(pass.samples));
    }
    log_info("  whole program: {:.3f} ms per frame, {:.3f} of it on the processor", info.wall_ms_per_frame, info.processor_ms_per_frame);

    // A program that takes more and more, or that lets go, is found by these two.
    const Summary memory = summarize(benchmark.memory);
    const Summary clock = summarize(benchmark.clock);
    log_info("  by the clock median {:8.3f} ms   p95 {:8.3f} ms   p99 {:8.3f} ms   max {:8.3f} after frame {}", clock.median, clock.p95, clock.p99, clock.max, clock.max_at);
    const double last = benchmark.memory.empty() ? 0.0 : benchmark.memory.back();
    log_info("  memory of the card: {:.0f} MiB in the last frame, at most {:.0f}", last, memory.max);

    std::ofstream out(file, std::ios::binary);
    out << std::format("{{\n  \"gpu\": {},\n  \"build\": {},\n  \"scene\": {},\n  \"model\": {},\n  \"settings\": {},\n  \"camera\": {},\n  \"width\": {},\n  \"height\": {},\n"
                       "  \"frames\": {},\n  \"wall_ms_per_frame\": {:.6f},\n  \"processor_ms_per_frame\": {:.6f},\n  \"clock_median_ms\": {:.6f},\n  \"clock_p95_ms\": {:.6f},\n  \"clock_p99_ms\": {:.6f},\n  \"clock_max_ms\": {:.6f},\n  \"clock_max_at\": {},\n  \"clock_each_ms\": {},\n  \"memory_mib\": {:.1f},\n  \"most_memory_mib\": {:.1f},\n  \"passes\": [\n{}\n  ]\n}}\n",
                       json_string(info.gpu), json_string(info.build), json_string(info.scene),
                       json_string(info.model), json_string(info.settings), json_string(info.camera), info.width,
                       info.height, benchmark.passes.front().samples.size(), info.wall_ms_per_frame, info.processor_ms_per_frame, clock.median, clock.p95, clock.p99, clock.max, clock.max_at, json_numbers(benchmark.clock), last, memory.max, passes);
    out.close();
    if (!out) {
        log_error("cannot write '{}'", file.string());
        return false;
    }
    log_info("wrote {}", file.string());
    return true;
}
