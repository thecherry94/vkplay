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
    const std::string& text() const { return text_; }
    double all_ms() const { return ms(begin_, last_); }

private:
    using Clock = std::chrono::steady_clock;
    static double ms(Clock::time_point from, Clock::time_point to) { return std::chrono::duration<double, std::milli>(to - from).count(); }
    Clock::time_point begin_ = Clock::now(), last_ = begin_;
    std::string text_;
};
