#include "base/assets.h"

#include "base/log.h"
#include "base/platform.h"

namespace fs = std::filesystem;

bool assets_resolve(const std::string& option, fs::path& out)
{
    std::error_code ec;
    if (!option.empty()) {
        if (!fs::is_directory(option, ec)) {
            log_error("--assets '{}' is not a directory", option);
            return false;
        }
        out = fs::absolute(option, ec);
        return true;
    }

    const fs::path beside_exe = executable_dir() / "assets";
    if (fs::is_directory(beside_exe, ec)) {
        out = beside_exe;
        return true;
    }
    const fs::path in_source_tree = VKPLAY_SOURCE_ASSETS;
    if (fs::is_directory(in_source_tree, ec)) {
        out = in_source_tree;
        return true;
    }
    out.clear();
    return true;
}

bool asset_path(const fs::path& assets, const char* relative, fs::path& out)
{
    if (assets.empty()) {
        log_error("cannot load '{}': no assets folder was found (use --assets <dir>)", relative);
        return false;
    }
    std::error_code ec;
    const fs::path file = assets / relative;
    if (!fs::is_regular_file(file, ec)) {
        log_error("cannot load '{}': not found in '{}'", relative, path_text(assets));
        return false;
    }
    out = file;
    return true;
}
