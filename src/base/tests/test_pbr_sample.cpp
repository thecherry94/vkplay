// Tests choosing directions by the material (shaders/pbr_sample.slang) and
// the random numbers it is given (shaders/random.slang), on the GPU, or with
// --cpu translated to C++.
//
// What must hold: directions fall where brdf_pdf says, in every cell of the
// hemisphere; the pdf adds up to at most 1; weight = brdf * cosine / pdf, so
// that the mean weight is the integral of brdf * cosine; no input gives a
// weight that is not a plain number.
#include "base/tests/probe.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979323846;
int g_failures = 0;

void fail(const char* what)
{
    if (g_failures++ < 20) std::printf("FAIL %s\n", what);
}

glm::vec3 direction(double cos_theta, double phi)
{
    const double s = std::sqrt(std::max(0.0, 1.0 - cos_theta * cos_theta));
    return {s * std::cos(phi), s * std::sin(phi), cos_theta};
}

// Surfaces whose highlights are wide enough for the grid of cells.
std::vector<Query> broad_queries()
{
    std::vector<Query> queries;
    for (float roughness : {0.35f, 0.6f, 1.0f}) {
        for (float metallic : {0.0f, 0.5f, 1.0f}) {
            for (double cv : {0.1, 0.5, 0.95}) {
                queries.push_back({{direction(cv, 0.7), roughness}, {0, 0, 1, metallic}, {0.9f, 0.4f, 0.1f, 1}});
            }
        }
    }
    return queries;
}

constexpr uint32_t kSamples = 16384, kCells = 128;

// book-begin: histogram
void directions_fall_where_the_pdf_says(Gpu* gpu)
{
    const std::vector<Query> queries = broad_queries();
    const uint32_t n = static_cast<uint32_t>(queries.size()), total = n * kSamples;
    std::vector<glm::vec4> samples, cells;
    if (!probe_run(gpu, PROBE(sample_many), queries, (total + 63) / 64, kSamples, size_t{2} * total, samples) ||
        !probe_run(gpu, PROBE(add_up_cells), queries, n * kCells / 16, 24, size_t{n} * kCells, cells)) {
        return fail("cannot run the probe");
    }
    double worst_chi = 0, most = 0, worst_weight = 0, most_apart = 0;
    for (uint32_t q = 0; q < n; ++q) {
        std::vector<double> count(kCells, 0.0);
        double lost = 0;
        glm::dvec3 sum(0), sum2(0);
        for (uint32_t i = 0; i < kSamples; ++i) {
            const glm::vec4 d = samples[2 * (size_t{q} * kSamples + i)], w = samples[2 * (size_t{q} * kSamples + i) + 1];
            const glm::dvec3 weight = glm::vec3(w);
            sum += weight;
            sum2 += weight * weight;
            if (!(d.w > 0)) {
                ++lost;
                continue;
            }
            // Not equal to the last bit: the compiler puts the function into
            // two places and may order the arithmetic differently in each.
            const double apart = std::abs(double(d.w) - w.w) / std::max(d.w, w.w);
            most_apart = std::max(most_apart, apart);
            if (!(apart < 1e-3)) fail("brdf_sample and brdf_pdf disagree about the same direction");
            if (std::abs(glm::length(glm::dvec3(d)) - 1) > 1e-5) fail("a direction is not a unit vector");
            double phi = std::atan2(d.y, d.x);
            if (phi < 0) phi += 2 * kPi;
            const int row = std::clamp(static_cast<int>(d.z * 8), 0, 7), column = std::clamp(static_cast<int>(phi * 8 / kPi), 0, 15);
            ++count[static_cast<size_t>(row) * 16 + static_cast<size_t>(column)];
        }
        // Chi squared: how far the counts are from the expected ones, in
        // units of the scatter that chance allows. About 1 per cell.
        double chi = 0, expected_sum = 0, other_expected = kSamples, other_count = kSamples;
        glm::dvec3 integral(0);
        int used = 0;
        for (uint32_t c = 0; c < kCells; ++c) {
            const glm::vec4 cell = cells[size_t{q} * kCells + c];
            integral += glm::dvec3(cell);
            expected_sum += cell.w;
            const double expected = cell.w * kSamples;
            if (expected < 10) continue;
            chi += (count[c] - expected) * (count[c] - expected) / expected;
            other_expected -= expected;
            other_count -= count[c];
            ++used;
        }
        // Thinly filled cells and lost directions together.
        if (other_expected >= 10) {
            chi += (other_count - other_expected) * (other_count - other_expected) / other_expected;
            ++used;
        }
        const double sigmas = (chi - used) / std::sqrt(2.0 * used);
        worst_chi = std::max(worst_chi, sigmas);
        most = std::max(most, expected_sum);
        if (sigmas > 5) {
            std::printf("  query %u: chi squared %.0f for %d cells, %.0f lost\n", q, chi, used, lost);
            fail("directions do not follow the pdf");
        }
        if (expected_sum > 1.002) fail("the pdf adds up to more than 1");
        for (int c = 0; c < 3; ++c) {
            const double mean = sum[c] / kSamples, error = std::sqrt(std::max(sum2[c] / kSamples - mean * mean, 0.0) / kSamples);
            const double off = std::abs(mean - integral[c]) / (error + 5e-4);
            worst_weight = std::max(worst_weight, off);
            if (off > 5) {
                std::printf("  query %u: mean weight %.4f, integral %.4f, standard error %.4f\n", q, mean, integral[c], error);
                fail("the mean weight is not the integral of brdf * cosine");
            }
        }
    }
    std::printf("one direction, asked twice: probabilities at most %.2g apart\n", most_apart);
    std::printf("%u surfaces: counts at most %.1f standard deviations off, pdf adds up to at most %.4f, mean weights at most %.1f "
                "standard errors off\n", n, worst_chi, most, worst_weight);
}
// book-end: histogram

// The furnace of test_pbr.cpp once more, by random directions. Includes
// smooth surfaces, for which the grid of cells is too coarse.
void furnace_by_sampling(Gpu* gpu)
{
    std::vector<Query> queries;
    for (float metallic : {0.0f, 1.0f}) {
        for (float roughness : {0.0f, 0.1f, 0.25f, 0.5f, 1.0f}) {
            for (double cv : {0.1, 0.6, 1.0}) {
                queries.push_back({{direction(cv, 0), roughness}, {0, 0, 1, metallic}, glm::vec4(1)});
            }
        }
    }
    const uint32_t n = static_cast<uint32_t>(queries.size()), total = n * kSamples;
    std::vector<glm::vec4> samples, integrals;
    if (!probe_run(gpu, PROBE(sample_many), queries, (total + 63) / 64, kSamples, size_t{2} * total, samples) ||
        !probe_run(gpu, PROBE(furnace), queries, n, 256, n, integrals)) {
        return fail("cannot run the probe");
    }
    double worst = 0, largest = 0;
    for (uint32_t q = 0; q < n; ++q) {
        double sum = 0, sum2 = 0;
        for (uint32_t i = 0; i < kSamples; ++i) {
            const double w = samples[2 * (size_t{q} * kSamples + i) + 1].x;
            sum += w;
            sum2 += w * w;
            largest = std::max(largest, w);
        }
        const double mean = sum / kSamples, error = std::sqrt(std::max(sum2 / kSamples - mean * mean, 0.0) / kSamples);
        const double want = integrals[q].x + integrals[q].y, off = std::abs(mean - want) / (error + 5e-4);
        worst = std::max(worst, off);
        if (off > 5) {
            std::printf("  roughness %.2f metallic %.0f cosine %.1f: %.4f by sampling, %.4f by integration, standard error %.4f\n",
                        queries[q].v_roughness.w, queries[q].l_metallic.w, queries[q].v_roughness.z, mean, want, error);
            fail("furnace by sampling differs from furnace by integration");
        }
    }
    std::printf("furnace by sampling: at most %.1f standard errors off, largest single weight %.2f\n", worst, largest);
}

void weights_are_always_finite(Gpu* gpu)
{
    const float last = 1.0f - 1.0f / 16777216.0f;   // the largest random number
    std::vector<Query> queries;
    for (const glm::vec3 color : {glm::vec3(0), glm::vec3(1), glm::vec3(0, 0, 1)}) {
        for (float metallic : {0.0f, 0.5f, 1.0f}) {
            for (float roughness : {0.0f, 0.045f, 0.151f, 0.2f, 0.5f, 1.0f}) {
                for (double cv : {-0.5, 0.0, 1e-7, 2e-6, 1e-4, 0.01, 0.5, 1.0}) {
                    for (float x : {0.0f, 1e-7f, 0.25f, 0.5f, 0.9999f, last}) {
                        for (float y : {0.0f, 1e-7f, 0.5f, 0.9999f, last}) {
                            for (float z : {0.0f, 0.5f, last}) {
                                queries.push_back({{direction(cv, 0), roughness}, {0, 0, 1, metallic}, {color, 1}, {0, 0, 1, 0}, {x, y, z, 0}});
                                // And with normals along the axes that the
                                // tangents are built around.
                                Query turned = queries.back();
                                turned.n = {0, 0, -1, 0};
                                turned.v_roughness.z = -turned.v_roughness.z;
                                queries.push_back(turned);
                            }
                        }
                    }
                }
            }
        }
    }
    const uint32_t n = static_cast<uint32_t>(queries.size());
    std::vector<glm::vec4> results;
    if (!probe_run(gpu, PROBE(sample_given), queries, (n + 63) / 64, n, size_t{2} * n, results)) return fail("cannot run the probe");
    double largest = 0;
    uint32_t ended = 0;
    for (uint32_t i = 0; i < n; ++i) {
        const glm::vec4 d = results[2 * size_t{i}], w = results[2 * size_t{i} + 1];
        for (int c = 0; c < 4; ++c) {
            if (!std::isfinite(d[c]) || !std::isfinite(w[c]) || w[c] < 0) {
                std::printf("  roughness %g metallic %g cosine %g u %g %g %g: pdf %g weight %g %g %g\n", queries[i].v_roughness.w,
                            queries[i].l_metallic.w, queries[i].v_roughness.z, queries[i].u.x, queries[i].u.y, queries[i].u.z, d.w,
                            w.x, w.y, w.z);
                fail("not a plain number");
                break;
            }
        }
        if (d.w > 0) largest = std::max({largest, double(w.x), double(w.y), double(w.z)});
        else ++ended;
        if (queries[i].v_roughness.z * queries[i].n.z <= 0 && d.w != 0) fail("a direction for a viewer below the surface");
    }
    std::printf("%u extreme inputs: largest weight %.2f, %u without a direction\n", n, largest, ended);
    if (largest > 100) fail("a weight that would show as a bright dot");
}

// Counts of 65536 values in 256 boxes; chi squared has mean 255 and standard
// deviation 22.6.
void expect_even(const std::vector<double>& values, const char* what, double& worst)
{
    std::vector<double> count(256, 0.0);
    for (double v : values) ++count[static_cast<size_t>(std::clamp(static_cast<int>(v * 256), 0, 255))];
    double chi = 0;
    const double expected = static_cast<double>(values.size()) / 256;
    for (double c : count) chi += (c - expected) * (c - expected) / expected;
    const double sigmas = std::abs(chi - 255) / 22.6;
    worst = std::max(worst, sigmas);
    if (sigmas > 5) {
        std::printf("  %s: chi squared %.0f, expected 255\n", what, chi);
        fail("random numbers are not even");
    }
}

void random_numbers_are_even(Gpu* gpu)
{
    const std::vector<Query> none(1);
    std::vector<glm::vec4> now, next;
    if (!probe_run(gpu, PROBE(numbers), none, 1024, 0, 65536, now) || !probe_run(gpu, PROBE(numbers), none, 1024, 1, 65536, next)) {
        return fail("cannot run the probe");
    }
    double worst = 0;
    std::vector<double> values(65536);
    const auto check = [&](const char* what, auto value) {
        for (size_t i = 0; i < values.size(); ++i) values[i] = value(i);
        expect_even(values, what, worst);
    };
    // Two numbers that do not depend on each other fill a 16x16 grid evenly.
    const auto pair = [](float a, float b) { return (std::floor(a * 16.0) * 16 + std::floor(b * 16.0) + 0.5) / 256; };
    for (int d = 0; d < 4; ++d) {
        check("one number", [&](size_t i) { return now[i][d]; });
        check("its lower bits", [&](size_t i) { return std::fmod(now[i][d] * 256.0, 1.0); });
        check("the same number, next sample", [&](size_t i) { return pair(now[i][d], next[i][d]); });
        check("the same number, next pixel", [&](size_t i) { return pair(now[i][d], now[(i + 1) % 65536][d]); });
        check("the same number, next row", [&](size_t i) { return pair(now[i][d], now[(i + 256) % 65536][d]); });
        for (int e = d + 1; e < 4; ++e) check("two numbers of a stream", [&](size_t i) { return pair(now[i][d], now[i][e]); });
    }
    for (const glm::vec4& v : now) {
        for (int d = 0; d < 4; ++d) {
            if (!(v[d] >= 0 && v[d] < 1)) fail("a random number outside [0, 1)");
        }
    }
    std::printf("random numbers: at most %.1f standard deviations from even\n", worst);
}

}   // namespace

int main(int argc, char** argv)
{
    return probe_main(argc, argv, g_failures, "all sampling tests passed", [](Gpu* gpu) {
        random_numbers_are_even(gpu);
        directions_fall_where_the_pdf_says(gpu);
        furnace_by_sampling(gpu);
        weights_are_always_finite(gpu);
    });
}
