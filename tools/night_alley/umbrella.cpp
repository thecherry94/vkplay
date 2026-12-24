// An open umbrella: in the lane they hang above the street, and people carry them.
#include "alley.h"

#include <cmath>
#include <format>

namespace alley {

using glm::mat4, glm::vec2, glm::vec3;

namespace {

constexpr float kCanopy = 0.52f, kCanopyHigh = 0.25f, kBend = 1.12f;   // radius, depth, how far it curves (radians)

vec3 canopy_point(float angle, float t)   // t: 0 the tip, 1 the end of a rib
{
    return {kCanopy * std::sin(t * kBend) / std::sin(kBend) * std::sin(angle), -kCanopyHigh * (1 - std::cos(t * kBend)) / (1 - std::cos(kBend)), kCanopy * std::sin(t * kBend) / std::sin(kBend) * std::cos(angle)};
}

}   // namespace

// Eight ribs hold the cloth; between them it is stretched flat, and its edge
// curves inwards. Without a cloth: what the mender starts with.
int umbrella_mesh(const char* cloth, const char* trim, float longer)
{
    constexpr int ribs = 8, across = 6, along = 9;
    Parts parts;
    MeshData inner, rim;
    for (int k = 0; k < ribs; ++k) {
        const float a0 = static_cast<float>(k) * 2 * kPi / ribs, a1 = static_cast<float>(k + 1) * 2 * kPi / ribs;
        const auto patch = [&](float t0, float t1, int rows) {
            return sheet(across, rows, [=](float u, float v) {
                const float t = t0 + (t1 - t0) * (1 - v), hang = 4 * u * (1 - u);
                const float reach = t * (1 - 0.075f * hang * t * t);
                const vec3 p = glm::mix(canopy_point(a0, reach), canopy_point(a1, reach), u);
                return p + vec3(0, -0.010f * hang * std::sin(t * kPi), 0);
            }, [=](float u, float v) { const float t = t0 + (t1 - t0) * (1 - v); const vec3 p = glm::mix(canopy_point(a0, t), canopy_point(a1, t), u); return vec2(p.x, p.z) / 0.25f; });
        };
        append(inner, patch(0.02f, 0.86f, along));
        append(rim, patch(0.86f, 1.0f, 2));
    }
    if (cloth) put(parts, cloth, inner, mat4(1), 14), put(parts, trim, rim, mat4(1), 14);
    for (int k = 0; k < ribs; ++k) {
        const float a = static_cast<float>(k) * 2 * kPi / ribs;
        std::vector<vec3> rib;
        for (int i = 0; i <= 6; ++i) rib.push_back(canopy_point(a, 0.03f + 0.985f * static_cast<float>(i) / 6) + vec3(0, -0.006f, 0));
        put(parts, "steel", tube(rib, [](float) { return 0.0022f; }, 4, false));
        put(parts, "steel", rod(vec3(0.010f * std::sin(a), -0.33f, 0.010f * std::cos(a)), canopy_point(a, 0.52f) + vec3(0, -0.009f, 0), 0.0020f, 4));
    }
    put(parts, "steel", rod({0, 0.061f, 0}, {0, -0.76f - longer, 0}, 0.0048f, 7));
    put(parts, "steel", rod({0, -0.35f, 0}, {0, -0.31f, 0}, 0.0115f, 8));
    put(parts, "steel", turned({{0, -0.012f, true}, {0.016f, -0.012f, true}, {0.015f, 0.004f}, {0.008f, 0.020f, true}, {0, 0.020f}}, 10, 2, 1, 0.2f));
    put(parts, "wood light", pipe({{0, -0.70f, 0}, {0, -0.80f, 0}, {0.012f, -0.848f, 0}, {0.045f, -0.866f, 0}, {0.078f, -0.848f, 0}, {0.088f, -0.80f, 0}}, 0.0105f, 8, 3), at(0, -longer, 0));
    return file.mesh(std::format("umbrella, {}", cloth ? cloth : "bare ribs"), parts);
}

}   // namespace alley
