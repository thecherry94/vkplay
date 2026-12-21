#pragma once

#include "base/options.h"
#include "base/scene.h"

// Runs the program with the given scene: creates the GPU context and the
// window, then loops (or renders a screenshot, or runs the self-test, as the
// options say). Returns the process exit code: 0 ok, 1 runtime failure,
// 3 validation errors were reported.
int app_run(const Options& options, Scene& scene);
