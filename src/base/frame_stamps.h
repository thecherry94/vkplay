// Where the thread that draws was, when a single frame has taken far too long. The card's own times do not say that: it may have waited for work.
#pragma once

#include <cstdint>

// The parts of a slow frame are told in the log, for the first kMostTold of them. All others cost a look at the clock for each stamp.
constexpr double kSlowFrame = 50;           // milliseconds
constexpr uint32_t kMostTold = 40;

// A new frame begins; the one before it is over. frame: its number.
void frame_stamps_begin(uint64_t frame);
// All that came since the last stamp was this. Only the thread that calls frame_stamps_begin.
void frame_stamp(const char* what);
