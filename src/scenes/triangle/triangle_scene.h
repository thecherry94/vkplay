#pragma once

#include "base/scene.h"

#include <memory>

// Step 0: one coloured triangle on a dark background.
std::unique_ptr<Scene> make_triangle_scene();
