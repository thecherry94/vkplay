#include "base/log.h"

#include <cstdio>
#include <mutex>

namespace {

std::mutex g_mutex;
std::FILE* g_file = nullptr;

const char* prefix(LogLevel level)
{
    switch (level) {
    case LogLevel::Warn: return "[warn]  ";
    case LogLevel::Error: return "[error] ";
    default: return "[info]  ";
    }
}

void write_line(std::FILE* out, LogLevel level, std::string_view message)
{
    std::fprintf(out, "%s%.*s\n", prefix(level), static_cast<int>(message.size()), message.data());
    std::fflush(out);
}

}   // namespace

void log_open(const std::filesystem::path& file)
{
    const std::lock_guard lock(g_mutex);
    if (g_file) std::fclose(g_file);
    g_file = std::fopen(file.string().c_str(), "w");
}

void log(LogLevel level, std::string_view message)
{
    const std::lock_guard lock(g_mutex);
    write_line(level == LogLevel::Info ? stdout : stderr, level, message);
    if (g_file) write_line(g_file, level, message);
}
