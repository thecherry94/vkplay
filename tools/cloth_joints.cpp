#include "cloth_joints.h"

#include "base/share_work.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <numeric>
#include <thread>

using glm::dmat3, glm::dvec3, glm::mat4, glm::vec3;

namespace {

uint32_t cores() { return std::clamp(std::thread::hardware_concurrency(), 2u, 32u) - 1; }

mat4 as_place(const dmat3& turn, dvec3 shift)
{
    mat4 m = mat4(glm::mat3(turn));
    m[3] = glm::vec4(vec3(shift), 1);
    return m;
}

// The rotation nearest to a matrix, by turning towards it (Müller and others 2016): a cross product
// for each axis says in which direction and how far. Needs no eigenvalues, and never gives a mirror image.
dmat3 nearest_turn(const dmat3& a, glm::dquat q)
{
    for (int i = 0; i < 60; ++i) {
        const dmat3 r = glm::mat3_cast(q);
        const dvec3 way = glm::cross(r[0], a[0]) + glm::cross(r[1], a[1]) + glm::cross(r[2], a[2]);
        const dvec3 turn = way / (std::abs(glm::dot(r[0], a[0]) + glm::dot(r[1], a[1]) + glm::dot(r[2], a[2])) + 1e-12);
        const double angle = glm::length(turn);
        if (angle < 1e-10) break;
        q = glm::normalize(glm::angleAxis(angle, turn / angle) * q);
    }
    return glm::mat3_cast(q);
}

// The stiff move that brings `from` closest to `to`, each point with its weight (Kabsch 1976).
struct Pull {
    double weight = 0;
    dvec3 from = dvec3(0), to = dvec3(0);
    dmat3 both = dmat3(0);
    void add(double w, dvec3 a, dvec3 b) { weight += w, from += w * a, to += w * b, both += glm::outerProduct(w * b, a); }
    mat4 best(const mat4& start, bool turns) const
    {
        if (weight < 1e-9) return start;
        const dvec3 a = from / weight, b = to / weight;
        const dmat3 turn = turns ? nearest_turn(both - glm::outerProduct(weight * b, a), glm::dquat(glm::quat_cast(glm::mat3(start)))) : dmat3(1);
        return as_place(turn, b - turn * a);
    }
};

// book-begin: best-weights
// The weights, at least 0 and together 1, with which the joints' places for one point come closest to where it
// should be. `apart[a][b]`: the products of how far the places of candidates a and b are off, summed over all moments.
constexpr int kTried = 8;                 // if nobody says which
using Products = std::array<std::array<double, kMostTried>, kMostTried>;
std::array<double, kMostTried> best_weights(const Products& apart, int count)
{
    std::array<bool, kMostTried> in{};
    std::fill_n(in.begin(), count, true);
    std::array<double, kMostTried> w{};
    double trace = 0;
    for (int a = 0; a < count; ++a) trace += apart[static_cast<size_t>(a)][static_cast<size_t>(a)];
    for (int left = count; left > 0; --left) {
        // Lagrange: solve apart * w = 1 among those that are in, then scale the sum to 1.
        std::array<std::array<double, kMostTried + 1>, kMostTried> m{};
        std::array<size_t, kMostTried> who{};
        size_t n = 0;
        for (size_t a = 0; a < static_cast<size_t>(count); ++a) if (in[a]) who[n++] = a;
        for (size_t i = 0; i < n; ++i) {
            for (size_t j = 0; j < n; ++j) m[i][j] = apart[who[i]][who[j]];
            m[i][i] += 1e-6 * trace + 1e-14, m[i][n] = 1;
        }
        for (size_t i = 0; i < n; ++i) {       // Gauss; the matrix is symmetric and positive, so no pivots are needed
            for (size_t j = i + 1; j < n; ++j) {
                const double f = m[j][i] / m[i][i];
                for (size_t k = i; k <= n; ++k) m[j][k] -= f * m[i][k];
            }
        }
        double sum = 0;
        w = {};
        for (size_t i = n; i-- > 0;) {
            double x = m[i][n];
            for (size_t k = i + 1; k < n; ++k) x -= m[i][k] * w[who[k]];
            w[who[i]] = x / m[i][i], sum += w[who[i]];
        }
        size_t least = who[0];
        for (size_t i = 0; i < n; ++i) {
            w[who[i]] /= sum;
            if (w[who[i]] < w[least]) least = who[i];
        }
        if (n <= 4 && w[least] >= 0) break;
        in[least] = false;                      // the one that helps least goes, and the others share again
    }
    return w;
}
// book-end: best-weights

Hold hold_of(vec3 rest, const std::vector<std::vector<mat4>>& joints, const std::function<vec3(size_t)>& wanted, const std::vector<int>& from)
{
    const size_t moments = joints.size(), count = joints[0].size();
    // Unless somebody knows better, the joints that come closest alone are tried together.
    std::vector<int> order = from;
    std::vector<double> off(count, 0);
    for (size_t k = 0; from.empty() && k < moments; k += std::max<size_t>(moments / 48, 1)) {
        for (size_t j = 0; j < count; ++j) {
            const vec3 d = vec3(joints[k][j] * glm::vec4(rest, 1)) - wanted(k);
            off[j] += glm::dot(d, d);
        }
    }
    const int tried = from.empty() ? std::min<int>(kTried, static_cast<int>(count)) : std::min<int>(kMostTried, static_cast<int>(from.size()));
    if (from.empty()) {
        order.resize(count);
        std::iota(order.begin(), order.end(), 0);
        std::partial_sort(order.begin(), order.begin() + tried, order.end(), [&](int a, int b) { return off[static_cast<size_t>(a)] < off[static_cast<size_t>(b)]; });
    }
    Products apart{};
    for (size_t k = 0; k < moments; ++k) {
        std::array<vec3, kMostTried> d;
        for (size_t a = 0; a < static_cast<size_t>(tried); ++a) d[a] = vec3(joints[k][static_cast<size_t>(order[a])] * glm::vec4(rest, 1)) - wanted(k);
        for (size_t a = 0; a < static_cast<size_t>(tried); ++a) for (size_t b = 0; b <= a; ++b) apart[a][b] += glm::dot(d[a], d[b]);
    }
    for (size_t a = 0; a < static_cast<size_t>(tried); ++a) for (size_t b = 0; b < a; ++b) apart[b][a] = apart[a][b];
    const std::array<double, kMostTried> w = best_weights(apart, tried);
    Hold hold;
    hold.weights = glm::vec4(0);
    float sum = 0;
    int k = 0;
    for (size_t a = 0; a < static_cast<size_t>(tried); ++a) {
        if (w[a] <= 1e-4 || k == 4) continue;
        hold.joints[k] = order[a], hold.weights[k] = static_cast<float>(w[a]), sum += hold.weights[k], ++k;
    }
    hold.weights /= sum;
    return hold;
}

}   // namespace

vec3 held(const Hold& hold, const std::vector<mat4>& joints, vec3 rest)
{
    vec3 sum(0);
    for (int k = 0; k < 4; ++k) {
        if (hold.weights[k] > 0) sum += hold.weights[k] * vec3(joints[static_cast<size_t>(hold.joints[k])] * glm::vec4(rest, 1));
    }
    return sum;
}

std::vector<Hold> hold_to(const std::vector<vec3>& rest, const Moments& moments, const std::vector<std::vector<mat4>>& joints, const std::vector<std::vector<int>>& from)
{
    static const std::vector<int> kAny;
    std::vector<Hold> holds(rest.size());
    share_work(static_cast<uint32_t>(rest.size()), cores(), [&](uint32_t i) { holds[i] = hold_of(rest[i], joints, [&](size_t k) { return moments[k][i]; }, from.empty() ? kAny : from[i]); });
    return holds;
}

// book-begin: fit-joints
JointFit fit_joints(const std::vector<vec3>& rest, const Moments& moments, int count, int rounds, uint32_t mistake)
{
    JointFit fit;
    const size_t points = rest.size();
    // A first guess: pieces of points that lie close together. Each next piece starts at the point farthest from all
    // others, then points and middles take turns (k-means).
    std::vector<vec3> middle{rest[0]};
    std::vector<float> reach(points, 1e9f);
    while (middle.size() < static_cast<size_t>(count)) {
        for (size_t i = 0; i < points; ++i) reach[i] = std::min(reach[i], glm::distance(rest[i], middle.back()));
        middle.push_back(rest[static_cast<size_t>(std::max_element(reach.begin(), reach.end()) - reach.begin())]);
    }
    std::vector<int> piece(points);
    for (int round = 0; round < 12; ++round) {
        std::vector<glm::vec4> sum(middle.size(), glm::vec4(0));
        for (size_t i = 0; i < points; ++i) {
            piece[i] = static_cast<int>(std::min_element(middle.begin(), middle.end(), [&](vec3 a, vec3 b) { return glm::distance(a, rest[i]) < glm::distance(b, rest[i]); }) - middle.begin());
            sum[static_cast<size_t>(piece[i])] += glm::vec4(rest[i], 1);
        }
        for (size_t j = 0; j < middle.size(); ++j) if (sum[j].w > 0) middle[j] = vec3(sum[j]) / sum[j].w;
    }
    fit.joints.assign(moments.size(), std::vector<mat4>(middle.size(), mat4(1)));
    share_work(static_cast<uint32_t>(moments.size()), cores(), [&](uint32_t k) {
        std::vector<Pull> pull(middle.size());
        for (size_t i = 0; i < points; ++i) pull[static_cast<size_t>(piece[i])].add(1, rest[i], moments[k][i]);
        for (size_t j = 0; j < middle.size(); ++j) fit.joints[k][j] = pull[j].best(mat4(1), mistake != 324);
    });
    // Now weights and joints take turns: each is easy while the other stays.
    for (int round = 0; round < rounds; ++round) {
        fit.holds = hold_to(rest, moments, fit.joints);
        if (round + 1 == rounds) break;
        std::vector<std::vector<std::pair<uint32_t, float>>> hangs(middle.size());
        for (uint32_t i = 0; i < points; ++i) {
            for (int k = 0; k < 4; ++k) if (fit.holds[i].weights[k] > 0) hangs[static_cast<size_t>(fit.holds[i].joints[k])].push_back({i, fit.holds[i].weights[k]});
        }
        share_work(static_cast<uint32_t>(moments.size()), cores(), [&](uint32_t k) {
            std::vector<mat4>& joints = fit.joints[k];
            std::vector<vec3> now(points);
            for (size_t i = 0; i < points; ++i) now[i] = held(fit.holds[i], joints, rest[i]);
            for (size_t j = 0; j < joints.size(); ++j) {
                // What this joint would have to do so that all are right, if the others do as before.
                Pull pull;
                for (const auto& [i, w] : hangs[j]) {
                    const vec3 mine = vec3(joints[j] * glm::vec4(rest[i], 1));
                    pull.add(static_cast<double>(w) * w, rest[i], dvec3(mine) + dvec3(moments[k][i] - now[i]) / static_cast<double>(w));
                }
                const mat4 before = joints[j];
                joints[j] = pull.best(before, mistake != 324);
                for (const auto& [i, w] : hangs[j]) now[i] += w * vec3((joints[j] - before) * glm::vec4(rest[i], 1));
            }
        });
    }
    double square = 0;
    for (size_t k = 0; k < moments.size(); ++k) {
        for (size_t i = 0; i < points; ++i) {
            const float d = glm::distance(held(fit.holds[i], fit.joints[k], rest[i]), moments[k][i]);
            square += d * d, fit.worst = std::max(fit.worst, d);
        }
    }
    fit.off = static_cast<float>(std::sqrt(square / static_cast<double>(points * moments.size())));
    return fit;
}
// book-end: fit-joints
