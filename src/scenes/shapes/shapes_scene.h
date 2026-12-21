#pragma once

#include "base/scene.h"

#include <memory>

// Step 1: a textured cube and a sphere on a checkered ground, one sun.
std::unique_ptr<Scene> make_shapes_scene();
