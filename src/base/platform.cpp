#include "base/platform.h"

#include <windows.h>

std::filesystem::path executable_dir()
{
    wchar_t buffer[MAX_PATH * 4];
    const DWORD length = GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(std::size(buffer)));
    if (length == 0 || length == std::size(buffer)) return std::filesystem::current_path();
    return std::filesystem::path(buffer).parent_path();
}
