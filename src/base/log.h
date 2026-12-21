// Logging to the console and, once log_open was called, to a file.
#pragma once

#include <filesystem>
#include <format>
#include <string_view>

enum class LogLevel { Info, Warn, Error };

// Opens (and truncates) the log file. Console logging works without it.
void log_open(const std::filesystem::path& file);

// Info goes to stdout, Warn and Error to stderr. Safe to call from any thread.
void log(LogLevel level, std::string_view message);

template <typename... Args>
void log_info(std::format_string<Args...> fmt, Args&&... args)
{
    log(LogLevel::Info, std::format(fmt, std::forward<Args>(args)...));
}
template <typename... Args>
void log_warn(std::format_string<Args...> fmt, Args&&... args)
{
    log(LogLevel::Warn, std::format(fmt, std::forward<Args>(args)...));
}
template <typename... Args>
void log_error(std::format_string<Args...> fmt, Args&&... args)
{
    log(LogLevel::Error, std::format(fmt, std::forward<Args>(args)...));
}
