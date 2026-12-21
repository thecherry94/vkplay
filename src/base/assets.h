// Finding the assets folder (textures, later models) and files inside it.
#pragma once

#include <filesystem>
#include <string>

// Decides which folder assets are loaded from:
//   1. `option` (--assets), if given. It must be an existing directory;
//      otherwise this logs the reason and returns false.
//   2. "assets" beside the executable (an installed or copied build).
//   3. The source tree's "assets" (so a fresh build runs as is).
// If neither 2 nor 3 exists, `out` stays empty and the call still succeeds:
// only a scene that actually loads something fails then.
bool assets_resolve(const std::string& option, std::filesystem::path& out);

// Full path of one asset, e.g. "textures/uv_grid.png". Logs the missing file
// and the folder searched, and returns false, if it is not there.
bool asset_path(const std::filesystem::path& assets, const char* relative, std::filesystem::path& out);
