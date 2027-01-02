#include "game/sim/tuning.h"

#include "base/log.h"
#include "base/platform.h"

#include <charconv>
#include <format>
#include <system_error>
#include <vector>

namespace {

// The same lines for each weapon of a kind.
#define LASER(w, of) \
    {w ".on_shield", [](Tuning& t) -> float& { return t.of.on_shield; }, 0, 100}, \
    {w ".on_hull", [](Tuning& t) -> float& { return t.of.on_hull; }, 0, 100}, \
    {w ".on_parts", [](Tuning& t) -> float& { return t.of.on_parts; }, 0, 100}, \
    {w ".range", [](Tuning& t) -> float& { return t.of.range; }, 10, 20000}, \
    {w ".hot_after", [](Tuning& t) -> float& { return t.of.hot_after; }, 0.1f, 1000}, \
    {w ".cold_after", [](Tuning& t) -> float& { return t.of.cold_after; }, 0.1f, 1000}, \
    {w ".width", [](Tuning& t) -> float& { return t.of.width; }, 0, 50}, \
    {w ".strength", [](Tuning& t) -> float& { return t.of.strength; }, 0, 1000}, \
    {w ".charge", [](Tuning& t) -> float& { return t.of.charge; }, 0, 10}, \
    {w ".lasts", [](Tuning& t) -> float& { return t.of.lasts; }, 0, 10}, \
    {w ".every", [](Tuning& t) -> float& { return t.of.every; }, 0, 10}, \
    {w ".through", [](Tuning& t) -> float& { return t.of.through; }, 0, 1}, \
    {w ".energy", [](Tuning& t) -> float& { return t.of.energy; }, 0, 10000}
#define GUN(w, of) \
    {w ".on_shield", [](Tuning& t) -> float& { return t.of.on_shield; }, 0, 100}, \
    {w ".on_hull", [](Tuning& t) -> float& { return t.of.on_hull; }, 0, 100}, \
    {w ".on_parts", [](Tuning& t) -> float& { return t.of.on_parts; }, 0, 100}, \
    {w ".speed", [](Tuning& t) -> float& { return t.of.speed; }, 50, 10000}, \
    {w ".left", [](Tuning& t) -> float& { return t.of.left; }, 0.1f, 30}, \
    {w ".every", [](Tuning& t) -> float& { return t.of.every; }, 0.01f, 10}, \
    {w ".width", [](Tuning& t) -> float& { return t.of.width; }, 0, 50}, \
    {w ".strength", [](Tuning& t) -> float& { return t.of.strength; }, 0, 1000}, \
    {w ".pieces", [](Tuning& t) -> float& { return t.of.pieces; }, 1, 40}, \
    {w ".spread", [](Tuning& t) -> float& { return t.of.spread; }, 0, 45}, \
    {w ".heat", [](Tuning& t) -> float& { return t.of.heat; }, 0, 1}, \
    {w ".energy", [](Tuning& t) -> float& { return t.of.energy; }, 0, 10000}
#define MISSILE(w, of) \
    {w ".points", [](Tuning& t) -> float& { return t.of.points; }, 0, 100000}, \
    {w ".on_shield", [](Tuning& t) -> float& { return t.of.on_shield; }, 0, 100}, \
    {w ".on_hull", [](Tuning& t) -> float& { return t.of.on_hull; }, 0, 100}, \
    {w ".on_parts", [](Tuning& t) -> float& { return t.of.on_parts; }, 0, 100}, \
    {w ".parts_near", [](Tuning& t) -> float& { return t.of.parts_near; }, 0.1f, 200}, \
    {w ".lock", [](Tuning& t) -> float& { return t.of.lock; }, 0, 60}, \
    {w ".range", [](Tuning& t) -> float& { return t.of.range; }, 10, 20000}, \
    {w ".speed", [](Tuning& t) -> float& { return t.of.speed; }, 50, 5000}, \
    {w ".turning", [](Tuning& t) -> float& { return t.of.turning; }, 0, 720}, \
    {w ".sees", [](Tuning& t) -> float& { return t.of.sees; }, 1, 180}, \
    {w ".blast", [](Tuning& t) -> float& { return t.of.blast; }, 0.1f, 200}, \
    {w ".left", [](Tuning& t) -> float& { return t.of.left; }, 0.1f, 60}, \
    {w ".every", [](Tuning& t) -> float& { return t.of.every; }, 0.05f, 60}, \
    {w ".fighter_fooled", [](Tuning& t) -> float& { return t.of.fighter_fooled; }, 0, 1}, \
    {w ".salvo", [](Tuning& t) -> float& { return t.of.salvo; }, 1, 12}, \
    {w ".carry", [](Tuning& t) -> float& { return t.of.carry; }, 0, 50}, \
    {w ".rack", [](Tuning& t) -> float& { return t.of.rack; }, 0, 10}

// book-begin: table
struct OfShip {
    const char* name;
    float ShipNumbers::*number;
    float least, most;
    bool only_some = false;     // most ships do without: then it is 0
};
constexpr OfShip kOfShips[] = {
    {"length", &ShipNumbers::length, 2, 2500},
    {"speed", &ShipNumbers::speed, 0, 1000},
    {"boost", &ShipNumbers::boost, 0, 1000},
    {"burst", &ShipNumbers::burst, 0, 10000},
    {"full_after", &ShipNumbers::full_after, 0.1f, 30},
    {"sideways", &ShipNumbers::sideways, 0, 1000},
    {"grip", &ShipNumbers::grip, 1, 5000},
    {"turning", &ShipNumbers::turning, 1, 720},
    {"rolling", &ShipNumbers::rolling, 1, 720},
    {"mass", &ShipNumbers::mass, 0.1f, 1000},
    {"shield", &ShipNumbers::shield, 1, 1000000},
    {"hull", &ShipNumbers::hull, 1, 1000000},
    {"shield_back", &ShipNumbers::shield_back, 0, 10},
    {"laser", &ShipNumbers::laser, 0, 10000},
    {"gun", &ShipNumbers::gun, 0, 10000},
    {"store", &ShipNumbers::store, 1, 100000},
    {"store_back", &ShipNumbers::store_back, 0, 100000},
    {"heat_room", &ShipNumbers::heat_room, 0.1f, 100},
    {"missiles", &ShipNumbers::missiles, 0, 100},
    {"flares", &ShipNumbers::flares, 0, 100},
    {"reactor", &ShipNumbers::reactor, 0, 1000, true},
    {"carries", &ShipNumbers::carries, 0, 1000, true},
};
// book-end: table
#define TAKES(w, of) \
    {"fit." w ".energy", [](Tuning& t) -> float& { return t.fit.of.energy; }, 0, 1000}, \
    {"fit." w ".tonnes", [](Tuning& t) -> float& { return t.fit.of.tonnes; }, 0, 1000}
struct Other {
    const char* name;
    float& (*number)(Tuning&);
    float least, most;
};
constexpr Other kOthers[] = {
    {"touch.safe_speed", [](Tuning& t) -> float& { return t.touch.safe_speed; }, 0, 1000},
    {"touch.hull_per_speed", [](Tuning& t) -> float& { return t.touch.hull_per_speed; }, 0, 1},
    {"touch.bounce", [](Tuning& t) -> float& { return t.touch.bounce; }, 0, 1},
    {"shield_after", [](Tuning& t) -> float& { return t.shield_after; }, 0, 60},
    LASER("laser", laser),
    LASER("pulse", pulse),
    LASER("lance", lance),
    GUN("gun", gun),
    GUN("scatter", scatter),
    GUN("rail", rail),
    GUN("bow_gun", bow_gun),
    {"bow_gun.charge", [](Tuning& t) -> float& { return t.bow_gun.charge; }, 0, 10},
    {"bow_gun.steady", [](Tuning& t) -> float& { return t.bow_gun.steady; }, 0, 10},
    {"bow_gun.throws", [](Tuning& t) -> float& { return t.bow_gun.throws; }, 0, 1000},
    {"bow_gun.kicks", [](Tuning& t) -> float& { return t.bow_gun.kicks; }, 0, 1000},
    {"burst.charges", [](Tuning& t) -> float& { return t.burst.charges; }, 0, 20},
    {"burst.every", [](Tuning& t) -> float& { return t.burst.every; }, 0.5f, 1000},
    {"size.points", [](Tuning& t) -> float& { return t.size.points; }, 1, 5},
    {"size.slower", [](Tuning& t) -> float& { return t.size.slower; }, 0.2f, 5},
    {"size.energy", [](Tuning& t) -> float& { return t.size.energy; }, 0.2f, 5},
    {"size.heat", [](Tuning& t) -> float& { return t.size.heat; }, 0.2f, 5},
    {"size.follows", [](Tuning& t) -> float& { return t.size.follows; }, 1, 10000},
    {"fixed.points", [](Tuning& t) -> float& { return t.fixed.points; }, 0, 10},
    {"fixed.draws", [](Tuning& t) -> float& { return t.fixed.draws; }, 0, 10},
    {"fixed.snaps_all", [](Tuning& t) -> float& { return t.fixed.snaps_all; }, 0, 24},
    {"fixed.snaps_none", [](Tuning& t) -> float& { return t.fixed.snaps_none; }, 0, 24},
    {"fixed.helps", [](Tuning& t) -> float& { return t.fixed.helps; }, 0, 24},
    {"great.warns", [](Tuning& t) -> float& { return t.great.warns; }, 0, 60},
    {"great.glows", [](Tuning& t) -> float& { return t.great.glows; }, 0, 60},
    {"great.burns", [](Tuning& t) -> float& { return t.great.burns; }, 0.1f, 60},
    {"great.rests", [](Tuning& t) -> float& { return t.great.rests; }, 0, 600},
    {"great.points", [](Tuning& t) -> float& { return t.great.points; }, 0, 100000},
    {"great.large", [](Tuning& t) -> float& { return t.great.large; }, 0, 1000000},
    {"great.giant", [](Tuning& t) -> float& { return t.great.giant; }, 0, 1000000},
    {"great.radius", [](Tuning& t) -> float& { return t.great.radius; }, 0.5, 100},
    {"great.reach", [](Tuning& t) -> float& { return t.great.reach; }, 100, 50000},
    {"dark.lasts", [](Tuning& t) -> float& { return t.dark.lasts; }, 0, 60},
    {"dark.open", [](Tuning& t) -> float& { return t.dark.open; }, 0, 60},
    {"dark.again", [](Tuning& t) -> float& { return t.dark.again; }, 0, 600},
    {"snap.lasts", [](Tuning& t) -> float& { return t.snap.lasts; }, 0, 60},
    {"snap.open", [](Tuning& t) -> float& { return t.snap.open; }, 0, 60},
    {"snap.again", [](Tuning& t) -> float& { return t.snap.again; }, 0, 600},
    {"snap.turns", [](Tuning& t) -> float& { return t.snap_turns; }, 1, 20},
    {"plates.lasts", [](Tuning& t) -> float& { return t.plates.lasts; }, 0, 60},
    {"plates.open", [](Tuning& t) -> float& { return t.plates.open; }, 0, 60},
    {"plates.again", [](Tuning& t) -> float& { return t.plates.again; }, 0, 600},
    {"plates.take", [](Tuning& t) -> float& { return t.plates_take; }, 0, 1},
    {"dive.lasts", [](Tuning& t) -> float& { return t.dive.lasts; }, 0, 60},
    {"dive.open", [](Tuning& t) -> float& { return t.dive.open; }, 0, 60},
    {"dive.again", [](Tuning& t) -> float& { return t.dive.again; }, 0, 600},
    {"dive.faster", [](Tuning& t) -> float& { return t.dive_faster; }, 1, 10},
    {"dive.turns", [](Tuning& t) -> float& { return t.dive_turns; }, 0.05f, 1},
    {"dive.hits", [](Tuning& t) -> float& { return t.dive_hits; }, 1, 10},
    {"kick.lasts", [](Tuning& t) -> float& { return t.kick.lasts; }, 0, 60},
    {"kick.open", [](Tuning& t) -> float& { return t.kick.open; }, 0, 60},
    {"kick.again", [](Tuning& t) -> float& { return t.kick.again; }, 0, 600},
    {"kick.faster", [](Tuning& t) -> float& { return t.kick_faster; }, 1, 10},
    {"kick.turns", [](Tuning& t) -> float& { return t.kick_turns; }, 0.05f, 1},
    {"kick.slides", [](Tuning& t) -> float& { return t.kick_slides; }, 0.05f, 1},
    {"splinters.lasts", [](Tuning& t) -> float& { return t.splinters.lasts; }, 0.05f, 60},
    {"splinters.open", [](Tuning& t) -> float& { return t.splinters.open; }, 0, 60},
    {"splinters.again", [](Tuning& t) -> float& { return t.splinters.again; }, 0, 600},
    {"splinters.takes", [](Tuning& t) -> float& { return t.splinters_take; }, 0, 1},
    {"splinters.reach", [](Tuning& t) -> float& { return t.splinters_reach; }, 1, 5000},
    {"splinters.ships", [](Tuning& t) -> float& { return t.splinters_ships; }, 0, 5000},
    {"splinters.points", [](Tuning& t) -> float& { return t.splinters_points; }, 0, 1000},
    {"dazzle.reach", [](Tuning& t) -> float& { return t.dazzle.reach; }, 0, 20000},
    {"dazzle.lasts", [](Tuning& t) -> float& { return t.dazzle.lasts; }, 0, 60},
    {"dazzle.wide", [](Tuning& t) -> float& { return t.dazzle.wide; }, 0, 24},
    {"bow.takes", [](Tuning& t) -> float& { return t.bow.takes; }, 0, 1},
    {"bow.wide", [](Tuning& t) -> float& { return t.bow.wide; }, 0, 180},
    {"mount.out", [](Tuning& t) -> float& { return t.mount.out; }, 0.05f, 20},
    {"mount.in", [](Tuning& t) -> float& { return t.mount.in; }, 0.05f, 20},
    MISSILE("missile", missile),
    {"missile.fighter_points", [](Tuning& t) -> float& { return t.missile.fighter_points; }, 0, 100000},
    {"missile.fighter_turning", [](Tuning& t) -> float& { return t.missile.fighter_turning; }, 0, 720},
    {"missile.fighter_sees", [](Tuning& t) -> float& { return t.missile.fighter_sees; }, 1, 180},
    {"missile.fighter_blast", [](Tuning& t) -> float& { return t.missile.fighter_blast; }, 0.1f, 200},
    MISSILE("swarm", swarm),
    MISSILE("torpedo", torpedo),
    {"flare.reach", [](Tuning& t) -> float& { return t.flare.reach; }, 0, 20000},
    {"flare.left", [](Tuning& t) -> float& { return t.flare.left; }, 0.1f, 60},
    {"flare.every", [](Tuning& t) -> float& { return t.flare.every; }, 0.05f, 60},
    {"pilot.enemy_skill", [](Tuning& t) -> float& { return t.pilot.enemy_skill; }, 0, 1},
    {"pilot.friend_skill", [](Tuning& t) -> float& { return t.pilot.friend_skill; }, 0, 1},
    {"pilot.wobble", [](Tuning& t) -> float& { return t.pilot.wobble; }, 0, 45},
    {"pilot.late", [](Tuning& t) -> float& { return t.pilot.late; }, 0, 5},
    {"pilot.reach", [](Tuning& t) -> float& { return t.pilot.reach; }, 50, 5000},
    {"pilot.close", [](Tuning& t) -> float& { return t.pilot.close; }, 20, 2000},
    {"pilot.run", [](Tuning& t) -> float& { return t.pilot.run; }, 1, 60},
    {"pilot.rest", [](Tuning& t) -> float& { return t.pilot.rest; }, 0, 60},
    {"pilot.hides", [](Tuning& t) -> float& { return t.pilot.hides; }, 0, 1},
    {"pilot.missile_every", [](Tuning& t) -> float& { return t.pilot.missile_every; }, 0.1f, 1000},
    {"fight.first", [](Tuning& t) -> float& { return t.fight.first; }, 0, 60},
    {"fight.pause", [](Tuning& t) -> float& { return t.fight.pause; }, 0, 60},
    {"fight.purse", [](Tuning& t) -> float& { return t.fight.purse; }, 1, 200},
    {"fight.behind", [](Tuning& t) -> float& { return t.fight.behind; }, 0, 50},
    {"fight.unseen", [](Tuning& t) -> float& { return t.fight.unseen; }, 0, 50},
    {"fight.missiles", [](Tuning& t) -> float& { return t.fight.missiles; }, 0, 50},
    {"fight.offers", [](Tuning& t) -> float& { return t.fight.offers; }, 0, 10},
    {"hand.helps_all", [](Tuning& t) -> float& { return t.hand.helps_all; }, 0, 30},
    {"hand.helps_none", [](Tuning& t) -> float& { return t.hand.helps_none; }, 0, 30},
    TAKES("beam", arms[0][0]), TAKES("pulse", arms[0][1]), TAKES("lance", arms[0][2]),
    TAKES("autocannon", arms[1][0]), TAKES("scatter", arms[1][1]), TAKES("rail", arms[1][2]), TAKES("bow_gun", bow_gun),
    TAKES("seekers", arms[2][0]), TAKES("swarm", arms[2][1]), TAKES("torpedoes", arms[2][2]),
    TAKES("hold", parts[0]), TAKES("racks", parts[1]), TAKES("coils", parts[2]), TAKES("tank", parts[3]), TAKES("nozzles", parts[4]),
    {"fit.fixed", [](Tuning& t) -> float& { return t.fit.fixed; }, 0, 1},
    {"fit.store", [](Tuning& t) -> float& { return t.fit.store; }, 0, 5},
    {"fit.light", [](Tuning& t) -> float& { return t.fit.light; }, 0, 1},
    {"fit.heavy", [](Tuning& t) -> float& { return t.fit.heavy; }, 0, 1},
    {"fit.hot", [](Tuning& t) -> float& { return t.fit.hot; }, 0.1f, 100},
};
constexpr const char* kKinds[kShipKinds] = {"fighter", "heavy", "light", "turret", "reactor", "dish", "shuttle", "courier", "hauler", "freighter", "tanker", "digger", "liner", "cutter", "ferry", "yacht", "frigate", "caracara", "mounted", "goshawk", "petrel", "sparrow", "lancer", "gnat", "bulwark", "harrier", "shrike", "gyrfalcon", "buzzard", "gnat_own", "meridian", "stranger", "great_mouth", "shielder"};      // by ShipKind

// All names with the place where their number belongs.
struct Entry {
    std::string name;
    float* number;
    float least, most;
    bool said = false;
    bool only_some = false;
};
std::vector<Entry> entries_of(Tuning& tuning)
{
    std::vector<Entry> all;
    for (int kind = 0; kind < kShipKinds; ++kind)
        for (const OfShip& e : kOfShips) all.push_back({std::format("{}.{}", kKinds[kind], e.name), &(tuning.ships[kind].*e.number), e.least, e.most, false, e.only_some});
    for (const Other& e : kOthers) all.push_back({e.name, &e.number(tuning), e.least, e.most});
    return all;
}

bool blank(char c) { return c == ' ' || c == '\t' || c == '\r'; }
std::string_view next_word(std::string_view& rest)
{
    while (!rest.empty() && blank(rest.front())) rest.remove_prefix(1);
    size_t end = 0;
    while (end < rest.size() && !blank(rest[end])) ++end;
    const std::string_view word = rest.substr(0, end);
    rest.remove_prefix(end);
    return word;
}
// Whatever somebody has typed, short enough for a line in the log.
std::string shown(std::string_view word)
{
    std::string out;
    for (const char c : word.substr(0, 40)) out += c >= 32 && c < 127 ? c : '?';
    return out;
}

// What is wrong with this line, or nothing. `last`: no end of a line comes after it.
std::string line_read(std::string_view line, bool last, std::vector<Entry>& entries)
{
    const size_t comment = line.find('#');
    const bool ends = !last || comment != std::string_view::npos;
    std::string_view rest = line.substr(0, comment);
    const std::string_view name = next_word(rest), number = next_word(rest);
    if (name.empty()) return {};
    Entry* entry = nullptr;
    for (Entry& e : entries)
        if (e.name == name) entry = &e;
    if (!entry) return std::format("there is no number '{}'", shown(name));
    if (number.empty()) return std::format("'{}' has no number", entry->name);
    if (entry->said) return std::format("'{}' is there a second time", entry->name);
    float value = 0;
    const auto [end, problem] = std::from_chars(number.data(), number.data() + number.size(), value);
    if (problem != std::errc() || end != number.data() + number.size()) return std::format("'{}' is not a number for '{}'", shown(number), entry->name);
    if (!(value >= entry->least && value <= entry->most))        // this way round, or nan would pass
        return std::format("'{}' has to be from {} to {}, not {}", entry->name, entry->least, entry->most, value);
    if (std::string_view more = rest; !next_word(more).empty()) return std::format("something stands behind the number of '{}'", entry->name);
    // 18 may be the beginning of 180.
    if (!ends && rest.empty()) return std::format("the file ends in the middle of '{}' (or lacks a last line end)", entry->name);
    *entry->number = value;
    entry->said = true;
    return {};
}

}   // namespace

const char* ship_word(size_t kind) { return kKinds[kind]; }

std::string tuning_read(std::string_view text, Tuning& out)
{
    Tuning read;
    std::vector<Entry> entries = entries_of(read);
    int number = 1;
    for (;; ++number) {
        const size_t end = text.find('\n');
        const bool last = end == std::string_view::npos;
        if (const std::string wrong = line_read(text.substr(0, end), last, entries); !wrong.empty()) return std::format("line {}: {}", number, wrong);
        if (last) break;
        text.remove_prefix(end + 1);
    }
    for (const Entry& e : entries)
        if (!e.said && !e.only_some) return std::format("line {}: the file ends, and '{}' is missing", number, e.name);
    read.hulls = out.hulls;
    out = std::move(read);
    return {};
}

std::string tuning_text(const Tuning& tuning)
{
    Tuning copy = tuning;
    std::string text;
    for (const Entry& e : entries_of(copy)) text += std::format("{} {}\n", e.name, *e.number);      // the shortest text that gives the same bits
    return text;
}

std::string tuning_load(const std::filesystem::path& file, Tuning& out)
{
    std::vector<uint8_t> bytes;
    if (!read_file(file, bytes)) return "it cannot be read";
    return tuning_read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, out);
}

bool tuning_follow(TuningFile& file, Tuning& out)
{
    const auto now = std::chrono::steady_clock::now();
    if (now < file.next) return false;
    file.next = now + std::chrono::seconds(1);
    std::error_code gone;
    const auto changed = std::filesystem::last_write_time(file.path, gone);
    if (gone) return false;                              // some editors remove a file and write a new one
    const auto size = std::filesystem::file_size(file.path, gone);
    if (gone || (changed == file.changed && size == file.size)) return false;
    file.changed = changed, file.size = size;
    const std::string wrong = tuning_load(file.path, out);
    if (!wrong.empty()) log_warn("{}: {}. The last good numbers stay", path_text(file.path), wrong);
    return wrong.empty();
}
