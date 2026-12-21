// The list of scenes the program can show. To add one: create its folder,
// add it to src/scenes/CMakeLists.txt, and add an entry in scenes.cpp.
#pragma once

#include "base/scene.h"

#include <memory>
#include <span>
#include <string_view>

struct SceneEntry {
    const char* name;          // what --scene takes
    const char* description;   // one line for --help
    std::unique_ptr<Scene> (*make)();
};

// All scenes; the first one is the default.
std::span<const SceneEntry> scene_list();

// nullptr if there is no scene of that name.
const SceneEntry* scene_find(std::string_view name);
