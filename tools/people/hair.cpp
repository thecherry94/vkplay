#include "hair.h"

#include "../paint.h"

#include <algorithm>
#include <cmath>

using glm::vec2, glm::vec3;

std::vector<Spot> spots_of(const MeshData& mesh, uint32_t width, uint32_t height)
{
    std::vector<Spot> spots(static_cast<size_t>(width) * height);
    const vec2 size(static_cast<float>(width), static_cast<float>(height));
    for (size_t t = 0; t < mesh.indices.size(); t += 3) {
        const Vertex &a = mesh.vertices[mesh.indices[t]], &b = mesh.vertices[mesh.indices[t + 1]], &c = mesh.vertices[mesh.indices[t + 2]];
        const vec2 p = a.uv * size, u = b.uv * size - p, v = c.uv * size - p;
        const float area = u.x * v.y - u.y * v.x;
        if (std::abs(area) < 1e-6f) continue;
        const vec2 low = glm::max(glm::min(p, glm::min(p + u, p + v)) - 2.0f, vec2(0)), high = glm::min(glm::max(p, glm::max(p + u, p + v)) + 2.0f, size - 1.0f);
        for (int y = static_cast<int>(low.y); y <= static_cast<int>(high.y); ++y) {
            for (int x = static_cast<int>(low.x); x <= static_cast<int>(high.x); ++x) {
                const vec2 d = vec2(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f) - p;
                const float s = (d.x * v.y - d.y * v.x) / area, r = (u.x * d.y - u.y * d.x) / area;
                const float out = std::max({-s, -r, s + r - 1});
                Spot& spot = spots[static_cast<size_t>(y) * width + static_cast<size_t>(x)];
                if (out > 0 && (out > 0.15f || spot.at.y >= 0)) continue;      // a little beyond the edge, so that no seam shows
                spot = {a.position + s * (b.position - a.position) + r * (c.position - a.position), glm::normalize(a.normal + s * (b.normal - a.normal) + r * (c.normal - a.normal))};
            }
        }
    }
    return spots;
}

namespace {

struct Grey {
    int width, height;
    std::vector<float> v;
    float& at(int x, int y) { return v[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)]; }
    float at(int x, int y) const { return v[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)]; }
};

// The mean of all pixels up to `reach` away, along both axes. The edge goes on for ever.
Grey mean(const Grey& f, int reach)
{
    Grey across = f, out = f;
    const float share = 1.0f / static_cast<float>(2 * reach + 1);
    for (const bool down : {false, true}) {
        const Grey& from = down ? across : f;
        Grey& to = down ? out : across;
        const int lines = down ? f.width : f.height, length = down ? f.height : f.width;
        const auto value = [&](int line, int i) { i = std::clamp(i, 0, length - 1); return down ? from.at(line, i) : from.at(i, line); };
        for (int line = 0; line < lines; ++line) {
            double sum = 0;
            for (int i = -reach; i <= reach; ++i) sum += value(line, i);
            for (int i = 0; i < length; ++i) {
                (down ? to.at(line, i) : to.at(i, line)) = static_cast<float>(sum) * share;
                sum += value(line, i + reach + 1) - value(line, i - reach);
            }
        }
    }
    return out;
}

}   // namespace

// book-begin: hair-in
// Two things give hair away. It is darker than the skin of the same face, or it is streaky where no skin is: above the brows and behind the ears,
// and on the chin of a man. A shadow on a neck is dark but smooth, and an ear is streaky but bright.
std::vector<float> hair_in(const PersonPicture& color, const std::vector<Spot>& spots, vec3 eyes, bool woman, uint32_t mistake)
{
    const int width = static_cast<int>(color.width), height = static_cast<int>(color.height);
    Grey light{width, height, std::vector<float>(spots.size())}, square = light, inside = light;
    std::vector<std::pair<float, size_t>> cheeks;                      // the skin of this face, sorted by brightness
    for (size_t i = 0; i < spots.size(); ++i) {
        const auto linear = [&](size_t c) { return to_linear(static_cast<float>(color.rgba[4 * i + c]) / 255); };
        const float brightness = 0.2126f * linear(0) + 0.7152f * linear(1) + 0.0722f * linear(2);
        light.v[i] = std::log(brightness + 0.002f), square.v[i] = light.v[i] * light.v[i], inside.v[i] = spots[i].at.y >= 0;
        const vec3 from = spots[i].at - eyes;
        if (inside.v[i] > 0 && std::abs(std::abs(from.x) - 0.035f) < 0.012f && std::abs(from.y + 0.035f) < 0.012f && from.z < 0) cheeks.push_back({light.v[i], i});
    }
    if (cheeks.empty()) return std::vector<float>(spots.size(), 0.0f);
    std::ranges::sort(cheeks);
    const auto [skin, some_pixel] = cheeks[cheeks.size() / 2];
    // How much neighbouring pixels differ, without those between the pieces.
    const Grey middle = mean(light, 4), squares = mean(square, 4);
    Grey streaks = light;
    for (size_t i = 0; i < spots.size(); ++i) streaks.v[i] = inside.v[i] * std::sqrt(std::max(squares.v[i] - middle.v[i] * middle.v[i], 0.0f));
    const auto around = [&](int reach) {
        Grey sum = mean(mean(streaks, reach), reach);
        const Grey count = mean(mean(inside, reach), reach);
        for (size_t i = 0; i < sum.v.size(); ++i) sum.v[i] /= std::max(count.v[i], 0.05f);
        return sum;
    };
    const Grey close = around(6), wide = around(12), soft = mean(mean(light, 2), 2);

    // Dark skin is grainier in a photograph than light skin.
    const float grain = mistake == kBreakSameGrain ? 0.03f : std::clamp(close.v[some_pixel], 0.03f, 0.13f);
    std::vector<float> hair(spots.size());
    for (size_t i = 0; i < spots.size(); ++i) {
        if (inside.v[i] == 0) continue;
        const vec3 from = spots[i].at - eyes;
        // Lashes and nostrils are dark as well, and lips. A woman has no hair in the middle of her face, and nobody has around the eyes.
        const bool in_front = from.z < 0.02f, by_eye = std::abs(std::abs(from.x) - 0.032f) < 0.020f && std::abs(from.y) < 0.013f;
        if (in_front && (by_eye || (woman && std::abs(from.x) < 0.045f && from.y < 0.013f && from.y > -0.12f))) continue;
        const float dark = ramp(0.7f, 1.2f, skin - soft.v[i]) * (mistake == kBreakShadowsAreHair ? 1.0f : ramp(1.5f * grain, 2.2f * grain, close.v[i]));
        const float above = ramp(0.035f, 0.060f, from.y), behind = ramp(0.06f, 0.10f, from.z) * ramp(-0.12f, -0.05f, from.y), tail = ramp(0.13f, 0.15f, from.z) * ramp(-0.20f, -0.17f, from.y);
        const float chin = woman ? 0.0f : ramp(-0.035f, -0.045f, from.y) * ramp(-0.17f, -0.15f, from.y) * ramp(0.09f, 0.07f, from.z);
        hair[i] = std::max({dark, std::max({above, behind, tail}) * ramp(2 * grain, 3 * grain, wide.v[i]), chin * ramp(0.16f, 0.24f, close.v[i])});
        if (!woman) hair[i] *= ramp(-0.170f, -0.150f, from.y);         // below that a man has a neck, whatever the picture shows
    }
    return hair;
}
// book-end: hair-in
