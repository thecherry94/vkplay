#include "base/sharpness.h"

#include <algorithm>

namespace {

constexpr float kAlways = 2;                    // ms that do not depend on the size
constexpr uint32_t kLate = 6;                   // times arrive some frames late: the first ones still belong to the size before
constexpr float kBrakes = 1.8f;                 // seconds: a hot card slows itself down for one or so, and then goes on as before
constexpr float kFarTooSlow = 1.3f;             // times the budget: that has to go sooner
constexpr uint32_t kSteps[] = {540, 720, 960, 1080, 1440, 2160};

uint32_t next_up(uint32_t lines, uint32_t most)
{
    for (const uint32_t l : kSteps) if (l > lines) return std::min(l, most);
    return most;
}

}   // namespace

float sharpness_guess(float ms, uint32_t lines, uint32_t other)
{
    const float share = static_cast<float>(other) / static_cast<float>(std::max(lines, 1u));
    return std::min(ms, kAlways) + std::max(ms - kAlways, 0.0f) * share * share;
}

// book-begin: sharpness
uint32_t sharpness_step(Sharpness& s, float ms, float dt, uint32_t most, bool cut)
{
    s.lines = std::min(s.lines, most), s.since += dt;
    if (ms > 0 && ++s.many > kLate) s.times[(s.many - kLate - 1) % s.times.size()] = ms;
    const uint32_t have = std::min(s.many > kLate ? s.many - kLate : 0, static_cast<uint32_t>(s.times.size()));
    if (have < s.times.size() / 2) return s.lines;
    std::array<float, 31> sorted = s.times;
    std::sort(sorted.begin(), sorted.begin() + have);
    const float usual = sorted[have / 2];       // one explosion is no reason

    const uint32_t up = next_up(s.lines, most);
    s.slow = usual > s.budget ? s.slow + dt : 0;
    s.idle = up > s.lines && sharpness_guess(usual, s.lines, up) < 0.85f * s.budget ? s.idle + dt : 0;
    uint32_t wanted = s.lines;
    if (s.slow > (usual > kFarTooSlow * s.budget ? 0.7f : kBrakes)) {
        wanted = std::min(kSteps[0], most);
        for (const uint32_t l : kSteps) if (l < s.lines && sharpness_guess(usual, s.lines, l) < 0.9f * s.budget) wanted = std::max(wanted, l);
    } else if (s.idle > (s.fell ? 20.0f : 5.0f) || (cut && s.idle > 0)) {
        wanted = up;
    }
    if (wanted == s.lines) return s.lines;
    s = {.budget = s.budget, .lines = wanted, .fell = wanted < s.lines};
    return s.lines;
}
// book-end: sharpness
