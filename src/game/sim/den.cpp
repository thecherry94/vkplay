#include "game/sim/den.h"

#include <charconv>
#include <cmath>
#include <format>

namespace {

constexpr size_t kMost = 64;                // of each kind
constexpr double kFarthest = 5000;

std::string_view word(std::string_view& rest)
{
    const auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\r'; };
    while (!rest.empty() && blank(rest.front())) rest.remove_prefix(1);
    size_t end = 0;
    while (end < rest.size() && !blank(rest[end])) ++end;
    const std::string_view w = rest.substr(0, end);
    return rest.remove_prefix(end), w;
}
bool number(std::string_view& rest, double& out)
{
    const std::string_view w = word(rest);
    const auto [end, problem] = std::from_chars(w.data(), w.data() + w.size(), out);
    return problem == std::errc() && end == w.data() + w.size() && std::abs(out) <= kFarthest;
}
bool three(std::string_view& rest, glm::dvec3& out) { return number(rest, out.x) && number(rest, out.y) && number(rest, out.z); }
bool way(std::string_view& rest, glm::dvec3& out)
{
    if (!three(rest, out) || !(glm::length(out) > 0.1)) return false;
    return out = glm::normalize(out), true;
}

std::string line_read(std::string_view line, Den& d)
{
    line = line.substr(0, line.find('#'));
    const std::string_view kind = word(line);
    if (kind.empty()) return {};
    size_t many = 0;
    bool good = false;
    glm::dvec3 a, b;
    const auto put = [&](auto& all, auto&& what) { all.push_back(what), many = all.size(); };
    if (kind == "mouth" || kind == "turret" || kind == "dish") {
        good = three(line, a) && way(line, b);
        put(kind == "mouth" ? d.mouths : kind == "turret" ? d.turrets : d.dishes, Den::Spot{a, b});
    } else if (kind == "core" || kind == "lamp" || kind == "glow" || kind == "bar") {
        good = three(line, a);
        put(kind == "core" ? d.cores : kind == "lamp" ? d.lamps : kind == "glow" ? d.glows : d.bars, a);
    } else if (kind == "goes" || kind == "cargo") {
        good = three(line, a) && three(line, b);
        put(kind == "goes" ? d.goes : d.cargo, Den::Walk{a, b});
    } else if (kind == "park") {
        double turned = 0;
        good = three(line, a) && number(line, turned);
        const std::string_view who = word(line);
        good = good && (who == "light" || who == "heavy");
        put(d.parks, Den::Park{a, static_cast<float>(turned), who == "heavy"});
    } else if (kind == "stores") good = three(line, d.stores);
    else if (kind == "sun") good = way(line, d.sun);
    else return "nobody knows what that is";
    if (!good) return std::format("a {} needs other numbers", kind);
    if (!word(line).empty()) return "something stands behind it";
    return many > kMost ? std::format("too many of '{}'", kind) : "";
}

}   // namespace

std::string den_read(std::string_view text, Den& out)
{
    Den read;
    for (int n = 1;; ++n) {
        const size_t end = text.find('\n');
        if (const std::string wrong = line_read(text.substr(0, end), read); !wrong.empty()) return std::format("line {}: {}", n, wrong);
        if (end == std::string_view::npos) break;
        text.remove_prefix(end + 1);
    }
    if (read.mouths.empty() || read.cores.empty() || read.dishes.empty() || read.turrets.empty()) return "a nest needs a mouth, a core, a dish and a turret";
    out = std::move(read);
    return {};
}
