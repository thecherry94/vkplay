#pragma once

#include "base/scene.h"

#include <memory>

// Step 2: a glTF file, physically based materials, one sun and a computed sky.
std::unique_ptr<Scene> make_model_scene();
