// How long the parts of something took that is done once, for one line in the log.
#pragma once

#include <chrono>
#include <format>
#include <string>

class Laps {
public:
    // What came since the last call was this.
    void lap(const char* name)
    {
        const auto now = Clock::now();
        text_ += std::format("{}{} {:.0f}", text_.empty() ? "" : ", ", name, ms(last_, now));
        last_ = now;
    }
    // Leaves out what came since: it belongs to somebody else.
    void go_on() { last_ = Clock::now(); }
    const std::string& text() const { return text_; }

private:
    using Clock = std::chrono::steady_clock;
    static double ms(Clock::time_point from, Clock::time_point to) { return std::chrono::duration<double, std::milli>(to - from).count(); }
    Clock::time_point last_ = Clock::now();
    std::string text_;
};
