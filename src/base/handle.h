// A name for something that somebody else keeps, and may give away at any time.
#pragma once

#include <cstdint>

// Whoever has one can ask for its thing. turn: how often the place has been given out; an old handle finds nobody.
struct Handle {
    uint32_t number = 0, turn = 0;          // turn 0: nothing
    explicit operator bool() const { return turn != 0; }
    bool operator==(const Handle&) const = default;
};
