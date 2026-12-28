#pragma once

#include "base/scene.h"

#include <memory>

// A fight in space: docs/superpowers/specs/2026-12-28-first-fight-design.md. The rules are src/game; this shows them and holds the controls.
std::unique_ptr<Scene> make_space_scene();
std::string space_settings_help();
