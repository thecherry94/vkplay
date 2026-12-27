// Lamps by a script (--lamps <file>), for films and tests: it does what a game would do. Pure, without Vulkan.
#pragma once

#include "base/free_lamps.h"

#include <glm/glm.hpp>

#include <filesystem>
#include <map>
#include <string_view>
#include <vector>

// Lines, `#` begins a comment:
//     <number> <seconds> x y z yaw pitch r g b radius [cone edge]     a lamp is there from its first line to its last, and goes straight from one to the next
//     <number> held x y z yaw pitch r g b radius [cone edge]          in the hand of whoever looks: x metres to the right, y up, z back
// Metres and degrees as for a camera (yaw 0 is ahead along -z); r g b as FreeLamp::light.
struct LampScript {
    struct Moment {
        double seconds;
        FreeLamp lamp;                  // `ahead` is worked out from these two when they have been mixed
        float yaw, pitch;
    };
    struct Lamp {
        bool held = false;
        std::vector<Moment> moments;    // in the order of time
    };
    std::map<uint32_t, Lamp> lamps;
    std::map<uint32_t, Handle> there;   // those of the last lamp_script_play
};
constexpr size_t kMostLampMoments = 100'000;
// line: the first that is wrong. `out` then stays as it was.
bool parse_lamp_script(std::string_view text, LampScript& out, uint32_t& line);
// The same from a file. False: there is none, or it is no script; the log says why.
bool read_lamp_script(const std::filesystem::path& file, LampScript& out);
// A torch in the hand of whoever looks: a bright spot in a wide, weak cone. light: as FreeLamp::light.
FreeLamp torch_in_hand(const glm::mat4& view, float light);
constexpr float kTorchLight = 300.0f;       // of the key L: some 4000 candela, as a good torch has them
// How the lamps are at this moment. view: the camera's matrix, for those that are held.
void lamp_script_play(LampScript& script, double seconds, const glm::mat4& view, FreeLamps& lamps);
