#include "base/kept_settings.h"

#include "base/log.h"
#include "base/platform.h"
#include "base/text_lines.h"

#include <algorithm>
#include <charconv>
#include <fstream>

namespace {
bool plain(std::string_view word) { return !word.empty() && word.size() <= 64 && std::ranges::all_of(word, [](char c) { return c > ' ' && c < 127 && c != '#' && c != ','; }); }
}   // namespace

std::string KeptSettings::word(const std::string& name, const std::string& otherwise) const
{
    const auto it = all.find(name);
    return it == all.end() ? otherwise : it->second;
}
int KeptSettings::number(const std::string& name, int otherwise, int most) const
{
    const std::string is = word(name);
    int out = 0;
    const auto [end, error] = std::from_chars(is.data(), is.data() + is.size(), out);
    return error == std::errc{} && end == is.data() + is.size() && out >= 0 && out <= most ? out : otherwise;
}
void KeptSettings::keep(const std::string& name, const std::string& value)
{
    if (!plain(name) || !plain(value) || word(name) == value) return;
    all[name] = value;
    if (file.empty()) return;
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::filesystem::path fresh = file;
    fresh += ".new";
    {
        std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
        out << "# What has been chosen in the game. One setting to a line; a line that is taken away is chosen anew.\n";
        for (const auto& [n, v] : all) out << n << ' ' << v << '\n';
        out.flush();
        if (!out) { log_warn("'{}' cannot be written", path_text(fresh)); return; }
    }
    std::filesystem::rename(fresh, file, error);
    if (error) log_warn("'{}': {}", path_text(file), error.message());
}

KeptSettings kept_settings_read(const std::filesystem::path& file)
{
    KeptSettings out{file, {}};
    std::error_code error;
    std::vector<uint8_t> bytes;
    if (!std::filesystem::exists(file, error) || std::filesystem::file_size(file, error) > 65536 || !read_file(file, bytes)) return out;
    uint32_t line = 0;
    each_line({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, line, [&](std::string_view rest) {
        const std::string_view name = next_word(rest), value = next_word(rest);
        if (plain(name) && plain(value) && next_word(rest).empty()) out.all[std::string(name)] = value;
        else if (!name.empty()) log_warn("'{}': line {} is not understood and left out", path_text(file), line);
        return true;
    });
    return out;
}
