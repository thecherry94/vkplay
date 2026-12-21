#pragma once

#include "options.h"

// Runs the program for the given options and returns the process exit code:
// 0 ok, 1 runtime failure, 3 validation errors were reported.
int app_run(const Options& options);
