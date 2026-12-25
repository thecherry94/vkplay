#include "base/text_lines.h"

#include "base/log.h"
#include "base/platform.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <system_error>
#include <vector>

bool text_beside(const std::filesystem::path& model, const char* name, std::string& out)
{
    const std::filesystem::path file = model.parent_path() / name;
    std::error_code error;
    if (model.empty() || !std::filesystem::is_regular_file(file, error)) return false;
    std::vector<uint8_t> bytes;
    if (!read_file(file, bytes)) {
        log_warn("cannot read '{}'", path_text(file));
        return false;
    }
    out.assign(bytes.begin(), bytes.end());
    return true;
}

bool each_line(std::string_view text, uint32_t& line, const std::function<bool(std::string_view)>& read)
{
    for (line = 1; !text.empty(); ++line) {
        const size_t end = std::min(text.find('\n'), text.size());
        const std::string_view whole = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        if (!read(whole.substr(0, whole.find('#')))) return false;
    }
    line = 0;
    return true;
}

std::string_view next_word(std::string_view& rest)
{
    rest.remove_prefix(std::min(rest.find_first_not_of(" \t\r,"), rest.size()));
    const std::string_view word = rest.substr(0, rest.find_first_of(" \t\r,"));
    rest.remove_prefix(word.size());
    return word;
}

bool next_numbers(std::string_view rest, float farthest, std::span<float> out, size_t& count)
{
    count = 0;
    for (std::string_view word = next_word(rest); !word.empty(); word = next_word(rest)) {
        float value = 0;
        const char* end = word.data() + word.size();
        const auto [ptr, ec] = std::from_chars(word.data(), end, value);
        if (count == out.size() || ec != std::errc() || ptr != end || !(std::abs(value) <= farthest)) return false;
        out[count++] = value;
    }
    return true;
}
