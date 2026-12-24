// Air colour by colour, for tests: 45 colours from 365 to 805 nanometres instead of the three
// that base/air.h works with, and what an eye makes of them.
#pragma once

#include "base/air.h"

#include <cmath>
#include <vector>

constexpr uint32_t kWaves = 45;             // 10 nm apart
constexpr double wave_length(uint32_t i) { return 0.365 + 0.010 * i; }   // micrometres

// Sunlight outside the air (ASTM E490 and G173, W/m2/nm) and what one molecule of ozone swallows
// (1e-26 m2, University of Bremen, 233 K), averages over 10 nm, as in Bruneton's
// demo.cc of 2017 (BSD licence).
constexpr double kSunSpectrum[kWaves] = {
    1.11776, 1.14259, 1.01249, 1.14716, 1.72765, 1.73054, 1.6887,  1.61253, 1.91198, 2.03474, 2.02042, 2.02212, 1.93377, 1.95809, 1.91686,
    1.8298,  1.8685,  1.8931,  1.85149, 1.8504,  1.8341,  1.8345,  1.8147,  1.78158, 1.7533,  1.6965,  1.68194, 1.64654, 1.6048,  1.52143,
    1.55622, 1.5113,  1.474,   1.4482,  1.41018, 1.36775, 1.34188, 1.31429, 1.28303, 1.26758, 1.2367,  1.2082,  1.18737, 1.14683, 1.12362};
constexpr double kOzoneSpectrum[kWaves] = {
    0.118,   0.02182, 0.02818, 0.06636, 0.1527,  0.2763,  0.552,   0.8451,  1.582,   2.316,   3.669,   4.924,   7.752,   9.016,   14.8,
    16.02,   21.39,   27.55,   30.91,   35.0,    42.66,   46.72,   43.98,   47.01,   50.19,   43.05,   37.4,    32.15,   26.62,   22.38,
    18.52,   14.73,   12.09,   9.423,   7.455,   6.566,   5.105,   4.15,    4.228,   3.237,   2.451,   2.801,   2.534,   1.624,   1.465};

// How strongly the three receptors of the standard eye (CIE 1931) answer, as sums of
// bells (Wyman, Sloan and Shirley 2013, their formula for XYZ).
inline glm::dvec3 eye_answers(double micrometres)
{
    const double w = 1000 * micrometres;
    const auto bell = [w](double height, double middle, double left, double right) {
        const double t = (w - middle) * (w < middle ? left : right);
        return height * std::exp(-0.5 * t * t);
    };
    return {bell(1.056, 599.8, 0.0264, 0.0323) + bell(0.362, 442.0, 0.0624, 0.0374) + bell(-0.065, 501.1, 0.0490, 0.0382),
            bell(0.821, 568.8, 0.0213, 0.0247) + bell(0.286, 530.9, 0.0613, 0.0322),
            bell(1.217, 437.0, 0.0845, 0.0278) + bell(0.681, 459.0, 0.0385, 0.0725)};
}

inline glm::dvec3 xyz_to_rgb(glm::dvec3 c)
{
    return {3.2406 * c.x - 1.5372 * c.y - 0.4986 * c.z, -0.9689 * c.x + 1.8758 * c.y + 0.0415 * c.z, 0.0557 * c.x - 0.2040 * c.y + 1.0570 * c.z};
}

// Air for three neighbouring colours, i, i + 1 and i + 2.
inline Air air_for_waves(uint32_t i, float haze)
{
    Air air = air_with_haze(haze);
    for (int c = 0; c < 3; ++c) {
        const double w = wave_length(i + static_cast<uint32_t>(c));
        air.molecules[c] = molecules_at(w);
        air.haze_lost[c] = static_cast<double>(haze) / 1.2 * haze_growth(w);
        air.haze_scattered[c] = 0.909 * air.haze_lost[c];
        air.ozone[c] = ozone_layer(1e-26 * kOzoneSpectrum[i + static_cast<uint32_t>(c)]);
        air.ground[c] = 0.12;
    }
    return air;
}
