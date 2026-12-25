// Painting pictures for the programs that generate our scenes: height fields,
// and files with colour, relief, or occlusion, roughness and metalness.
#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <utility>
#include <vector>

inline float saturate(float x) { return std::clamp(x, 0.0f, 1.0f); }
inline float ramp(float lo, float hi, float x)
{
    const float t = saturate((x - lo) / (hi - lo));
    return t * t * (3 - 2 * t);
}
inline float to_linear(float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); }
inline float to_srgb(float c) { return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f; }
inline uint8_t byte(float c) { return static_cast<uint8_t>(saturate(c) * 255.0f + 0.5f); }

// A picture of one number per pixel that repeats in both directions.
struct Field {
    int w, h;
    std::vector<float> v;
    Field(int width, int height, const std::function<float(float, float)>& f);   // f(u, v), 0 .. 1, at pixel centres
    Field(int width, int height, std::vector<float> values) : w(width), h(height), v(std::move(values)) {}
    float at(int x, int y) const { return v[static_cast<size_t>((y % h + h) % h) * w + (x % w + w) % w]; }
};

// The folder for all files that follow; forgets earlier failures.
void paint_into(const std::filesystem::path& folder);
bool paint_ok();   // false once a file could not be read or written

// .png or .jpg by its name. Above quality 90 the colours keep their full resolution.
void save(const char* name, int w, int h, const std::vector<uint8_t>& rgba, int quality = 90);
// color(x, y) in linear light.
void save_color(const char* name, int w, int h, const std::function<glm::vec3(int, int)>& color, int quality = 90);
// Occlusion in red, roughness in green, metalness in blue.
void save_orm(const char* name, int w, int h, const std::function<glm::vec3(int, int)>& orm);
// Heights and the size of a pixel in the same unit.
void save_normal(const char* name, const Field& height, float pixel, int quality = 90);

// How far a point lies below its surroundings, 0 .. 1 for `depth`.
float hollow(const Field& f, int x, int y, int reach, float depth);

// A downloaded picture, its colours moved to where the scene needs them and
// its size reduced by a stronger compression.
void grade(const std::filesystem::path& from, const char* to, const std::function<glm::vec3(glm::vec3)>& change);
// Contrast around a middle value, then a tint; stays between 0.02 and 0.58
// (the compression may overshoot).
std::function<glm::vec3(glm::vec3)> levels(float middle, float to, float contrast, glm::vec3 tint, float keep_color);
