// The slow truth about light in clear air, for tests: paths that wander through
// it by chance, scattered as often as they like. No table but the one of the
// sun's light, which test_air checks by itself; no assumption that light which
// was scattered twice comes from everywhere alike.
#pragma once

#include "base/air.h"
#include "base/share_work.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

struct ByChance {
    double mean = 0, error = 0;   // error: one standard deviation of the mean
};

// Light from `direction` at a height of `height` km, for colour channel `c`, per unit of sunlight.
inline ByChance air_by_chance(const AirTables& tables, double height, glm::dvec3 direction, glm::dvec3 to_sun, int c, uint32_t paths, uint32_t most = 60,
                              uint32_t seed = 1)
{
    using glm::dvec3;
    const Air& air = tables.air;
    const double kPi = std::acos(-1.0);
    const uint32_t threads = std::min(work_threads(), 4u), pieces = 64;
    std::vector<double> sums(pieces), squares(pieces);
    share_work(pieces, threads, [&](uint32_t piece) {
        std::mt19937_64 random(piece * 7919ull + seed * 104729ull + static_cast<uint64_t>(c));
        std::uniform_real_distribution<double> even(0.0, 1.0);
        const auto turned = [&](dvec3 axis, double cosine) {
            const double phi = 2 * kPi * even(random), s = std::sqrt(std::max(0.0, 1 - cosine * cosine));
            const dvec3 side = glm::normalize(glm::cross(axis, std::abs(axis.x) > 0.9 ? dvec3(0, 1, 0) : dvec3(1, 0, 0)));
            return glm::normalize(axis * cosine + s * (std::cos(phi) * side + std::sin(phi) * glm::cross(axis, side)));
        };
        for (uint32_t i = piece; i < paths; i += pieces) {
            dvec3 p = {0, kEarth + height, 0}, d = direction;
            double weight = 1, light = 0;
            for (uint32_t order = 0; order < most; ++order) {
                // Where does it meet something? By steps through air that is as thick everywhere as
                // it is at most on this way; what meets nothing real goes on.
                bool ground = false, met = false;
                while (true) {
                    const double r = glm::length(p), mu = glm::dot(p, d) / r;
                    const double inside = r * r * (mu * mu - 1) + kEarth * kEarth;
                    const bool down = mu < 0 && inside >= 0;
                    const double to_top = -r * mu + std::sqrt(std::max(0.0, r * r * (mu * mu - 1) + (kEarth + kAirHeight) * (kEarth + kAirHeight)));
                    const double way = down ? -r * mu - std::sqrt(inside) : to_top;
                    // Thickest at the lowest point of the next stretch.
                    const double stretch = std::min(way, 4 + 0.5 * (r - kEarth));
                    const double lowest = mu < 0 ? std::max(kEarth, std::sqrt(std::max(r * r + stretch * stretch + 2 * r * mu * stretch, r * r * (1 - mu * mu)))) : r;
                    const double most_lost = air_at(air, std::min(lowest, r) - kEarth).lost[c] + air.ozone[c];
                    const double t = -std::log(1 - even(random)) / most_lost;
                    if (t >= stretch) {
                        p += d * stretch;
                        if (stretch >= way) {
                            ground = down;
                            break;
                        }
                        continue;
                    }
                    p += d * t;
                    if (even(random) * most_lost < air_at(air, glm::length(p) - kEarth).lost[c]) {
                        met = true;
                        break;
                    }
                }
                if (!ground && !met) break;
                const double r = glm::length(p), sun = glm::dot(p, to_sun) / r;
                const double shine = air_sunlight(tables, std::max(r - kEarth, 0.0), sun)[c];
                if (ground) {
                    weight *= air.ground[c];
                    light += weight * shine * std::max(sun, 0.0) / kPi;
                    d = turned(p / r, std::sqrt(even(random)));
                    p *= (kEarth + 1e-6) / r;
                } else {
                    const AirPoint here = air_at(air, r - kEarth);
                    const double molecules = here.molecules[c], haze = here.haze[c], cosine = glm::dot(d, to_sun);
                    weight *= (molecules + haze) / here.lost[c];
                    const double share = molecules / (molecules + haze);
                    light += weight * shine * (share * molecule_phase(cosine) + (1 - share) * haze_phase(cosine));
                    double next = 0;
                    if (even(random) < share) {
                        do next = 2 * even(random) - 1;
                        while (2 * even(random) > 1 + next * next);
                    } else {
                        const double which = even(random), g = which < 0.918 ? 0.764 : which < 0.99 ? 0.978 : -0.687, u = even(random);
                        const double k = (1 - g * g) / (1 - g + 2 * g * u);
                        next = std::clamp((1 + g * g - k * k) / (2 * g), -1.0, 1.0);
                    }
                    d = turned(d, next);
                }
                if (weight < 0.1) {
                    if (even(random) * 0.1 >= weight) break;
                    weight = 0.1;
                }
            }
            sums[piece] += light;
            squares[piece] += light * light;
        }
    });
    double sum = 0, square = 0;
    for (uint32_t i = 0; i < pieces; ++i) sum += sums[i], square += squares[i];
    const double mean = sum / paths;
    return {mean, std::sqrt(std::max(0.0, square / paths - mean * mean) / paths)};
}
