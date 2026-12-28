// The numbers of the game as they are committed, for tests.
#pragma once

#include "game/sim/tuning.h"

#include <cstdio>
#include <cstdlib>

inline Tuning committed_tuning()
{
    Tuning tuning;
    const std::string wrong = tuning_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "game" / "tuning.txt", tuning);
    if (!wrong.empty()) std::printf("FAIL tuning.txt: %s\n", wrong.c_str()), std::exit(1);
    return tuning;
}
