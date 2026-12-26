#include "base/platform.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>
#endif

#include <fstream>

#ifdef _WIN32
std::filesystem::path executable_dir()
{
    wchar_t buffer[MAX_PATH * 4];
    const DWORD length = GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(std::size(buffer)));
    if (length == 0 || length == std::size(buffer)) return std::filesystem::current_path();
    return std::filesystem::path(buffer).parent_path();
}

void thread_steps_back() { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); }
double thread_worked_ms()
{
    FILETIME created, ended, kernel, user;
    if (!GetThreadTimes(GetCurrentThread(), &created, &ended, &kernel, &user)) return 0;
    const auto ms = [](const FILETIME& t) { return static_cast<double>((static_cast<uint64_t>(t.dwHighDateTime) << 32) | t.dwLowDateTime) * 1e-4; };
    return ms(kernel) + ms(user);
}
#else
std::filesystem::path executable_dir()
{
    std::error_code ec;
    const std::filesystem::path self = std::filesystem::read_symlink("/proc/self/exe", ec);
    return ec ? std::filesystem::current_path() : self.parent_path();
}

// Linux counts each thread as a process of its own here.
void thread_steps_back() { setpriority(PRIO_PROCESS, static_cast<id_t>(gettid()), 19); }
double thread_worked_ms()
{
    timespec t = {};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t) != 0) return 0;
    return static_cast<double>(t.tv_sec) * 1e3 + static_cast<double>(t.tv_nsec) * 1e-6;
}
#endif

std::string path_text(const std::filesystem::path& path)
{
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

std::filesystem::path path_from_text(std::string_view utf8)
{
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

bool read_file(const std::filesystem::path& file, std::vector<uint8_t>& out)
{
    std::ifstream in(file, std::ios::binary | std::ios::ate);
    if (!in) return false;
    const std::streamoff size = in.tellg();
    if (size < 0) return false;
    out.resize(static_cast<size_t>(size));
    in.seekg(0);
    in.read(reinterpret_cast<char*>(out.data()), size);
    return static_cast<bool>(in);
}
