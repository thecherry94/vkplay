#include "game/save.h"

#include "base/platform.h"
#include "game/journey.h"
#include "game/raiders.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <fstream>

namespace {

constexpr const char* kJobs[] = {"haul", "passenger", "raiders", "nest", "smuggle", "corvette", "parcel"};
constexpr double kMostCredits = 1e9;
constexpr size_t kLongest = 200, kMostLines = 2000;

std::string_view word(std::string_view& line)
{
    while (!line.empty() && (line[0] == ' ' || line[0] == '\t' || line[0] == '\r')) line.remove_prefix(1);
    const size_t end = std::min(line.find_first_of(" \t\r"), line.size());
    const std::string_view out = line.substr(0, end);
    line.remove_prefix(end);
    return out;
}
bool number(std::string_view text, double least, double most, double& out)
{
    double v = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), v);
    if (error != std::errc() || end != text.data() + text.size() || !(v >= least && v <= most)) return false;
    out = v;
    return true;
}
bool ware(std::string_view text, Ware& out)
{
    for (size_t w = 0; w < kWares; ++w) if (text == kWareNames[w]) return out = static_cast<Ware>(w), true;
    return false;
}
// Letters that a terminal or our font might stumble over are left out, and so is what separates the parts of a line.
std::string clean(std::string_view text)
{
    std::string out;
    for (const char c : text.substr(0, kLongest)) if (c >= ' ' && c <= '~' && c != '|') out += c;
    while (!out.empty() && out.front() == ' ') out.erase(0, 1);
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// Of each gun: which one, whether it is fixed, its buttons; then the missiles.
bool guns_read_from(std::string_view& line, Arms& arms)
{
    double v = 0;
    for (size_t slot = 0; slot < 2; ++slot) {
        double which = 0, fixed = 0, groups = 0;
        if (!number(word(line), 0, kArmsOfEach - 1, which) || !number(word(line), 0, 1, fixed) || !number(word(line), 0, 63, groups) || which != std::floor(which) || groups != std::floor(groups)) return false;
        arm_put(arms, slot, static_cast<uint8_t>(which)), arms.guns[slot].fixed = fixed > 0, arms.guns[slot].groups = static_cast<uint8_t>(groups);
    }
    if (!number(word(line), 0, kArmsOfEach - 1, v) || v != std::floor(v)) return false;
    arms.missile = static_cast<uint8_t>(v);
    return true;
}
std::string guns_text(const Arms& arms)
{
    std::string out;
    for (size_t slot = 0; slot < 2; ++slot) out += std::format(" {} {} {}", arm_in(arms, slot), arms.guns[slot].fixed ? 1 : 0, arms.guns[slot].groups);
    return out + std::format(" {}", arms.missile);
}

std::string line_read(std::string_view line, Saved& s)
{
    const std::string_view all = line, what = word(line);
    const auto wrong = [&] { return std::format("'{}' cannot be", clean(all)); };
    double v = 0;
    if (what.empty()) return {};
    if (what == "credits") return number(word(line), 0, kMostCredits, s.credits) ? "" : wrong();
    if (what == "holds" || what == "racks" || what == "coils" || what == "tanks" || what == "jets") {
        if (!number(word(line), 0, 2, v)) return wrong();
        (what == "holds" ? s.holds : what == "racks" ? s.racks : what == "coils" ? s.coils : what == "tanks" ? s.tanks : s.jets) = static_cast<int>(v);
        return {};
    }
    if (what == "arms") {
        // From before guns had sizes: he gets back what he has paid for them, and begins with what every ship is built with.
        for (size_t slot = 0; slot < 3; ++slot) if (number(word(line), 0, kArmsOfEach - 1, v) && v == std::floor(v)) s.paid_back += v > 0 ? kArmsForSale[slot][static_cast<size_t>(v)].price : 0; else return wrong();
        return {};
    }
    if (what == "guns") return guns_read_from(line, s.arms) ? "" : wrong();
    if (what == "fighter" || what == "ship") {              // which one he flies; and one that lies at Kestrel, with all that is in it
        const std::string name = clean(word(line));
        const auto found = std::ranges::find(kOwn, name, &OwnShip::name);
        if (found == std::end(kOwn)) return wrong();
        const auto which = static_cast<size_t>(found - std::begin(kOwn));
        if (what == "fighter") return s.fighter = which, "";
        Parked& p = s.parked[which];
        for (int* level : {&p.holds, &p.racks, &p.coils, &p.tanks, &p.jets}) if (number(word(line), 0, 2, v) && v == std::floor(v)) *level = static_cast<int>(v); else return wrong();
        if (!number(word(line), 0, 1e9, p.fuel) || !guns_read_from(line, p.arms)) return wrong();
        return p.his = true, "";
    }
    if (what == "without") return clean(word(line)) == kOwn[0].name ? (s.sparrow = false, "") : wrong();
    if (what == "met") return number(word(line), 0, kMetAll, v) && v == std::floor(v) ? (s.met = static_cast<int>(v), "") : wrong();
    if (what == "night") return number(word(line), 0, 31, v) && v == std::floor(v) ? (s.night = static_cast<int>(v), "") : wrong();
    if (what == "owes") return number(word(line), 0, 1e6, s.owes) ? "" : wrong();
    if (what == "petrel") {
        double flies = 0;
        if (!number(word(line), 0, 1, v) || !number(word(line), 0, 1, flies) || !number(word(line), 0, 1e6, s.owes) || !number(word(line), 0, 1e3, s.fuel_other) || (flies > 0 && v < 1)) return wrong();
        return s.his = v >= 1, s.flies = flies >= 1, "";
    }
    if (what == "power") {
        Powers p = {};
        for (float& x : p) if (double much = 0; number(word(line), 0, kPowerMost, much)) x = static_cast<float>(much); else return wrong();
        if (!power_sound(p)) return wrong();
        return s.power = p, "";
    }
    if (what == "fuel") return number(word(line), 0, 1e9, s.fuel) ? "" : wrong();
    if (what == "corvette") return number(word(line), 0, 1e5, s.corvette) ? "" : wrong();
    if (what == "hold") {
        Ware w;
        if (!ware(word(line), w) || !number(word(line), 0, 1000, v)) return wrong();
        s.hold[static_cast<size_t>(w)] = v;
        return {};
    }
    if (what == "standing") {
        for (double& x : s.standing.of) if (!number(word(line), -100, 100, x)) return wrong();
        return {};
    }
    if (what == "at") {
        if (!number(word(line), 0, 100, v)) return wrong();
        s.place = static_cast<size_t>(v), s.berth = clean(word(line));
        return {};
    }
    if (what == "store") {
        const std::string post = clean(word(line));
        Ware w;
        if (post.empty() || !ware(word(line), w) || !number(word(line), 0, 1e6, v)) return wrong();
        s.stores.push_back({post, w, v});
        return {};
    }
    if (what == "job") {
        Saved::Promise p;
        const std::string_view kind = word(line);
        const auto found = std::ranges::find(kJobs, kind);
        double count = 0, done = 0;
        p.from = clean(word(line)), p.to = clean(word(line));
        if (found == std::end(kJobs) || p.from.empty() || p.to.empty() || !ware(word(line), p.job.ware) || !number(word(line), 0, 100, p.job.tonnes) || !number(word(line), 0, 1e6, p.job.pay) || !number(word(line), 0, 1e5, p.left) || !number(word(line), 0, 100, count) || !number(word(line), 0, 100, done)) return wrong();
        p.job.kind = static_cast<Job::Kind>(found - std::begin(kJobs)), p.job.count = static_cast<int>(count), p.job.done = static_cast<int>(done);
        std::string* const words[] = {&p.job.who, &p.job.text, &p.job.why};
        for (std::string* w : words) {
            const size_t bar = line.find('|');
            if (bar == std::string_view::npos) return wrong();
            line.remove_prefix(bar + 1);
            *w = clean(line.substr(0, line.find('|')));
        }
        if (p.job.text.empty() || s.jobs.size() >= kMostJobs) return wrong();
        s.jobs.push_back(std::move(p));
        return {};
    }
    return {};                                  // something that a later version has written
}

}   // namespace

// book-begin: save
Saved save_of(const Journey& j)
{
    // Whoever leaves in the middle of a practice fight has never left his berth.
    const Fight& fight = true_fight(j);
    const Docking& docking = true_docking(j);
    Saved s;
    Purse purse = j.purse;
    const bool lost = !world_find(fight.world, fight.player);
    if (lost) purse_lost(purse);
    s.night = purse.night, s.met = purse.met, s.credits = purse.credits, s.holds = purse.holds, s.racks = purse.racks, s.coils = purse.coils, s.tanks = purse.tanks, s.jets = purse.jets, s.arms = purse.arms, s.fighter = purse.fighter, s.parked = purse.parked, s.fuel = purse.fuel, s.hold = purse.hold, s.his = purse.corvette, s.flies = purse.flies, s.owes = purse.owes, s.fuel_other = purse.fuel_other;
    if (const Ship* me = world_find(fight.world, fight.player)) s.power = me->power;
    s.sparrow = owns(purse, 0);
    s.standing = j.contact.standing;
    s.place = j.here && *j.here < j.fixed ? (j.system.places[*j.here].raiders ? j.last_station : *j.here) : j.last_station;
    if (!j.traffic.life) {                      // he has not been there in this evening: what he knew of it still holds
        if (j.waits) s.stores = j.waits->stores;
        if (j.waits && !lost) s.jobs = j.waits->jobs;
        if (j.waits) s.corvette = j.waits->corvette;
        return s;
    }
    const Life& life = *j.traffic.life;
    s.corvette = std::max(0.0, purse.corvette_from - life.now);
    if (!lost && docking.state == Docking::State::Docked) s.berth = life.posts[docking.post].name;
    for (const Post& p : life.posts) for (size_t w = 0; w < kWares; ++w) if (p.most[w] > 0) s.stores.push_back({p.name, static_cast<Ware>(w), p.has[w]});
    for (const Job& job : purse.jobs) s.jobs.push_back({job, life.posts[job.from].name, life.posts[job.to].name, std::max(0.0, job.until - life.now)});
    return s;
}

std::string save_text(const Saved& s)
{
    std::string out = "pilot 1\n# Written by the game. It is only a text; whoever changes it cheats nobody but himself.\n";
    out += "guns" + guns_text(s.arms) + "\n";
    if (s.fighter > 0) out += std::format("fighter {}\n", kOwn[s.fighter].name);
    if (!s.sparrow) out += std::format("without {}\n", kOwn[0].name);
    for (size_t i = 0; i < kOwnShips; ++i)
        if (const Parked& p = s.parked[i]; p.his && i != s.fighter) out += std::format("ship {} {} {} {} {} {} {:.3f}{}\n", kOwn[i].name, p.holds, p.racks, p.coils, p.tanks, p.jets, p.fuel, guns_text(p.arms));
    out += std::format("credits {:.2f}\nholds {}\nracks {}\ncoils {}\ntanks {}\njets {}\npower {} {} {}\nfuel {:.3f}\nstanding", s.credits, s.holds, s.racks, s.coils, s.tanks, s.jets, s.power[0], s.power[1], s.power[2], s.fuel);
    for (const double x : s.standing.of) out += std::format(" {:.2f}", x);
    out += std::format("\nat {} {}\n", s.place, s.berth);
    if (s.his) out += std::format("petrel 1 {} {:.2f} {:.3f}\n", s.flies ? 1 : 0, s.owes, s.fuel_other);
    if (!s.his && s.owes > 0) out += std::format("owes {:.2f}\n", s.owes);
    if (s.night > 0) out += std::format("night {}\n", s.night);
    if (s.met > 0) out += std::format("met {}\n", s.met);
    if (s.corvette > 0) out += std::format("corvette {:.0f}\n", s.corvette);
    for (size_t w = 0; w < kWares; ++w) if (s.hold[w] > 0) out += std::format("hold {} {:.3f}\n", kWareNames[w], s.hold[w]);
    for (const Saved::Promise& p : s.jobs)
        out += std::format("job {} {} {} {} {:.3f} {:.0f} {:.0f} {} {} | {} | {} | {}\n", kJobs[static_cast<size_t>(p.job.kind)], p.from, p.to, kWareNames[static_cast<size_t>(p.job.ware)], p.job.tonnes, p.job.pay, p.left, p.job.count, p.job.done, clean(p.job.who), clean(p.job.text), clean(p.job.why));
    for (const Saved::Store& st : s.stores) out += std::format("store {} {} {:.2f}\n", st.post, kWareNames[static_cast<size_t>(st.ware)], st.tonnes);
    return out + "end\n";
}
// book-end: save

std::string save_read(std::string_view text, Saved& out)
{
    Saved s;
    bool begun = false, ended = false;
    for (size_t n = 1; !text.empty(); ++n) {
        if (n > kMostLines) return "it is too long";
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view line = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        if (!line.empty() && line[0] == '#') continue;
        if (!begun) {
            std::string_view rest = line;
            if (word(rest) != "pilot" || word(rest) != "1") return "it is no pilot of ours";
            begun = true;
            continue;
        }
        std::string_view rest = line;
        if (word(rest) == "end") { ended = true; break; }
        if (const std::string wrong = line_read(line, s); !wrong.empty()) return std::format("line {}: {}", n, wrong);
    }
    if (!ended) return "its end is missing";
    // More than fits has never been in any hold.
    double all = 0;
    for (const double t : s.hold) all += t;
    for (const Saved::Promise& p : s.jobs) all += p.job.tonnes;
    if (all > (s.flies ? kCorvetteHold : kOwn[s.fighter].hold + kOwn[s.fighter].hold_more * s.holds) + 1e-3) return "more lies in the hold than there is room";
    out = std::move(s);
    return {};
}

void save_continues(const Saved& s, Journey& j)
{
    j.purse = {};
    j.purse.night = s.night, j.purse.met = static_cast<uint8_t>(s.met), j.purse.credits = std::min(s.credits + s.paid_back, kMostCredits), j.purse.holds = s.holds, j.purse.racks = s.racks, j.purse.coils = s.coils, j.purse.tanks = s.tanks, j.purse.jets = s.jets, j.purse.fighter = s.fighter, j.purse.parked = s.parked, j.purse.arms = arms_like(kOwn[s.fighter].kind, s.arms), j.purse.hold = s.hold, j.purse.corvette = s.his, j.purse.flies = s.flies, j.purse.owes = s.owes, j.purse.fuel_other = s.fuel_other, j.purse.fuel = std::min(s.fuel, tank_room(j.purse));
    for (size_t i = 0; i < kOwnShips; ++i) j.purse.parked[i].arms = arms_like(kOwn[i].kind, s.parked[i].arms);
    j.purse.parked[0].his |= s.sparrow && s.fighter > 0;
    fight_boards(j.fight, flown_kind(j.purse));
    if (Ship* me = world_find(j.fight.world, j.fight.player)) me->power = s.power;
    j.contact.standing = s.standing;
    j.waits = s;
    if (j.traffic.life) save_stations(s, j), j.waits.reset();
}

void save_stations(const Saved& s, Journey& j)
{
    Life& life = *j.traffic.life;
    const auto post = [&](const std::string& name) { return std::ranges::find(life.posts, name, &Post::name); };
    for (const Saved::Store& st : s.stores)
        if (const auto p = post(st.post); p != life.posts.end()) p->has[static_cast<size_t>(st.ware)] = std::min(st.tonnes, p->most[static_cast<size_t>(st.ware)]);
    j.purse.corvette_from = life.now + s.corvette;
    for (const Saved::Promise& p : s.jobs) {
        const auto from = post(p.from), to = post(p.to);
        if (from == life.posts.end() || to == life.posts.end()) continue;       // that station is no more
        Job job = p.job;
        job.from = static_cast<uint32_t>(from - life.posts.begin()), job.to = static_cast<uint32_t>(to - life.posts.begin()), job.until = life.now + p.left;
        j.purse.jobs.push_back(std::move(job));
    }
}

std::string save_write(const std::filesystem::path& file, const Saved& s)
{
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::filesystem::path fresh = file, before = file;
    fresh += ".new", before += ".before";
    {
        std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
        const std::string text = save_text(s);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        out.flush();
        if (!out) return std::format("'{}' cannot be written", path_text(fresh));
    }
    if (std::filesystem::exists(file, error)) std::filesystem::rename(file, before, error);
    std::filesystem::rename(fresh, file, error);
    return error ? std::format("'{}': {}", path_text(file), error.message()) : "";
}

bool save_load(const std::filesystem::path& file, Saved& out, std::string& says)
{
    says.clear();
    std::filesystem::path before = file;
    before += ".before";
    for (const std::filesystem::path& from : {file, before}) {
        std::error_code error;
        std::vector<uint8_t> bytes;
        if (!std::filesystem::exists(from, error)) continue;
        const std::string wrong = !read_file(from, bytes) ? "it cannot be read" : bytes.size() > 1 << 20 ? "it is too large" : save_read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, out);
        if (wrong.empty()) {
            if (from != file) says += "; the one before it is taken";
            return true;
        }
        std::filesystem::path aside = from;
        aside += ".damaged";
        std::filesystem::rename(from, aside, error);
        says += std::format("{}'{}': {}; it is kept as '{}'", says.empty() ? "" : "; ", path_text(from), wrong, path_text(aside));
    }
    return false;
}
