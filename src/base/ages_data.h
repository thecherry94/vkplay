// What shaders are told about how used things are (shaders/aged.slang). Filled in by base/ages.h.
#pragma once

#include <glm/glm.hpp>

#include <cstdint>

// Must match AgeRef in shaders/aged.slang. Part of the frame's data of everybody who reads surfaces.
struct AgeData {
    uint64_t things = 0;            // AgedThing, one for each instance; 0: nothing here is old
    uint64_t ground = 0;            // heights, see AgedThing
    uint64_t marks = 0;             // AgeMark
    uint64_t cells = 0;             // one number per cell of the grid: from bit 24 how many marks, below the first of them in `members`
    uint64_t members = 0;           // numbers of marks
    float much = 0.0f;              // 0 to 1: of everything (--set age); 0 as well if there are no `things`: shaders ask only for this
    uint32_t mistake = 0;
    glm::vec4 grid = {};            // xyz: corner of the first cell, w: cells per metre. Four numbers must begin at a multiple of 16 bytes, and so must this struct
    glm::uvec4 size = {};           // xyz: cells along each axis; 0: there are no marks
};
static_assert(sizeof(AgeData) == 80);
inline bool ages_show(const AgeData& age) { return age.things != 0 && age.much > 0.0f; }
