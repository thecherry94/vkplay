// Tests the material module (shaders/pbr.slang) by running it on the GPU, or
// with --cpu translated to C++, and comparing with formulas written
// independently here, in double precision.
#include "base/tests/probe.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <random>
#include <utility>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979323846;
int g_failures = 0;

glm::vec3 direction(double cos_theta, double phi)
{
    const double s = std::sqrt(std::max(0.0, 1.0 - cos_theta * cos_theta));
    return {s * std::cos(phi), s * std::sin(phi), cos_theta};
}

// The part of the light that a rough, fully reflecting surface loses when only
// one reflection is counted: 1 minus the integral of D V 4 (n.l) over all l,
// by the visible normals of Heitz 2018 (his section 3), whose weight is G2 / G1.
// Slow, and independent of the fitted polynomial in pbr.slang.
double lost_share(double nv, double roughness)
{
    const double a = roughness * roughness, a2 = a * a;
    const glm::dvec3 v = {std::sqrt(1 - nv * nv), 0, nv};
    const glm::dvec3 vh = glm::normalize(glm::dvec3(a * v.x, 0, v.z));
    const glm::dvec3 t1 = vh.x > 0 ? glm::dvec3(0, 1, 0) : glm::dvec3(1, 0, 0), t2 = glm::cross(vh, t1);
    constexpr int kSteps = 256;
    double sum = 0;
    for (int i = 0; i < kSteps; ++i) {
        for (int j = 0; j < kSteps; ++j) {
            const double r = std::sqrt((i + 0.5) / kSteps), phi = 2 * kPi * (j + 0.5) / kSteps, s = 0.5 * (1 + vh.z);
            const double p1 = r * std::cos(phi);
            const double p2 = (1 - s) * std::sqrt(1 - p1 * p1) + s * r * std::sin(phi);
            const glm::dvec3 nh = p1 * t1 + p2 * t2 + std::sqrt(std::max(0.0, 1 - p1 * p1 - p2 * p2)) * vh;
            const glm::dvec3 h = glm::normalize(glm::dvec3(a * nh.x, a * nh.y, std::max(0.0, nh.z)));
            const double nl = 2 * glm::dot(v, h) * h.z - v.z;
            if (nl <= 0) continue;
            const double rv = std::sqrt(a2 + (1 - a2) * nv * nv), rl = std::sqrt(a2 + (1 - a2) * nl * nl);
            sum += nl * (nv + rv) / (nl * rv + nv * rl);   // G2 / G1
        }
    }
    return 1 - sum / (kSteps * kSteps);
}

std::pair<long, long> pair_of(double cosine, double roughness)
{
    return {std::lround(cosine * 1e5), std::lround(roughness * 1e5)};
}

// The same, kept: the integral is needed for few pairs, but many times.
double lost_share_kept(double nv, double roughness)
{
    static std::map<std::pair<long, long>, double> kept;
    const std::pair<long, long> key = pair_of(nv, roughness);
    const auto [at, is_new] = kept.try_emplace(key, 0.0);
    if (is_new) at->second = lost_share(std::min(static_cast<double>(key.first) * 1e-5, 1.0), roughness);
    return at->second;
}

double strength_of(double roughness)
{
    const double x = std::clamp((roughness - 0.15) / 0.2, 0.0, 1.0);
    return x * x * (3 - 2 * x);
}

// What the shader takes for lost_share, a polynomial fitted to it, and the
// mean of that over all directions, by roughness: from fit_of_the_lost_light,
// which compares them with the integral.
std::map<std::pair<long, long>, double> g_fitted;
std::map<long, double> g_fitted_mean;

// Light returned after several reflections (Kulla and Conty 2017), with the
// shader's own lost shares, which have been judged by then. What is `allowed`
// is for the mean: the shader has a second polynomial for that.
glm::dvec3 reference_multiple(glm::dvec3 f0, double nv, double nl, double roughness, double& allowed)
{
    allowed = 0;
    const double strength = strength_of(roughness);
    if (strength <= 0) return glm::dvec3(0);
    const double lost_v = g_fitted.at(pair_of(nv, roughness)), lost_l = g_fitted.at(pair_of(nl, roughness));
    const double mean = g_fitted_mean.at(std::lround(roughness * 1e5));
    const glm::dvec3 f = (20.0 * f0 + 1.0) / 21.0;
    const glm::dvec3 result = f * f * (1 - mean) / (1.0 - f * mean) * (strength * lost_v * lost_l / (kPi * mean));
    allowed = 0.02 * std::max({result.x, result.y, result.z});
    return result;
}

// The specular part as in the glTF 2.0 specification, appendix B; the diffuse
// part derived by hand: (1 - (1 - cos)^5) for each crossing, normalised by
// 1 / (1 - 2 / 42) = 21 / 20.
glm::dvec3 reference(const Query& q, double& allowed)
{
    allowed = 0;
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
    return base * ((1 - metallic) * diffuse) + f * d * vis + reference_multiple(f0, nv, nl, roughness, allowed);
}

// The renderer's stand-in for the integral of the lost light, against that
// integral. No reference picture can judge it: the reference tracer uses the
// same numbers, so that both mean the same material (reference/material.h).
void fit_of_the_lost_light(Gpu* gpu)
{
    constexpr int kAngles = 40;          // evenly spread, for the mean; then those that `evaluate` is asked about
    std::vector<double> cosines;
    for (int i = 0; i < kAngles; ++i) cosines.push_back((i + 0.5) / kAngles);
    cosines.insert(cosines.end(), {0.05, 0.4, 0.8, 0.999, 1.0});
    std::vector<Query> queries;
    for (float roughness : {0.3f, 0.35f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f, 0.9f, 1.0f}) {
        for (double cosine : cosines) queries.push_back({{direction(cosine, 0), roughness}, {0, 0, 1, 1}, glm::vec4(1)});
    }
    std::vector<glm::vec4> results;
    const uint32_t n = static_cast<uint32_t>(queries.size());
    if (!probe_run(gpu, PROBE(furnace), queries, n, 1, n, results)) {
        std::printf("FAIL cannot run the probe\n");
        ++g_failures;
        return;
    }
    std::printf("light lost between facets: fit minus integral, lowest and highest over all angles\n");
    for (size_t first = 0; first < queries.size(); first += cosines.size()) {
        const double roughness = queries[first].v_roughness.w;
        double low = 1, high = -1, mean = 0;
        for (size_t i = 0; i < cosines.size(); ++i) {
            const double fitted = results[first + i].z / strength_of(roughness), error = fitted - lost_share_kept(cosines[i], roughness);
            g_fitted[pair_of(cosines[i], roughness)] = fitted;
            if (i < kAngles) mean += 2 * cosines[i] * fitted / kAngles;
            low = std::min(low, error);
            high = std::max(high, error);
        }
        g_fitted_mean[std::lround(roughness * 1e5)] = mean;
        std::printf("  roughness %.2f: %+.4f %+.4f\n", roughness, low, high);
        // Never too much, or surfaces would give more light than they get; and
        // no more than pbr.slang admits too little.
        if (!(low > -0.0095 && high < 0.0002)) {
            std::printf("FAIL the fit is not as good as pbr.slang says\n");
            ++g_failures;
        }
    }
}

void matches_reference_and_is_reciprocal(Gpu* gpu)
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
    if (!probe_run(gpu, PROBE(evaluate), queries, (n + 63) / 64, n, n, results)) {
        std::printf("FAIL cannot run the probe\n");
        ++g_failures;
        return;
    }
    double worst = 0, worst_swap = 0;
    for (size_t i = 0; i < queries.size(); ++i) {
        double allowed = 0;
        const glm::dvec3 want = reference(queries[i], allowed), got = glm::vec3(results[i]);
        for (int c = 0; c < 3; ++c) {
            const double error = std::max(std::abs(got[c] - want[c]) - allowed, 0.0) / std::max(want[c], 1e-3);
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

void never_returns_more_light_than_it_receives(Gpu* gpu)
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
    if (!probe_run(gpu, PROBE(furnace), queries, static_cast<uint32_t>(queries.size()), 256, queries.size(), results)) {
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
        // A white metal must return what it receives, and never more: with only
        // one reflection counted, roughness 1 seen straight on gave 0.307.
        const bool metal = queries[i].l_metallic.w > 0, rough = queries[i].v_roughness.w >= 0.5f;
        if (!(total <= (metal ? 1.0005f : 1.005f)) || !(total > (metal ? (rough ? 0.985f : 0.88f) : 0.4f))) {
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

// seen_normal: what a bump mirrors to rises a little from its triangle (by
// h (1 - h) / 4, with h the height of the viewer); bumps that do so already
// stay as they are; and it never jumps: two normals that differ by rounding
// must not become different ones.
void bumps_are_turned_evenly(Gpu* gpu)
{
    std::mt19937 random(5);
    std::normal_distribution<float> any;
    const auto some = [&] { return glm::vec3(any(random), any(random), any(random)); };
    constexpr float kStep = 1e-4f;
    std::vector<Query> queries;     // in pairs: a normal, and one beside it
    for (int i = 0; i < 30000; ++i) {
        const glm::vec3 plane = glm::normalize(some());
        glm::vec3 v = glm::normalize(some());
        if (glm::dot(plane, v) < 0) v = -v;
        glm::vec3 n = some();
        if (i % 3 == 1) n = -plane + some() * std::pow(10.0f, -float(i % 7));    // into the triangle
        if (i % 3 == 2) n -= plane * (glm::dot(plane, n) + 1e-4f * any(random)); // along it
        n = glm::normalize(n);
        queries.push_back({{v, 0}, {plane, 0}, {}, {n, 0}});
        queries.push_back({{v, 0}, {plane, 0}, {}, {glm::normalize(n + kStep * glm::normalize(some())), 0}});
    }
    std::vector<glm::vec4> results;
    const auto count = static_cast<uint32_t>(queries.size());
    if (!probe_run(gpu, PROBE(bent), queries, (count + 63) / 64, count, count, results)) {
        std::printf("FAIL cannot run the probe\n");
        ++g_failures;
        return;
    }
    // A cosine near 1 is rounded by 6e-8, which moves its angle by up to 2.4e-4
    // and what is mirrored by twice as much.
    constexpr double kRounding = 5e-4;
    const auto least = [](double viewer) { return viewer * (1 - viewer) / 4; };
    int turned = 0, too_low = 0, touched = 0;
    double widest = 0;
    for (size_t i = 0; i < queries.size(); ++i) {
        const glm::dvec3 v = glm::vec3(queries[i].v_roughness), plane = glm::vec3(queries[i].l_metallic), n = glm::vec3(queries[i].n), m = glm::vec3(results[i]);
        const double viewer = glm::dot(plane, v);
        const auto height = [&](glm::dvec3 of) { return 2 * glm::dot(of, v) * glm::dot(plane, of) - viewer; };
        const bool fine = glm::dot(plane, n) > 0 && height(n) >= least(viewer);
        turned += !fine;
        if (!(std::abs(glm::length(m) - 1) < 1e-4 && glm::dot(plane, m) > 0 && height(m) > least(viewer) - kRounding)) ++too_low;
        if (fine && height(n) > least(viewer) + kRounding && !(glm::length(m - n) < 1e-5)) ++touched;
        // Seen so flat that the viewer hardly has a side, any rule turns quickly.
        if (i % 2 == 0 && viewer > 0.1) {
            const double apart = glm::length(glm::dvec3(glm::vec3(results[i + 1])) - m);
            widest = std::max(widest, std::isfinite(apart) ? apart / kStep : 1e9);
        }
    }
    std::printf("bumps: %d of %u normals turned, %d still too low, %d turned for nothing; a step in the normal becomes at most %.1f steps\n",
                turned, count, too_low, touched, widest);
    if (turned < 10000 || too_low > 0 || touched > 0 || widest > 30) {
        std::printf("FAIL seen_normal\n");
        ++g_failures;
    }
}

// Steep bumps that are seen nearly from above stay as they were painted, to
// whichever side they lean: light on them does not depend on where one stands.
// First the panels of assets/models/test_scene.gltf as check_model.cpp sees
// them, one of them a mirrored copy, whose quarters lean by 37 degrees.
void steep_bumps_seen_from_above_stay(Gpu* gpu)
{
    std::vector<Query> queries;
    const glm::vec3 camera = {0, 1.5f, 7}, towards = {0, 0, 1};
    for (float x : {-1.8f, 1.8f}) {
        const std::pair<glm::vec2, glm::vec2> quarters[4] = {{{-0.25f, 0.25f}, {0.6f, 0}}, {{0.25f, 0.25f}, {-0.6f, 0}},
                                                             {{x < 0 ? -0.25f : 0.25f, -0.25f}, {0, 0.6f}}, {{x < 0 ? 0.25f : -0.25f, -0.25f}, {0, -0.6f}}};
        for (const auto& [at, lean] : quarters) {
            queries.push_back({{glm::normalize(camera - glm::vec3(x + at.x, 2 + at.y, 0)), 0}, {towards, 0}, {}, {lean, 0.8f, 0}});
        }
    }
    std::mt19937 random(6);
    std::uniform_real_distribution<double> unit;
    for (int i = 0; i < 2000; ++i) {    // up to 40 degrees steep, seen from up to 9 beside
        const glm::vec3 v = direction(std::cos(glm::radians(9.0) * unit(random)), 2 * kPi * unit(random));
        queries.push_back({{v, 0}, {towards, 0}, {}, {direction(std::cos(glm::radians(40.0) * unit(random)), 2 * kPi * unit(random)), 0}});
    }
    std::vector<glm::vec4> results;
    const auto count = static_cast<uint32_t>(queries.size());
    if (!probe_run(gpu, PROBE(bent), queries, (count + 63) / 64, count, count, results)) {
        std::printf("FAIL cannot run the probe\n");
        ++g_failures;
        return;
    }
    double most = 0;
    for (size_t i = 0; i < queries.size(); ++i) most = std::max(most, double(glm::length(glm::vec3(results[i]) - glm::vec3(queries[i].n))));
    std::printf("steep bumps seen from above: moved by at most %.2g\n", most);
    if (!(most < 1e-5)) {
        std::printf("FAIL steep bumps seen from above are flattened\n");
        ++g_failures;
    }
}

}   // namespace

int main(int argc, char** argv)
{
    return probe_main(argc, argv, g_failures, "all material tests passed", [](Gpu* gpu) {
        fit_of_the_lost_light(gpu);   // first: the others use what it finds
        matches_reference_and_is_reciprocal(gpu);
        never_returns_more_light_than_it_receives(gpu);
        bumps_are_turned_evenly(gpu);
        steep_bumps_seen_from_above_stay(gpu);
    });
}
