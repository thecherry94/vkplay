#include "game/sim/parts.h"

#include "game/sim/hull.h"
#include "game/sim/tuning.h"
#include "game/sim/weapons.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <locale>
#include <sstream>

std::string parts_read(std::string_view text, std::array<ShipParts, kPartShips>& out)
{
    std::array<ShipParts, kPartShips> all;
    std::istringstream lines{std::string(text)};
    std::string line;
    for (int number = 1; std::getline(lines, line); ++number) {
        std::istringstream words(line.substr(0, line.find('#')));
        words.imbue(std::locale::classic());
        std::string ship, what, more;
        if (!(words >> ship)) continue;
        PartNumbers p;
        const auto wrong = [&](const char* why) { return std::format("line {}: {}", number, why); };
        if (!(words >> what >> p.place.x >> p.place.y >> p.place.z >> p.radius >> p.points) || words >> more) return wrong("a ship, a word, and five numbers");
        size_t whose = 0;
        while (whose < kPartShips && ship != ship_word(whose)) ++whose;
        const auto kind = std::ranges::find(kPartWords, std::string_view(what), [](const char* w) { return std::string_view(w); });
        if (whose == kPartShips) return wrong("no ship has that name");
        if (kind == std::end(kPartWords)) return wrong("no part has that name");
        const auto within = [](float x, float least, float most) { return x >= least && x <= most; };
        if (!within(p.place.x, -2000, 2000) || !within(p.place.y, -2000, 2000) || !within(p.place.z, -2000, 2000) || !within(p.radius, 0.05f, 200) || !within(p.points, 0.1f, 1e6f)) return wrong("numbers that no part has");
        p.kind = static_cast<PartKind>(kind - std::begin(kPartWords));
        if (all[whose].size() == kMostShipParts) return wrong("more parts than a ship may have");
        all[whose].push_back(p);
    }
    out = std::move(all);
    return {};
}

float works(const Ship& ship, const ShipParts& parts, PartKind kind)
{
    const bool shoots = kind == PartKind::Laser || kind == PartKind::Gun;
    float sum = 0;
    int many = 0;
    for (size_t i = 0; i < parts.size(); ++i)
        if (parts[i].kind == kind || (shoots && parts[i].kind == PartKind::Weapon)) sum += part_works(ship.parts[i]), ++many;
    return many ? sum / static_cast<float>(many) : 1.0f;
}

// book-begin: weakened
ShipNumbers weakened(const ShipNumbers& n, const Ship& ship, const ShipParts& parts)
{
    ShipNumbers out = n;
    const float engines = std::max(works(ship, parts, PartKind::Engine), kLeastEngine), power = works(ship, parts, PartKind::Generator);
    out.speed *= engines, out.sideways *= engines, out.turning *= 0.3f + 0.7f * engines, out.rolling *= 0.3f + 0.7f * engines, out.full_after /= 0.4f + 0.6f * engines;
    out.boost = power > 0 ? n.boost * engines : out.speed;                  // without a generator there is none
    out.burst *= power > 0 ? engines : 0.0f;
    out.shield_back *= works(ship, parts, PartKind::Shields) * (0.5f + 0.5f * power);
    out.laser *= works(ship, parts, PartKind::Laser);
    powered(out, ship);
    return out;
}
// book-end: weakened

namespace {

void harm(Ship& ship, size_t i, const PartNumbers& part, float points, uint32_t by, std::vector<Event>& events)
{
    float& whole = ship.parts[i];
    if (whole <= 0 || !(points > 0)) return;
    whole = std::max(0.0f, whole - points / part.points);
    if (whole > 0) return;
    events.push_back({Event::What::PartOut, ship.id, by, part.place, ship.place, {}, static_cast<float>(i)});
}

}   // namespace

// book-begin: into-the-hull
void parts_hit(Ship& ship, const ShipParts& parts, uint32_t by, float points, const glm::dvec3& own, const glm::dvec3& way, double blast, std::vector<Event>& events)
{
    const float gets_in = 1 + 0.5f * (1 - ship.hull);                       // a hull full of holes keeps less out
    if (blast > 0) {                                                        // it bursts: whatever is near
        for (size_t i = 0; i < parts.size(); ++i) {
            const double away = std::max(0.0, glm::distance(own, glm::dvec3(parts[i].place)) - static_cast<double>(parts[i].radius));
            if (away < blast) harm(ship, i, parts[i], points * gets_in * static_cast<float>(1 - away / blast), by, events);
        }
        return;
    }
    // It flies on, inside of the ship: the first part that lies on its way gets it.
    size_t first = parts.size();
    double least = kPierces;
    for (size_t i = 0; i < parts.size(); ++i) {
        const glm::dvec3 off = glm::dvec3(parts[i].place) - own;
        const double along = glm::dot(off, way), beside = glm::dot(off, off) - along * along, r = static_cast<double>(parts[i].radius);
        if (beside > r * r) continue;
        const double after = along - std::sqrt(r * r - beside);
        if (along + r > 0 && after < least) least = after, first = i;
    }
    if (first < parts.size()) harm(ship, first, parts[first], points * gets_in, by, events);
}
// book-end: into-the-hull

void parts_step(Ship& ship, const ShipParts& parts, std::vector<Event>& events)
{
    size_t which = parts.size();
    for (size_t i = parts.size(); i-- > 0;) if (ship.parts[i] <= 0 && !(ship.mended >> i & 1)) which = i;
    if (which == parts.size()) return void(ship.mending = 0);
    if ((ship.mending += static_cast<float>(kStep)) < kMendsAfter) return;
    ship.mending = 0, ship.mended |= uint64_t{1} << which, ship.parts[which] = kMendedTo;
    events.push_back({Event::What::PartBack, ship.id, 0, parts[which].place, ship.place, {}, static_cast<float>(which)});
}

void parts_mend(Ship& ship, float share, float most)
{
    for (float& p : ship.parts) if (p > 0 || most >= 1) p = std::max(p, std::min(most, p + share));       // what is out needs a yard
    if (most >= 1) ship.mended = 0;
}

glm::dvec3 part_place(const Ship& ship, const PartNumbers& part) { return ship.place + stands(ship) * glm::dvec3(part.place); }
