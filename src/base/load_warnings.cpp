#include "base/load_warnings.h"

#include "base/log.h"

#include <algorithm>

std::string printable(const char* text)
{
    constexpr size_t kMaxLength = 80;
    std::string out;
    for (; text && *text && out.size() < kMaxLength; ++text) {
        const unsigned char c = static_cast<unsigned char>(*text);
        out += c < 0x20 || c == 0x7f ? '?' : *text;
    }
    if (text && *text) {
        // Not in the middle of a UTF-8 character.
        while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xc0) == 0x80) out.pop_back();
        if (!out.empty() && static_cast<unsigned char>(out.back()) >= 0xc0) out.pop_back();
        out += "...";
    }
    return out;
}

void LoadWarnings::add(std::string_view what, const char* subject)
{
    auto kind = std::find_if(kinds.begin(), kinds.end(), [&](const Kind& k) { return k.what == what; });
    if (kind == kinds.end()) kind = kinds.insert(kinds.end(), {.what = std::string(what)});
    ++kind->count;
    if (kind->names.size() < 3 && subject && *subject) {
        const std::string name = printable(subject);
        if (std::find(kind->names.begin(), kind->names.end(), name) == kind->names.end()) kind->names.push_back(name);
    }
}

void LoadWarnings::log(std::string_view file)
{
    for (const Kind& kind : kinds) {
        std::string names;
        for (const std::string& name : kind.names) names += (names.empty() ? ": '" : ", '") + name + "'";
        if (kind.count > 1) log_warn("{}: {} ({} times{}{})", file, kind.what, kind.count, names, kind.names.size() < kind.count && !names.empty() ? ", ..." : "");
        else log_warn("{}: {}{}", file, kind.what, names.empty() ? "" : " (" + names.substr(2) + ")");
    }
    kinds.clear();
}
