#include "base/frame_stamps.h"

#include "base/log.h"
#include "base/platform.h"

#include <array>
#include <chrono>
#include <format>
#include <string>

namespace {

struct Part {
    const char* what = "";
    double ms = 0, worked = 0;              // by the clock; and what of that this thread was given of the processor
};
struct Stamps {
    std::array<Part, 48> parts;
    size_t count = 0;
    std::chrono::steady_clock::time_point last;
    double worked = 0;
    uint64_t frame = 0;
    uint32_t told = 0;
    bool begun = false;
};
thread_local Stamps g_stamps;

}   // namespace

void frame_stamp(const char* what)
{
    Stamps& s = g_stamps;
    if (!s.begun) return;
    const auto now = std::chrono::steady_clock::now();
    const double worked = thread_worked_ms();
    if (s.count < s.parts.size()) s.parts[s.count++] = {what, std::chrono::duration<double, std::milli>(now - s.last).count(), worked - s.worked};
    s.last = now, s.worked = worked;
}

void frame_stamps_begin(uint64_t frame)
{
    Stamps& s = g_stamps;
    frame_stamp("the rest");
    double all = 0;
    for (size_t i = 0; i < s.count; ++i) all += s.parts[i].ms;
    if (all > kSlowFrame && s.frame > 2 && s.told < kMostTold) {         // the first ones are always slow
        ++s.told;
        std::string text;
        for (size_t i = 0; i < s.count; ++i) if (s.parts[i].ms >= 1) text += std::format("{}{} {:.1f} ({:.1f} at work)", text.empty() ? "" : ", ", s.parts[i].what, s.parts[i].ms, s.parts[i].worked);
        log_info("frame {} took {:.0f} ms: {}", s.frame, all, text);
    }
    s.count = 0, s.frame = frame, s.begun = true;
    s.last = std::chrono::steady_clock::now(), s.worked = thread_worked_ms();
}
