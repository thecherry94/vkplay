// Runs shaders/environment.slang on the GPU and compares it with its C++ copy
// (environment_mirror.h), which test_environment.cpp proves right. One
// dispatch per environment, each of at most kMaxQueries short, loop-free
// evaluations.
#include "base/compute.h"
#include "base/environment.h"
#include "base/tests/environment_cases.h"
#include "base/tests/environment_mirror.h"

#include <cstddef>
#include <cstdio>
#include <limits>
#include <random>

namespace {

using glm::vec3;
using glm::vec4;

constexpr double kPi = 3.14159265358979323846;
constexpr uint32_t kMaxQueries = 65536;
int g_failures = 0;

struct Query {
    vec4 u, direction;
};
struct Result {
    vec4 sampled, sampled_light, light_pdf, sky;
};
struct Push {
    VkDeviceAddress queries, results;
    EnvironmentRef environment;
    uint32_t count;
};
static_assert(offsetof(Push, environment) == 16 && offsetof(Push, count) == 80);

void fail(const char* name, const char* what)
{
    if (g_failures++ < 20) std::printf("FAIL %s: %s\n", name, what);
}

bool run(Gpu& gpu, const EnvironmentData& data, const std::vector<Query>& queries, std::vector<Result>& results)
{
    if (queries.empty() || queries.size() > kMaxQueries) return false;
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    const uint32_t count = static_cast<uint32_t>(queries.size());
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Push)};
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    GpuBuffer in, out;
    Environment environment;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    results.resize(queries.size());
    const bool ok =
        environment_upload(gpu, data, environment) &&
        buffer_create_with_data(gpu, usage, queries.data(), queries.size() * sizeof(Query), in) &&
        buffer_create(gpu, results.size() * sizeof(Result), usage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, out) &&
        vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &layout) == VK_SUCCESS &&
        compute_pipeline_create(gpu, "test_environment_probe.spv", "evaluate", layout, pipeline) &&
        gpu_run_commands(gpu,
                         [&](VkCommandBuffer cmd) {
                             const Push push = {buffer_address(gpu, in), buffer_address(gpu, out),
                                                environment_ref(gpu, environment), count};
                             vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
                             vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
                             vkCmdDispatch(cmd, (count + 63) / 64, 1, 1);
                         }) &&
        buffer_read(gpu, out, results.data(), results.size() * sizeof(Result));
    vkDestroyPipeline(gpu.device, pipeline, nullptr);
    vkDestroyPipelineLayout(gpu.device, layout, nullptr);
    buffer_destroy(gpu, in);
    buffer_destroy(gpu, out);
    environment_destroy(gpu, environment);
    return ok;
}

// How far two correct lookups of one direction may be apart. Vulkan allows
// atan2 an error of 4096 units in the last place, 1.2e-4 of the image's
// height; `slack` is that in texels, with a little added.
struct Allowance {
    double light;         // for interpolated light
    bool other_cell;      // the direction lies on a border between cells
};
Allowance allowance(const EnvironmentData& e, vec3 d)
{
    const double slack = 1.5e-4 * e.size.x + 1e-3;
    const double x = (0.5 + std::atan2(double(d.x), -double(d.z)) / (2 * kPi)) * e.size.x;
    const double y = std::atan2(std::hypot(double(d.x), double(d.z)), double(d.y)) / kPi * e.size.y;
    float brightest = 0;
    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            const int column = (int(x) + i + int(e.size.x)) % int(e.size.x);
            const int row = std::clamp(int(y) + j, 0, int(e.size.y) - 1);
            const vec4 t = e.texels[size_t(row) * e.size.x + size_t(column)];
            brightest = std::max({brightest, t.x, t.y, t.z});
        }
    }
    return {2 * slack * brightest + 1e-6, std::abs(x - std::round(x)) < slack || std::abs(y - std::round(y)) < slack};
}

double largest(vec3 a) { return std::max({std::abs(a.x), std::abs(a.y), std::abs(a.z)}); }

void matches_the_copy(Gpu& gpu, const char* name, const EnvironmentData& e)
{
    std::mt19937 random(99);
    const auto next = [&] { return static_cast<float>(random() >> 8) / 16777216.0f; };
    std::vector<Query> queries;
    for (const vec3 d : {vec3(0, 1, 0), vec3(0, -1, 0), vec3(1, 0, 0), vec3(-1, 0, 0), vec3(0, 0, 1), vec3(0, 0, -1)}) {
        for (const float u : {0.0f, 0.5f, 0.99999994f}) queries.push_back({vec4(u, 1 - u, 0, 0), vec4(d, 0)});
    }
    while (queries.size() < kMaxQueries) {
        const float y = 1 - 2 * next(), around = std::sqrt(std::max(0.0f, 1 - y * y)), b = 6.2831853f * next();
        const float u = next();
        queries.push_back({vec4(u, next(), 0, 0), vec4(around * std::cos(b), y, around * std::sin(b), 0)});
    }
    std::vector<Result> results;
    if (!run(gpu, e, queries, results)) return fail(name, "cannot run the probe");

    size_t other_choice = 0, other_cell = 0;
    double worst_direction = 0, worst_light = 0, worst_sky = 0;
    for (size_t i = 0; i < queries.size(); ++i) {
        const Result& r = results[i];
        const mirror::EnvironmentSample want = mirror::environment_sample(e, {queries[i].u.x, queries[i].u.y});
        if (r.sampled.w != want.pdf) {
            ++other_choice;   // the decision was a tie up to rounding; counted below
        } else {
            const double error = largest(vec3(r.sampled) - want.direction);
            worst_direction = std::max(worst_direction, error);
            if (!(error < 1e-3)) fail(name, "environment_sample: another direction");
            if (!(largest(vec3(r.sampled_light) - want.light) <= 2 * allowance(e, want.direction).light)) {
                fail(name, "environment_sample: other light");
            }
        }
        const vec3 d(queries[i].direction);
        const Allowance allowed = allowance(e, d);
        const double error = largest(vec3(r.light_pdf) - mirror::environment_light(e, d));
        worst_light = std::max(worst_light, error);
        if (!(error <= allowed.light)) fail(name, "environment_light: other light");
        if (r.light_pdf.w != mirror::environment_pdf(e, d)) {
            ++other_cell;
            if (!allowed.other_cell) fail(name, "environment_pdf: another value away from any border");
        }
        const double sky = largest(vec3(r.sky) - environment_sky(d));
        worst_sky = std::max(worst_sky, sky);
        if (!(sky < 2e-3)) fail(name, "environment_sky is not sky.slang's sky_light");
    }
    std::printf("  %-10s %zu queries: direction off by at most %.1e, light %.1e, sky %.1e; %zu other choices, %zu neighbouring cells\n",
                name, queries.size(), worst_direction, worst_light, worst_sky, other_choice, other_cell);
    if (other_choice > queries.size() / 1000) fail(name, "too many other choices");
}

// Input no caller should send. Safe to run: every index is clamped as a
// whole number, which the CPU test checks with the same inputs.
void odd_input_is_harmless(Gpu& gpu, const EnvironmentData& e)
{
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    const float odd[] = {0, -0.0f, 1, 1.0000001f, 0.5f, -1, 1e-45f, 1e30f, -1e30f, 3.4e38f, inf, -inf, nan, -nan};
    std::vector<Query> queries;
    for (const float a : odd) {
        for (const float b : odd) {
            for (const float c : odd) queries.push_back({vec4(a, b, 0, 0), vec4(a, b, c, 0)});
        }
    }
    std::vector<Result> results;
    if (!run(gpu, e, queries, results)) return fail("odd input", "cannot run the probe");
    for (const Result& r : results) {
        for (int c = 0; c < 4; ++c) {
            if (!std::isfinite(r.sampled[c]) || !std::isfinite(r.sampled_light[c]) || !std::isfinite(r.light_pdf[c])) {
                return fail("odd input", "a result is not finite");
            }
        }
        if (!(r.sampled.w > 0) || !(r.light_pdf.w >= 0)) return fail("odd input", "an impossible pdf");
        if (!(std::abs(glm::length(vec3(r.sampled)) - 1) < 1e-3f)) return fail("odd input", "not a direction");
    }
    std::printf("  odd input  %zu queries: all results finite\n", queries.size());
}

}   // namespace

// test_environment_gpu [GPU, as for --gpu]
int main(int argc, char** argv)
{
    EnvironmentData sky, noise, texel, black;
    if (!environment_build_sky(sky) || !environment_build("noise", 32, 16, noisy_light(32, 16), noise) ||
        !environment_build("one texel", 64, 32, single_texel(64, 32, 0, 0), texel) ||
        !environment_build("black", 64, 32, std::vector<vec3>(64 * 32, vec3(0)), black)) {
        return 1;
    }
    Gpu gpu;
    if (!gpu_create({.validate = true, .validate_required = true, .present = false, .selector = argc > 1 ? argv[1] : ""}, gpu)) return 1;
    matches_the_copy(gpu, "noise", noise);
    if (g_failures == 0) matches_the_copy(gpu, "sky", sky);
    if (g_failures == 0) matches_the_copy(gpu, "one texel", texel);
    if (g_failures == 0) matches_the_copy(gpu, "black", black);
    if (g_failures == 0) odd_input_is_harmless(gpu, noise);
    gpu_destroy(gpu);
    if (validation_error_count() > 0) ++g_failures;
    if (g_failures == 0) std::printf("all environment GPU tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
