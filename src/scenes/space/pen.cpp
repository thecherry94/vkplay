#include "scenes/space/pen.h"

#include "scenes/space/hud.h"

#include <algorithm>
#include <cmath>
#include <format>

ImU32 faded(ImU32 colour, float share)
{
    const auto alpha = static_cast<ImU32>(static_cast<float>(colour >> IM_COL32_A_SHIFT) * std::clamp(share, 0.0f, 1.0f));
    return (colour & ~IM_COL32_A_MASK) | alpha << IM_COL32_A_SHIFT;
}

std::string how_far(double metres)
{
    if (metres < 1e3) return std::format("{:.0f} m", metres);
    if (metres < 1e4) return std::format("{:.1f} km", metres / 1e3);
    if (metres < 1e6) return std::format("{:.0f} km", metres / 1e3);
    if (metres < 1e9) return std::format("{:.0f} thousand km", metres / 1e6);
    return std::format("{:.1f} million km", metres / 1e9);
}
std::string how_fast(double speed)
{
    constexpr double kLight = 299792458;
    if (speed < 1e4) return std::format("{:.0f} m/s", speed);
    if (speed < 0.1 * kLight) return std::format("{:.0f} km/s", speed / 1e3);
    return std::format("{:.1f} times light", speed / kLight);
}
std::string capitals(std::string words)
{
    std::ranges::transform(words, words.begin(), [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c; });
    return words;
}

void Pen::corners(glm::vec2 m, float r, ImU32 c, float thick)
{
    const float l = std::min(r * 0.45f, unit(0.052f));
    for (const glm::vec2 s : {glm::vec2(-1, -1), glm::vec2(1, -1), glm::vec2(1, 1), glm::vec2(-1, 1)}) {
        line(m + s * r, m + s * r - glm::vec2(s.x * l, 0), c, thick);
        line(m + s * r, m + s * r - glm::vec2(0, s.y * l), c, thick);
    }
}
