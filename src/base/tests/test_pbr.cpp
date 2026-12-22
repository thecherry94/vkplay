// Tests the material module (shaders/pbr.slang) by running it on the GPU and
// comparing with formulas written independently here, in double precision.
#include "base/buffer.h"
#include "base/compute.h"
#include "base/gpu.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979323846;
int g_failures = 0;

struct Query {
    glm::vec4 v_roughness, l_metallic, base_color;
    glm::vec4 n = {0, 0, 1, 0};
};
struct Push {
    VkDeviceAddress queries, results;
    uint32_t count;
};

glm::vec3 direction(double cos_theta, double phi)
{
    const double s = std::sqrt(std::max(0.0, 1.0 - cos_theta * cos_theta));
    return {s * std::cos(phi), s * std::sin(phi), cos_theta};
}

// The specular part as in the glTF 2.0 specification, appendix B; the diffuse
// part derived by hand: (1 - (1 - cos)^5) for each crossing, normalised by
// 1 / (1 - 2 / 42) = 21 / 20.
glm::dvec3 reference(const Query& q)
{
    const glm::dvec3 v = q.v_roughness, l = q.l_metallic, base = q.base_color;
    const double metallic = q.l_metallic.w, roughness = std::max(0.045, double(q.v_roughness.w));
    const double a2 = std::pow(roughness, 4);
    const glm::dvec3 h = glm::normalize(v + l), n = q.n;
    const double nl = glm::dot(n, l), nv = glm::dot(n, v), nh = glm::dot(n, h), vh = glm::dot(v, h);
    if (nl <= 0 || nv <= 0) return glm::dvec3(0);
    const double d = a2 / (kPi * std::pow(nh * nh * (a2 - 1) + 1, 2));
    const double vis = 0.5 / (nl * std::sqrt(nv * nv * (1 - a2) + a2) + nv * std::sqrt(nl * nl * (1 - a2) + a2));
    const glm::dvec3 f0 = glm::mix(glm::dvec3(0.04), base, metallic);
    const glm::dvec3 f = f0 + (1.0 - f0) * std::pow(1 - vh, 5);
    const double diffuse = 21 / (20 * kPi) * (1 - 0.04) * (1 - std::pow(1 - nl, 5)) * (1 - std::pow(1 - nv, 5));
    return base * ((1 - metallic) * diffuse) + f * d * vis;
}

bool run(Gpu& gpu, const char* entry, const std::vector<Query>& queries, uint32_t groups, uint32_t count,
         std::vector<glm::vec4>& results)
{
    const VkBufferUsageFlags usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
    const VkDeviceSize bytes = queries.size() * sizeof(glm::vec4);
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Push)};
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    GpuBuffer in, out;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    results.resize(queries.size());
    const bool ok =
        buffer_create_with_data(gpu, usage, queries.data(), queries.size() * sizeof(Query), in) &&
        buffer_create(gpu, bytes, usage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, out) &&
        vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &layout) == VK_SUCCESS &&
        compute_pipeline_create(gpu, "test_pbr_probe.spv", entry, layout, pipeline) &&
        gpu_run_commands(gpu,
                         [&](VkCommandBuffer cmd) {
                             const Push push = {buffer_address(gpu, in), buffer_address(gpu, out), count};
                             vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
                             vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
                             vkCmdDispatch(cmd, groups, 1, 1);
                         }) &&
        buffer_read(gpu, out, results.data(), bytes);
    vkDestroyPipeline(gpu.device, pipeline, nullptr);
    vkDestroyPipelineLayout(gpu.device, layout, nullptr);
    buffer_destroy(gpu, in);
    buffer_destroy(gpu, out);
    return ok;
}

void matches_reference_and_is_reciprocal(Gpu& gpu)
{
    std::vector<Query> queries;
    const glm::vec4 color = {0.9f, 0.5f, 0.1f, 1.0f};
    for (float roughness : {0.0f, 0.1f, 0.3f, 0.6f, 1.0f}) {
        for (float metallic : {0.0f, 0.5f, 1.0f}) {
            for (double cv : {0.05, 0.4, 0.8, 1.0}) {
                for (double cl : {0.05, 0.4, 0.8, 0.999}) {
                    for (double phi : {0.0, 1.5, kPi - 0.01, kPi}) {
                        const glm::vec3 v = direction(cv, 0), l = direction(cl, phi);
                        queries.push_back({{v, roughness}, {l, metallic}, color});
                        queries.push_back({{l, roughness}, {v, metallic}, color});   // swapped
                    }
                }
            }
        }
    }
    queries.push_back({{direction(0.5, 0), 0.5f}, {direction(-0.3, 1), 0.0f}, color});   // light below the surface
    queries.push_back({{direction(-0.3, 0), 0.5f}, {direction(0.5, 1), 0.0f}, color});
    // Everything once more on a surface facing some other way: code that
    // uses the z axis where it means the normal is found out.
    const size_t upright = queries.size();
    const glm::dmat3 turn(glm::dvec3(0.36, 0.48, -0.8), glm::dvec3(-0.8, 0.6, 0.0), glm::dvec3(0.48, 0.64, 0.6));
    for (size_t i = 0; i < upright; ++i) {
        Query q = queries[i];
        const auto turned = [&](glm::vec4 x) { return glm::vec4(glm::vec3(glm::normalize(turn * glm::dvec3(x))), x.w); };
        q.v_roughness = turned(q.v_roughness);
        q.l_metallic = turned(q.l_metallic);
        q.n = turned(q.n);
        queries.push_back(q);
    }
    std::vector<glm::vec4> results;
    const uint32_t n = static_cast<uint32_t>(queries.size());
    if (!run(gpu, "evaluate", queries, (n + 63) / 64, n, results)) {
        std::printf("FAIL cannot run the probe\n");
        ++g_failures;
        return;
    }
    double worst = 0, worst_swap = 0;
    for (size_t i = 0; i < queries.size(); ++i) {
        const glm::dvec3 want = reference(queries[i]), got = glm::vec3(results[i]);
        for (int c = 0; c < 3; ++c) {
            const double error = std::abs(got[c] - want[c]) / std::max(want[c], 1e-3);
            if (!(error <= 1e-3)) {
                if (g_failures++ < 10) {
                    std::printf("FAIL query %zu channel %d (roughness %.2f metallic %.1f): got %g, want %g\n", i, c,
                                queries[i].v_roughness.w, queries[i].l_metallic.w, got[c], want[c]);
                }
            }
            worst = std::max(worst, error);
            const glm::dvec3 other = glm::vec3(results[i ^ 1]);
            if (i % upright + 2 < upright) {
                worst_swap = std::max(worst_swap, std::abs(got[c] - other[c]) / std::max(got[c], 1e-3));
            }
        }
    }
    std::printf("%u queries: largest relative error %.2g, largest change when light and viewer swap %.2g\n", n, worst,
                worst_swap);
    if (worst_swap > 1e-3) {
        std::printf("FAIL not reciprocal\n");
        ++g_failures;
    }
}

void never_returns_more_light_than_it_receives(Gpu& gpu)
{
    std::vector<Query> queries;
    for (float metallic : {0.0f, 1.0f}) {
        for (float roughness : {0.1f, 0.25f, 0.5f, 0.75f, 1.0f}) {
            for (double cv : {0.1, 0.3, 0.6, 1.0}) {
                queries.push_back({{direction(cv, 0), roughness}, {0, 0, 1, metallic}, glm::vec4(1)});
            }
        }
    }
    std::vector<glm::vec4> results;
    if (!run(gpu, "furnace", queries, static_cast<uint32_t>(queries.size()), 256, results)) {
        std::printf("FAIL cannot run the furnace\n");
        ++g_failures;
        return;
    }
    std::printf("white surface in uniform light, share sent to the viewer at cosine 0.1 / 0.3 / 0.6 / 1.0\n");
    for (size_t i = 0; i < queries.size(); ++i) {
        const float total = results[i].x + results[i].y;
        if (i % 4 == 0) {
            std::printf("  %-9s roughness %.2f ", queries[i].l_metallic.w > 0 ? "metal" : "non-metal",
                        queries[i].v_roughness.w);
        }
        std::printf(" %.3f%s", total, i % 4 == 3 ? "\n" : "");
        // The largest value measured is 1.0012 (roughness 0.25, cosine 0.6): a
        // property of the diffuse approximation, not an integration error.
        if (!(total <= 1.005f) || !(total > 0.3f)) {
            std::printf("\nFAIL implausible energy %.4f\n", total);
            ++g_failures;
        }
    }
    // A smooth metal is a mirror: it returns nearly everything.
    if (results[23].y < 0.98f) {
        std::printf("FAIL a smooth white metal seen straight on returns only %.3f\n", results[23].y);
        ++g_failures;
    }
}

}   // namespace

int main()
{
    Gpu gpu;
    if (!gpu_create({.validate = true, .validate_required = true, .present = false}, gpu)) return 1;
    matches_reference_and_is_reciprocal(gpu);
    never_returns_more_light_than_it_receives(gpu);
    gpu_destroy(gpu);
    if (validation_error_count() > 0) ++g_failures;
    if (g_failures == 0) std::printf("all material tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
