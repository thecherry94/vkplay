// How far a picture is from a reference, as a viewer sees it: differences of
// stored 8-bit values (sRGB), root mean square. One number for the whole
// picture hides a small bad place, so the worst tile is given as well. Used
// by test_taa.cpp and the model scene's check_taa.cpp.
#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

struct Picture {
    uint32_t width = 0, height = 0;
    std::vector<glm::dvec3> pixels;   // linear light
    glm::dvec3& at(uint32_t x, uint32_t y) { return pixels[size_t{y} * width + x]; }
    const glm::dvec3& at(uint32_t x, uint32_t y) const { return pixels[size_t{y} * width + x]; }
};

inline double stored(double linear)
{
    const double c = std::clamp(linear, 0.0, 1.0);
    return 255 * (c <= 0.0031308 ? c * 12.92 : 1.055 * std::pow(c, 1 / 2.4) - 0.055);
}

struct PictureError {
    double rms = 0;                  // of the whole picture
    std::vector<double> tiles;       // of each tile, row by row
    double worst_tile = 0;
};

inline PictureError picture_error(const Picture& picture, const Picture& reference, uint32_t tile)
{
    const uint32_t columns = (picture.width + tile - 1) / tile, rows = (picture.height + tile - 1) / tile;
    std::vector<double> sums(size_t{columns} * rows), counts(sums.size());
    double sum = 0;
    for (uint32_t y = 0; y < picture.height; ++y) {
        for (uint32_t x = 0; x < picture.width; ++x) {
            const size_t t = size_t{y / tile} * columns + x / tile;
            for (int c = 0; c < 3; ++c) {
                const double d = stored(picture.at(x, y)[c]) - stored(reference.at(x, y)[c]);
                const double square = std::isfinite(d) ? d * d : 1e12;
                sum += square;
                sums[t] += square;
                counts[t] += 1;
            }
        }
    }
    PictureError e;
    e.rms = std::sqrt(sum / (3.0 * picture.width * picture.height));
    for (size_t t = 0; t < sums.size(); ++t) e.tiles.push_back(std::sqrt(sums[t] / counts[t]));
    e.worst_tile = *std::max_element(e.tiles.begin(), e.tiles.end());
    return e;
}

// How much worse than `other` the picture is in the tile where it compares
// worst: a trail behind a moving thing shows here, although the rest of the
// picture is better.
inline double worst_loss(const PictureError& error, const PictureError& other)
{
    double worst = -1e30;
    for (size_t t = 0; t < error.tiles.size(); ++t) worst = std::max(worst, error.tiles[t] - other.tiles[t]);
    return worst;
}

// The space in which the renderer averages (taa_core.slang): averages of
// plain light differ where something very bright has an edge.
inline glm::dvec3 to_average(glm::dvec3 c) { return c / (1 + 0.25 * c.r + 0.5 * c.g + 0.25 * c.b); }
inline glm::dvec3 from_average(glm::dvec3 s) { return s / std::max(1 - 0.25 * s.r - 0.5 * s.g - 0.25 * s.b, 1e-6); }
// And its filter, for a sample this many output pixels away.
inline double sample_weight(double dx, double dy) { return std::exp(-2.29 * (dx * dx + dy * dy)); }
