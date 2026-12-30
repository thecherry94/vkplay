#include "game/life/life.h"

#include "game/sim/world.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>

using glm::dvec3;

const TradeNumbers kTradeNumbers[kTrades] = {
    {"shuttle", 16, 125, 14, 4, 22},   {"courier", 22, 165, 18, 12, 18}, {"hauler", 46, 85, 7, 60, 34},  {"freighter", 165, 52, 2.6f, 320, 60},
    {"tanker", 110, 58, 3.2f, 240, 50}, {"miner", 34, 90, 9, 45, 28},     {"liner", 140, 66, 3.5f, 30, 55}, {"patrol", 18, 150, 20, 0, 12},
    {"ferry", 62, 95, 8, 0, 36}, {"yacht", 28, 135, 13, 0, 40},
    {"corvette", 150, 70, 4, 0, 60},
};

namespace {

constexpr double kTick = 10;                   // seconds: so often posts work
constexpr double kTurns = 340;                 // metres before and behind a corner within which a way bends, at most
constexpr double kDigsFor = 95;
constexpr double kAnotherAfter = 150;          // seconds until somebody replaces a craft that is lost,
constexpr double kAnotherCosts = 6;            // and tonnes of parts

constexpr const char* kNames[] = {"Halcyon", "Marrow", "Sundown", "Old Bess", "Perdita", "Low Tide", "Ansel", "Carrow", "Dunlin", "East Wind", "Fallow", "Garnet", "Hollis", "Ironbark", "Juniper", "Kittiwake", "Lantern", "Merrow", "Northway", "Ostler",
                                  "Penrose", "Quill", "Redshank", "Saltmarsh", "Tamar", "Umber", "Vesper", "Whitby", "Yarrow", "Zephyr", "Bramble", "Cordelia", "Dovetail", "Ember", "Foxglove", "Greyling", "Harrow", "Inverness", "Jackdaw", "Kelso"};
constexpr const char* kWings[] = {"Aster", "Bastion", "Halden", "Pell", "Corvid", "Dorn", "Garrison", "Picket"};

double fly_seconds(const TradeNumbers& n, double metres)
{
    // Faster and faster, then even, then slower and slower; a short way has no even part.
    const double v = n.speed, a = n.pull, both = v * v / a;
    return metres >= both ? metres / v + v / a : 2 * std::sqrt(metres / a);
}
// A way in pieces, on each of which the speed grows or falls evenly.
struct Piece {
    double metres, from, to;                   // m/s at both ends
    double seconds() const { return metres <= 0 ? 0 : 2 * metres / std::max(from + to, 1e-9); }
};
constexpr double kTubePulls = 320;             // m/s^2: so hard the highway takes hold of somebody
std::array<Piece, 7> pieces_of(const TradeNumbers& n, const Course& c)
{
    const double all = c.length(), v = n.speed, a = n.pull;
    // Into a lane and out of it one flies as fast as one can.
    if (c.fast_to <= c.fast_from) {
        if (c.from_gate && c.to_gate) return {{{all, v, v}}};
        if (c.from_gate || c.to_gate) {
            const double end = std::min(all, v * v / (2 * a));
            return c.from_gate ? std::array<Piece, 7>{{{all - end, v, v}, {end, v, 0}}} : std::array<Piece, 7>{{{end, 0, v}, {all - end, v, v}}};
        }
        const double top = std::min(v, std::sqrt(all * a)), up = top * top / (2 * a);
        return {{{up, 0, top}, {all - 2 * up, top, top}, {up, top, 0}}};
    }
    const double rest = all - c.fast_to, between = c.fast_to - c.fast_from, in = c.from_gate ? v : std::min(v, std::sqrt(2 * a * c.fast_from)), out = c.to_gate ? v : std::min(v, std::sqrt(2 * a * rest));
    const double top = std::min(kTubeSpeed, std::sqrt(kTubePulls * between + (in * in + out * out) / 2)), up = c.from_gate ? 0 : in * in / (2 * a), down = c.to_gate ? 0 : out * out / (2 * a);
    const double faster = (top * top - in * in) / (2 * kTubePulls), slower = (top * top - out * out) / (2 * kTubePulls);
    return {{{up, 0, in}, {c.fast_from - up, in, in}, {faster, in, top}, {between - faster - slower, top, top}, {slower, top, out}, {rest - down, out, out}, {down, out, 0}}};
}
double fly_seconds(const TradeNumbers& n, const Course& c)
{
    double all = 0;
    for (const Piece& p : pieces_of(n, c)) all += p.seconds();
    return all;
}
// Metres after t seconds of a way, and how fast it is then, and how hard the engines work.
struct Gone {
    double metres, speed, work;
};
Gone gone(const TradeNumbers& n, const Course& c, double t)
{
    double far = 0;
    t = std::max(t, 0.0);
    for (const Piece& p : pieces_of(n, c)) {
        const double takes = p.seconds();
        if (t < takes) {
            const double a = (p.to - p.from) / takes;
            return {far + p.from * t + 0.5 * a * t * t, p.from + a * t, a > 0 ? 1 : a < 0 ? -0.5 : 0.35};
        }
        t -= takes, far += std::max(p.metres, 0.0);
    }
    return {c.length(), 0, 0};
}

// How far a straight piece passes from a place, and where on it.
double passes(const dvec3& a, const dvec3& b, const dvec3& p, dvec3& nearest)
{
    const dvec3 way = b - a;
    const double t = std::clamp(glm::dot(p - a, way) / std::max(glm::dot(way, way), 1e-9), 0.0, 1.0);
    nearest = a + way * t;
    return glm::distance(nearest, p);
}

// Mean of all places of the way between two distances: a corner becomes a bend, and the way has no kink.
dvec3 mean_of(const Course& c, double from, double to)
{
    dvec3 sum = {};
    for (size_t i = std::max<size_t>(1, static_cast<size_t>(std::ranges::lower_bound(c.far, from) - c.far.begin())); i < c.over.size() && c.far[i - 1] < to; ++i) {
        const double a = std::max(from, c.far[i - 1]), b = std::min(to, c.far[i]);
        if (b <= a) continue;
        const double piece = std::max(c.far[i] - c.far[i - 1], 1e-9), middle = (0.5 * (a + b) - c.far[i - 1]) / piece;
        sum += (b - a) * glm::mix(c.over[i - 1], c.over[i], middle);
    }
    return sum / (to - from);
}
dvec3 place_on(const Course& c, double s)
{
    const size_t i = std::clamp<size_t>(static_cast<size_t>(std::ranges::lower_bound(c.far, s) - c.far.begin()), 1, c.far.size() - 1);
    const double piece = std::max(c.far[i] - c.far[i - 1], 1e-9);
    return glm::mix(c.over[i - 1], c.over[i], std::clamp((s - c.far[i - 1]) / piece, 0.0, 1.0));
}

// Half as many metres as are averaged around a place. It shrinks to nothing at both ends, where a craft has to be exactly at the dock.
double averaged(const Course& c, double s, float length)
{
    const double most = kTurns * std::min(1.0, 0.68 + static_cast<double>(length) / 150), left = c.length() - s;
    // Whoever flees is fast from the beginning, and would feel it as a blow when it stops growing. For him it does so little by little; it stays below both distances to the ends.
    if (c.from_gate && c.to_gate) return most * (1 - std::exp(-std::max(s, 0.0) / most)) * (1 - std::exp(-std::max(left, 0.0) / most));
    return std::min({most, s, left});
}
// How hard the hardest bend of a way is: 1 is none at all, and at 0 somebody would turn on the spot. Only what is level of it counts: whoever climbs straight up has no heading, and would spin.
double gentlest(const Course& c, float length)
{
    double least = 1;
    // What bends at a pad does not count: there everybody is slow anyway.
    const double before = c.rises > 0 ? c.rises + 110 : 40, after = c.sinks > 0 ? c.sinks + 110 : 40;
    for (double s = before; s < c.length() - after; s += 40) {
        if (s > c.fast_from + 800 && s < c.fast_to - 800) s = c.fast_to - 800;       // the highway itself bends gently
        const double wide = averaged(c, s, length);
        const dvec3 way = place_on(c, s + wide) - place_on(c, s - wide);
        least = std::min(least, std::hypot(way.x, way.z) / (2 * wide));
    }
    return least;
}

bool is_far(const Post& p) { return p.kind == Post::Kind::Gate; }

// Behind the first ring the lane takes hold of whoever flies in: so many metres after so many seconds. Backwards, it is how somebody comes out.
constexpr double kLaneSeen = 6;                // seconds
double into_lane(double speed, double t) { return speed * t + 45 * t * t * t * t; }
double into_lane_speed(double speed, double t) { return speed + 180 * t * t * t; }

// Somebody in a hurry: his clock goes faster and faster, until it goes `hurry` times as fast.
constexpr double kHurries = 3;                 // seconds
double hurried(double hurry, double t) { return hurry * t - (hurry - 1) * kHurries * (1 - std::exp(-t / kHurries)); }

struct Deal {
    uint32_t seller, buyer;
    Ware ware;
    double tonnes, worth;
};

bool carries(Trade t, Ware w)
{
    switch (t) {
    case Trade::Courier: return w == Ware::Parts || w == Ware::Food;
    case Trade::Hauler: return w != Ware::Parts && w != Ware::Ore;
    case Trade::Freighter: return w != Ware::Fuel && w != Ware::Ice;
    case Trade::Tanker: return w == Ware::Fuel || w == Ware::Ice;
    default: return false;
    }
}

// Where the longest wait for something is, and the most of it lies near.
std::optional<Deal> best_deal(const Life& life, const Craft& c, uint64_t& chance)
{
    std::optional<Deal> best;
    const double hold = kTradeNumbers[static_cast<size_t>(c.trade)].hold, least = std::min(0.35 * hold, 50.0);      // for less nobody starts his engines
    for (uint32_t s = 0; s < life.posts.size(); ++s)
        for (size_t w = 0; w < kWares; ++w) {
            const Post& from = life.posts[s];
            if (!carries(c.trade, static_cast<Ware>(w)) || from.makes[w] <= 0 || from.kind == Post::Kind::Shabby) continue;
            const double there = from.has[w] - 0.1 * from.most[w];           // nobody sells his last
            if (there < least) continue;
            for (uint32_t b = 0; b < life.posts.size(); ++b) {
                const Post& to = life.posts[b];
                if (b == s || to.makes[w] >= 0 || to.kind == Post::Kind::Shabby) continue;
                const double room = to.most[w] - to.has[w] - to.coming[w], tonnes = std::min({hold, there, room});
                if (tonnes < least) continue;
                const double empty = 1 - (to.has[w] + to.coming[w]) / to.most[w], metres = glm::distance(life.posts[c.to].at, from.at) + glm::distance(from.at, to.at);
                const double worth = tonnes * (0.15 + empty * empty) / (metres + 3000) * chance_in(chance, 0.75, 1.25);
                if (!best || worth > best->worth) best = {s, b, static_cast<Ware>(w), tonnes, worth};
            }
        }
    return best;
}

// Who is at a dock, or on his way there, and until when he will need it. Nobody keeps a book: it is asked anew each time, so it is always right.
double dock_free_from(const Life& life, uint32_t post, uint32_t dock, uint32_t but)
{
    double from = -1e300;
    for (const Craft& c : life.craft) {
        if (c.id == but) continue;
        const double stays = c.order == Craft::Order::Digs ? kDigsFor : kTradeNumbers[static_cast<size_t>(c.trade)].stays;
        if (c.to == post && c.dock_to == dock) from = std::max(from, c.order == Craft::Order::Waits ? c.arrives + 12 : c.arrives + 1.4 * stays + 12);
        if (c.from == post && c.dock_from == dock && c.order != Craft::Order::Waits) from = std::max(from, c.leaves + 12);       // it may still be loading
    }
    return from;
}
// When the next one comes to that dock.
double dock_wanted_at(const Life& life, uint32_t post, uint32_t dock, uint32_t but)
{
    double at = 1e300;
    for (const Craft& c : life.craft) if (c.id != but && c.to == post && c.dock_to == dock && c.order != Craft::Order::Waits) at = std::min(at, c.arrives);
    return at;
}
// A dock that is long enough and free when somebody gets there.
std::optional<uint32_t> free_dock(const Life& life, uint32_t post, float length, double when, uint32_t who)
{
    const std::vector<Dock>& docks = life.posts[post].docks;
    const size_t many = is_far(life.posts[post]) ? docks.size() / 2 : docks.size();      // the other half of a gate is where one comes out (posts.cpp)
    const auto first = static_cast<uint32_t>((who * 7 + life.facts.trips) % many);
    for (uint32_t i = 0; i < many; ++i)
        if (const auto d = static_cast<uint32_t>((first + i) % many); docks[d].room >= length && docks[d].room < 6 * length + 60 && static_cast<int>(d) != life.posts[post].guest && dock_free_from(life, post, d, who) <= when) return d;
    return {};
}

// It sets out for another post. False: there is no dock for it, now.
bool sets_out(Life& life, Craft& c, uint32_t to, Craft::Order order)
{
    const TradeNumbers& n = kTradeNumbers[static_cast<size_t>(c.trade)];
    const Post& goal = life.posts[to];
    // When it is there at the earliest: small ones may find a way along the highway.
    const double straight = glm::distance(life.posts[c.to].at, goal.at), sooner = n.length <= kTubeLongest && life.highway.there() ? 1.6 * n.speed / n.pull + straight / kTubeSpeed : 1e300, guess = life.now + std::min(fly_seconds(n, straight), sooner);
    const std::optional<uint32_t> dock = free_dock(life, to, n.length, guess, c.id);
    if (!dock) return false;
    c.from = c.to, c.dock_from = c.dock_to;
    const bool out_of_lane = is_far(life.posts[c.from]);
    if (out_of_lane) if (const auto half = static_cast<uint32_t>(life.posts[c.from].docks.size() / 2); c.dock_from < half) c.dock_from += half;
    c.to = to, c.dock_to = *dock, c.order = order, c.hurry = 1;
    // One in nine of those who are small and fast has something with him that nobody shall see.
    const bool may = c.trade == Trade::Courier || c.trade == Trade::Hauler || c.trade == Trade::Yacht;
    c.hides = may && chance_share(life.chance) < 0.11 ? static_cast<Craft::Hides>(1 + chance_next(life.chance) % 3) : Craft::Hides::Nothing;
    c.course = course_between(life.posts, life.highway, c.from, c.dock_from, c.to, c.dock_to, n.length, life.chance);
    c.course.from_gate = out_of_lane, c.course.to_gate = is_far(goal);
    c.leaves = life.now, c.arrives = life.now + fly_seconds(n, c.course);
    // Nobody is back from another planet at once, and he is seen some seconds before he is there.
    if (out_of_lane) if (const double wait = std::max(c.docked + 3 * kLaneSeen - life.now, kLaneSeen + 1); wait > 0) c.leaves += wait, c.arrives += wait;
    ++life.facts.trips;
    return true;
}

// Which posts a kind of craft goes to that carries no wares.
uint32_t somewhere(Life& life, const Craft& c)
{
    const auto worth = [&](const Post& p) {
        if (p.kind == Post::Kind::Shabby) return 0.0;       // whoever has business there does not talk about it
        switch (c.trade) {
        case Trade::Shuttle: return p.kind == Post::Kind::Field || is_far(p) ? 0.0 : p.kind == Post::Kind::Habitat ? 3.0 : p.kind == Post::Kind::Port ? 3.5 : 1.0;
        case Trade::Ferry: return p.kind == Post::Kind::Field || p.kind == Post::Kind::Depot ? 0.0 : p.kind == Post::Kind::Habitat || p.kind == Post::Kind::Port ? 3.0 : is_far(p) ? 1.6 : 0.8;
        case Trade::Yacht: return p.kind == Post::Kind::Field || p.kind == Post::Kind::Smelter ? 0.1 : p.kind == Post::Kind::Habitat || p.kind == Post::Kind::Port ? 2.0 : is_far(p) ? 1.8 : 1.0;
        case Trade::Liner: return p.kind == Post::Kind::Habitat || is_far(p) ? 2.0 : p.kind == Post::Kind::Port ? 3.0 : 0.0;
        case Trade::Patrol: return p.kind == Post::Kind::Field ? 0.6 : p.kind == Post::Kind::Watch ? 0.7 : 1.0;
        default: return p.kind == Post::Kind::Port ? 1.0 : 0.3;
        }
    };
    double all = 0;
    uint32_t found = c.to;
    for (uint32_t i = 0; i < life.posts.size(); ++i) {
        if (i == c.to) continue;
        const double w = worth(life.posts[i]);
        all += w;
        if (w > 0 && chance_share(life.chance) * all < w) found = i;
    }
    return found;
}

// book-begin: decides
// Somebody has nothing to do any more, and finds something. Where he is, is c.to.
void decides(Life& life, Craft& c)
{
    using Order = Craft::Order;
    const auto waits = [&](double seconds) {
        // As long as nobody else is on his way to this dock. Else he makes room, and flies to wherever there is some.
        if (const double must = dock_wanted_at(life, c.to, c.dock_to, c.id) - 12; life.now + seconds > must) {
            seconds = must - life.now;
            const uint64_t first = chance_next(life.chance);
            for (uint32_t i = 0; seconds < 1 && i < life.posts.size(); ++i)
                if (const auto to = static_cast<uint32_t>((first + i) % life.posts.size()); to != c.to && life.posts[to].kind != Post::Kind::Field && sets_out(life, c, to, c.trade == Trade::Patrol ? Order::Rounds : Order::Fetches)) {
                    c.tonnes = 0, c.then_to = to;
                    return;
                }
            seconds = std::max(seconds, 3.0);
        }
        c.order = Order::Waits, c.leaves = life.now, c.arrives = life.now + seconds, c.tonnes = 0;
    };
    const auto goes_anywhere = [&] {
        const uint32_t to = somewhere(life, c);
        if (to == c.to || !sets_out(life, c, to, c.trade == Trade::Patrol ? Order::Rounds : c.trade == Trade::Shuttle || c.trade == Trade::Liner || c.trade == Trade::Ferry || c.trade == Trade::Yacht ? Order::Brings : Order::Fetches)) waits(12);
        else c.tonnes = 0, c.then_to = c.to;
    };
    switch (c.trade) {
    case Trade::Miner: {
        // Out to the rocks; from there with a full hold to whoever needs what is in them.
        if (life.posts[c.to].kind != Post::Kind::Field) {
            for (uint32_t i = 0; i < life.posts.size(); ++i)
                if (life.posts[i].kind == Post::Kind::Field && sets_out(life, c, i, Order::Digs)) return void(c.tonnes = 0);
            return waits(15);
        }
        std::optional<Deal> best;
        for (const Ware w : {Ware::Ore, Ware::Ice})
            for (uint32_t b = 0; b < life.posts.size(); ++b) {
                Post& to = life.posts[b];
                const auto k = static_cast<size_t>(w);
                if (to.makes[k] >= 0 || is_far(to)) continue;
                const double hold = kTradeNumbers[static_cast<size_t>(c.trade)].hold, room = to.most[k] - to.has[k] - to.coming[k], empty = room / to.most[k];
                if (room >= hold && (!best || empty > best->worth)) best = {c.to, b, w, hold, empty};
            }
        if (!best || !sets_out(life, c, best->buyer, Order::Carries)) return waits(20);
        c.ware = best->ware, c.tonnes = best->tonnes, life.posts[c.to].coming[static_cast<size_t>(c.ware)] += c.tonnes;
        return;
    }
    case Trade::Courier: case Trade::Hauler: case Trade::Freighter: case Trade::Tanker: {
        const std::optional<Deal> deal = best_deal(life, c, life.chance);
        if (!deal) return chance_share(life.chance) < 0.25 && life.now > 60 ? goes_anywhere() : waits(chance_in(life.chance, 15, 40));
        const auto w = static_cast<size_t>(deal->ware);
        // What is agreed on is put aside at once, or ten would come for the same forty tonnes.
        if (!sets_out(life, c, deal->seller == c.to ? deal->buyer : deal->seller, deal->seller == c.to ? Order::Carries : Order::Fetches)) return waits(12);
        c.ware = deal->ware, c.tonnes = deal->tonnes, c.then_to = deal->buyer;
        life.posts[deal->seller].has[w] -= deal->tonnes, life.posts[deal->buyer].coming[w] += deal->tonnes;
        return;
    }
    default: return goes_anywhere();
    }
}
// book-end: decides

// Its order, or its wait, is at an end.
void ended(Life& life, Craft& c)
{
    using Order = Craft::Order;
    const TradeNumbers& n = kTradeNumbers[static_cast<size_t>(c.trade)];
    const auto w = static_cast<size_t>(c.ware);
    if (c.order != Order::Waits && c.leaves < c.arrives) c.docked = c.arrives;
    if (c.gone) return craft_lost(life, c.id);
    switch (c.order) {
    case Order::Runs:                          // through the lane, and never seen again
        c.order = Order::Waits, c.leaves = life.now, c.arrives = life.now + kLaneSeen, c.gone = true;
        return;
    case Order::Waits: return decides(life, c);
    case Order::Fetches:
        if (c.tonnes > 0) {                    // it is loaded, and goes on with that
            c.order = Order::Waits;
            const double tonnes = c.tonnes;
            const uint32_t buyer = c.then_to;
            const double loads = std::clamp(dock_wanted_at(life, c.to, c.dock_to, c.id) - 12 - life.now, 0.5 * n.stays, static_cast<double>(n.stays));       // as long as nobody else waits for the dock, but it has to turn round
            if (sets_out(life, c, buyer, Order::Carries)) {
                // The time at the dock belongs to the way.
                c.leaves += loads, c.arrives += loads, c.tonnes = tonnes;
                return;
            }
            if (dock_wanted_at(life, c.to, c.dock_to, c.id) > life.now + 24) {
                c.order = Order::Fetches, c.arrives = life.now + 10, c.leaves = life.now + 1e9;       // no dock there: a little later. leaves > arrives: it stands
                return;
            }
            // And here he cannot stay either: the deal is off.
            life.posts[c.to].has[w] += tonnes, life.posts[buyer].coming[w] = std::max(0.0, life.posts[buyer].coming[w] - tonnes);
            c.order = Order::Waits, c.tonnes = 0, c.leaves = life.now, c.arrives = life.now + 0.6 * n.stays;
            return;
        }
        break;
    case Order::Carries: {
        Post& post = life.posts[c.to];
        post.coming[w] = std::max(0.0, post.coming[w] - c.tonnes), post.has[w] = std::min(post.most[w], post.has[w] + c.tonnes);
        life.facts.carried[w] += c.tonnes;
        break;
    }
    case Order::Digs:
        c.order = Order::Waits, c.leaves = life.now, c.arrives = life.now + kDigsFor;
        return;
    case Order::Rounds: case Order::Brings: break;
    }
    c.order = Order::Waits, c.tonnes = 0, c.leaves = life.now, c.arrives = life.now + n.stays * chance_in(life.chance, 0.8, 1.4);
}

void posts_work(Life& life)
{
    for (Post& p : life.posts) {
        double part = 1;
        bool any = false;
        for (size_t w = 0; w < kWares; ++w) {
            const double tonnes = p.makes[w] * kTick / 3600;
            if (tonnes < 0) part = std::min(part, p.has[w] / -tonnes), any = true;
            if (tonnes > 0) part = std::min(part, (p.most[w] - p.has[w]) / tonnes), any = true;
        }
        if (!any) continue;
        part = std::clamp(part, 0.0, 1.0);
        for (size_t w = 0; w < kWares; ++w) p.has[w] = std::clamp(p.has[w] + part * p.makes[w] * kTick / 3600, 0.0, std::max(p.most[w], p.has[w]));
        p.works += (part - p.works) * 0.04;
    }
}

Craft& comes(Life& life, Trade trade, Owner owner, uint32_t post)
{
    Craft c;
    c.id = life.next_id++, c.trade = trade, c.owner = owner;
    c.name = std::format("{} {}", kNames[chance_next(life.chance) % std::size(kNames)], 1 + chance_next(life.chance) % 99);
    c.from = c.to = post, c.then_to = post;
    c.dock_from = c.dock_to = free_dock(life, post, kTradeNumbers[static_cast<size_t>(trade)].length, life.now, c.id).value_or(static_cast<uint32_t>(chance_next(life.chance) % life.posts[post].docks.size()));
    c.leaves = life.now, c.arrives = life.now;
    return life.craft.emplace_back(std::move(c));
}
Owner owner_of(Trade t, uint64_t& chance)
{
    if (t == Trade::Patrol) return Owner::Watch;
    if (t == Trade::Miner) return Owner::Miners;
    if (t == Trade::Yacht) return Owner::Private;
    if (t == Trade::Shuttle || t == Trade::Liner || t == Trade::Ferry) return Owner::Port;
    return chance_share(chance) < 0.6 ? Owner::Guild : chance_share(chance) < 0.5 ? Owner::Port : Owner::Miners;
}

void joins(Life& life, int beat, uint32_t slot, double when)
{
    const Beat& b = life.beats[static_cast<size_t>(beat)];
    const auto watch = std::ranges::find(life.posts, Post::Kind::Watch, &Post::kind);
    Craft c;
    c.id = life.next_id++, c.trade = slot == 0 ? b.leads : Trade::Patrol, c.owner = b.owner, c.order = Craft::Order::Rounds;
    // They have the name of their group, and a number.
    c.name = std::format("{} {}-{}", kWings[static_cast<size_t>(beat) % std::size(kWings)], beat + 1, slot + 1);
    c.from = c.to = c.then_to = watch == life.posts.end() ? 0 : static_cast<uint32_t>(watch - life.posts.begin());
    c.dock_from = c.dock_to = UINT32_MAX, c.leaves = when, c.arrives = 1e300, c.beat = beat, c.slot = slot, c.joined = when;
    life.craft.push_back(std::move(c));
}

void another_comes(Life& life)
{
    for (auto it = life.missing.begin(); it != life.missing.end();) {
        if (it->again > life.now) { ++it; continue; }
        // It is built elsewhere and comes through a gate, but the port has to pay for it with parts.
        const auto port = std::ranges::find(life.posts, Post::Kind::Port, &Post::kind);
        std::vector<uint32_t> gates;
        for (uint32_t i = 0; i < life.posts.size(); ++i) if (is_far(life.posts[i])) gates.push_back(i);
        double& parts = port->has[static_cast<size_t>(Ware::Parts)];
        if (parts < kAnotherCosts) {
            it->again = life.now + 60, ++it;
            continue;
        }
        parts -= kAnotherCosts;
        if (it->beat >= 0) {
            joins(life, it->beat, it->slot, life.now);
            it = life.missing.erase(it);
            continue;
        }
        comes(life, it->trade, it->owner, gates.empty() ? static_cast<uint32_t>(port - life.posts.begin()) : gates[chance_next(life.chance) % gates.size()]);
        it = life.missing.erase(it);
    }
}

}   // namespace

namespace {
// Whatever stands in the way is passed at some distance: a corner beside it, and then once more, for what stands beside that.
void goes_round(const std::vector<Post>& posts, std::vector<dvec3>& all)
{
    for (int round = 0; round < 40; ++round) {
        bool clear = true;
        for (size_t i = 1; i < all.size() && clear; ++i)
            for (const Post& p : posts) {
                dvec3 nearest;
                // At its own post a craft begins and ends closer than that: there it just does not go deeper in.
                const double least = p.keeps_away, need = std::min(least, 0.92 * std::min(glm::distance(all[i - 1], p.at), glm::distance(all[i], p.at)));
                if (least <= 0 || passes(all[i - 1], all[i], p.at, nearest) >= need) continue;
                // Halfway round it: between both ends as seen from its middle. So half a turn takes three corners, and never more.
                dvec3 off = glm::normalize(all[i - 1] - p.at) + glm::normalize(all[i] - p.at);
                off.y *= 0.3;                      // rather beside it than over it: nobody likes to stand on his nose
                if (glm::length(off) < 0.1) off = glm::cross(all[i] - all[i - 1], dvec3(0.3, 1, 0.1));
                all.insert(all.begin() + static_cast<ptrdiff_t>(i), p.at + glm::normalize(off) * (least * 1.22 + 60));
                clear = false;
                break;
            }
        if (clear) break;
    }
}

// Which part of the highway shortens the time between two places, if any does.
struct ByTube {
    size_t which;
    double from, metres;
};
std::optional<ByTube> by_tube(const Highway& h, const dvec3& out, const dvec3& in)
{
    std::optional<ByTube> best;
    double least = glm::distance(out, in) - 2500;                          // metres at the speed of the engines
    for (size_t i = 0; i < 2 && h.there(); ++i) {
        const Tube& t = h.tubes[i];
        const TubeNear a = tube_near(t, out), b = tube_near(t, in);
        // It swings in and out at a slant.
        const double from = a.along + std::max(700.0, 1.1 * a.away), to = b.along - std::max(700.0, 1.1 * b.away), all = t.length();
        double metres = std::fmod(to - from, all);
        if (metres < 0) metres += all;
        if (metres < 4500 || metres > 0.8 * all) continue;
        if (const double as_if = 1.5 * (a.away + b.away) + 1400 + 0.09 * metres; as_if < least) least = as_if, best = {i, from, metres};
    }
    return best;
}

Course course_once(const std::vector<Post>& posts, const Highway& highway, uint32_t from, uint32_t dock_from, uint32_t to, uint32_t dock_to, float length, uint64_t& chance)
{
    const double straight = 220 + 2.2 * static_cast<double>(length);      // metres straight out of a dock, before anybody turns
    const Dock &a = posts[from].docks[dock_from], &b = posts[to].docks[dock_to];
    // Out of a hall it has to be twice as far as to its mouth, since a bend begins half its width before the corner.
    // From a pad on a wall one rises first, into a lane of one's own.
    const dvec3 over_a = a.at + a.up * static_cast<double>(a.lift), over_b = b.at + b.up * static_cast<double>(b.lift);
    const dvec3 out = over_a + a.out * std::max(straight, static_cast<double>(a.clear)), in = over_b + b.out * std::max(straight, static_cast<double>(b.clear));
    // Everybody keeps to his right, and not on the same line: whoever comes back passes on the other side.
    const dvec3 way = in - out, side = glm::cross(way, dvec3(0, 1, 0)), right = glm::length(side) > 1 ? glm::normalize(side) : dvec3(1, 0, 0);
    const dvec3 aside = right * chance_in(chance, 45, 130) + dvec3(0, chance_in(chance, -70, 70), 0);
    std::vector<dvec3> all = {out, out + way * 0.12 + aside, in - way * 0.12 + aside, in};
    for (size_t i = 1; i <= 2; ++i)
        for (const Post& p : posts) if (const double away = glm::distance(all[i], p.at); away < 1.15 * p.keeps_away) all[i] = p.at + (away > 1 ? (all[i] - p.at) / away : dvec3(0, 1, 0)) * (1.2 * p.keeps_away);
    size_t first = 0, last = 0;                // of `all`: from the one to the other it goes along the highway
    if (const std::optional<ByTube> tube = length <= kTubeLongest ? by_tube(highway, out, in) : std::nullopt) {
        const Tube& t = highway.tubes[tube->which];
        const double high = chance_in(chance, -50, 50), right_of = chance_in(chance, -50, 50);
        std::vector<dvec3> along;
        const int steps = std::max(2, static_cast<int>(tube->metres / 380));
        for (int i = 0; i <= steps; ++i) {
            const double at = tube->from + tube->metres * i / steps;
            dvec3 r, u;
            tube_sides(t, at, r, u);
            along.push_back(tube_at(t, at) + r * right_of + u * high);
        }
        std::vector<dvec3> to_it = {out, along.front()}, from_it = {along.back(), in};
        goes_round(posts, to_it), goes_round(posts, from_it);
        all = to_it;
        first = all.size();
        all.insert(all.end(), along.begin() + 1, along.end());
        last = all.size();
        all.insert(all.end(), from_it.begin() + 1, from_it.end());
    } else goes_round(posts, all);
    all.insert(all.begin(), over_a), all.push_back(over_b);                    // so `first` and `last` count from here now
    // Nobody turns on the spot: whoever has to go back flies a loop. Of many places for one more corner, before the sharp one or behind it, that is taken which leaves the gentlest bends.
    const auto bend = [](const dvec3& a, const dvec3& b, const dvec3& c) { return -glm::dot(glm::normalize(b - a), glm::normalize(c - b)); };      // -1: straight on, 1: back
    const double loop = (520.0 + 5 * static_cast<double>(length)) * chance_in(chance, 1, 1.7);
    for (int round = 0; round < 12; ++round) {
        size_t sharp = 0;
        double worst = 0.3;                    // 107 degrees
        for (size_t i = 1; i + 1 < all.size(); ++i) if (const double w = bend(all[i - 1], all[i], all[i + 1]); w > worst) worst = w, sharp = i;
        if (!sharp) break;
        double best = 1e9;
        size_t before = 0;
        dvec3 corner = {};
        for (size_t at = sharp; at <= sharp + 1; ++at) {                   // the new one stands before all[at]
            if (at == 1 || at + 1 == all.size() || (at > first && at < last)) continue;      // out of a dock and into one it goes straight, and nobody leaves the highway for a loop
            for (int k = 0; k < 48; ++k) {
                const double turn = k % 16 * 0.392699, up = (k / 16 - 1) * 0.35;
                const dvec3 p = all[sharp] + dvec3(std::cos(turn), up, std::sin(turn)) * loop;
                double score = std::max({bend(all[at - 2], all[at - 1], p), bend(all[at - 1], p, all[at]), bend(p, all[at], all[at + 1])}) + 0.05 * std::abs(up);
                for (const Post& o : posts) {
                    dvec3 nearest;
                    const double room = std::min({o.keeps_away, 0.92 * glm::distance(all[sharp], o.at)});
                    if (room > 0 && std::min(passes(all[at - 1], p, o.at, nearest), passes(p, all[at], o.at, nearest)) < room) score += 1;
                }
                if (score < best) best = score, before = at, corner = p;
            }
        }
        if (!before) break;
        all.insert(all.begin() + static_cast<ptrdiff_t>(before), corner);
        if (last > 0 && before <= first) ++first, ++last;
    }
    if (a.lift > 0) all.insert(all.begin(), a.at), first += last > 0, last += last > 0;
    if (b.lift > 0) all.push_back(b.at);
    Course c;
    c.rises = a.lift, c.sinks = b.lift;
    for (size_t i = 0; i < all.size(); ++i) {
        const dvec3& p = all[i];
        if (c.over.empty() || glm::distance(c.over.back(), p) >= 0.5) c.far.push_back(c.over.empty() ? 0 : c.far.back() + glm::distance(c.over.back(), p)), c.over.push_back(p);
        if (last > 0 && i == first) c.fast_from = c.far.back();
        if (last > 0 && i == last) c.fast_to = c.far.back();
    }
    return c;
}
}   // namespace

// book-begin: course
Course course_between(const std::vector<Post>& posts, const Highway& highway, uint32_t from, uint32_t dock_from, uint32_t to, uint32_t dock_to, float length, uint64_t& chance)
{
    // Corners that are close together can add up to a turn on the spot. Then it looks for another way, by chance, and takes the best of a few.
    Course best;
    double how = -1;
    for (int i = 0; i < (how < 0.36 ? 80 : 20) && how < 0.42; ++i) {
        Course c = course_once(posts, highway, from, dock_from, to, dock_to, length, chance);
        if (const double g = gentlest(c, length); g > how) how = g, best = std::move(c);
    }
    return best;
}
// book-end: course

Life life_begin(std::vector<Post> posts, const Fleet& fleet, uint64_t seed, Highway highway, std::vector<Beat> beats)
{
    constexpr double kBefore = 1500;            // seconds that it has been going on when somebody comes: then everybody is somewhere on his way
    Life life;
    life.now = life.next_tick = -kBefore;
    life.posts = std::move(posts), life.highway = std::move(highway), life.beats = std::move(beats), life.chance = seed * 0x9E3779B97F4A7C15ull + 5;
    // Stores half full, more or less, or everybody would do the same thing first.
    for (Post& p : life.posts) for (size_t w = 0; w < kWares; ++w) p.has[w] = p.most[w] * chance_in(life.chance, 0.25, 0.75);
    std::vector<uint32_t> homes;
    for (uint32_t i = 0; i < life.posts.size(); ++i) if (!life.posts[i].docks.empty() && life.posts[i].kind != Post::Kind::Field && life.posts[i].kind != Post::Kind::Shabby) homes.push_back(i);
    if (homes.empty()) return life;
    for (size_t b = 0; b < life.beats.size(); ++b) for (uint32_t i = 0; i < life.beats[b].ships; ++i) joins(life, static_cast<int>(b), i, -1e6);
    // One after the other, each where a dock is free: there are more craft than docks, since most of them are always under way.
    std::vector<Trade> all;
    for (size_t t = 0; t < kTrades; ++t) all.insert(all.end(), fleet[t], static_cast<Trade>(t));
    for (size_t i = all.size(); i > 1; --i) std::swap(all[i - 1], all[chance_next(life.chance) % i]);
    for (size_t i = 0; i < all.size(); ++i) {
        life_until(life, -kBefore + 0.7 * kBefore * static_cast<double>(i) / static_cast<double>(all.size()));
        uint32_t home = homes[chance_next(life.chance) % homes.size()];
        const float length = kTradeNumbers[static_cast<size_t>(all[i])].length;
        for (size_t k = 0; k < homes.size() && !free_dock(life, home, length, life.now, 0); ++k) home = homes[chance_next(life.chance) % homes.size()];
        comes(life, all[i], owner_of(all[i], life.chance), home);
    }
    life_until(life, 0);
    life.facts = {};
    return life;
}

void life_until(Life& life, double seconds)
{
    while (true) {
        // Whatever comes first: somebody has arrived, or the posts work.
        Craft* first = nullptr;
        for (Craft& c : life.craft) if (!first || c.arrives < first->arrives || (c.arrives == first->arrives && c.id < first->id)) first = &c;
        const double next = std::min(first ? first->arrives : 1e300, life.next_tick);
        if (next > seconds) break;
        life.now = std::max(life.now, next);
        if (first && first->arrives <= life.next_tick) ended(life, *first);
        else posts_work(life), another_comes(life), life.next_tick += kTick;
    }
    life.now = std::max(life.now, seconds);
}

Flown craft_at(const Life& life, const Craft& c, double seconds)
{
    const TradeNumbers& n = kTradeNumbers[static_cast<size_t>(c.trade)];
    // Its back stays up, however steep the way is: it only lifts its nose so far.
    const auto looks = [](const dvec3& way) {
        const double level = std::max(std::hypot(way.x, way.z), 1e-6);
        return glm::quatLookAt(glm::normalize(dvec3(way.x, std::clamp(way.y, -1.6 * level, 1.6 * level), way.z)), dvec3(0, 1, 0));
    };
    if (c.beat >= 0) {
        // In formation: each has his place beside and behind the first one, in whose frame it is counted, so that all of them turn together. Whoever is new comes from behind.
        const Beat& b = life.beats[static_cast<size_t>(c.beat)];
        const double along = b.ahead + b.speed * seconds, side = c.slot % 2 ? 1 : -1, row = (c.slot + 1) / 2;
        const auto id = static_cast<double>(c.id);
        dvec3 right, up;
        tube_sides(b.way, along, right, up);
        const dvec3 ahead = tube_ahead(b.way, along), turns = tube_ahead(b.way, along + 260) - tube_ahead(b.way, along - 260), leans = glm::normalize(up + 2.2 * glm::dot(turns, right) * right);
        const double wide = b.leads == Trade::Frigate ? 82 : 40;
        const double back = 0.8 * wide * row + 7000 * std::exp(-std::max(0.0, seconds - c.joined) / 9);
        const dvec3 at = tube_at(b.way, along) + right * (side * wide * row + 1.6 * std::sin(0.31 * seconds + id)) + up * (3 * row + 1.3 * std::sin(0.43 * seconds + 2 * id)) - ahead * back;
        return {.at = at, .speed = ahead * b.speed, .facing = glm::quatLookAt(ahead, leans), .work = 0.45f};
    }
    const bool flies = c.order != Craft::Order::Waits && !c.course.over.empty() && c.leaves < c.arrives;
    if (!flies || seconds < c.leaves) {
        const Post& post = life.posts[flies ? c.from : c.to];
        const Dock& d = post.docks[flies ? c.dock_from : c.dock_to];
        if (is_far(post)) {
            // It has just flown in, or comes out at once. In between it is at another planet.
            const double soon = c.leaves - seconds, since = seconds - c.docked;
            if (flies && soon <= kLaneSeen) return {.at = d.at - d.out * into_lane(n.speed, soon), .speed = d.out * into_lane_speed(n.speed, soon), .facing = looks(d.out), .work = 0.2f, .docked = true, .in_lane = true};
            if (since >= 0 && since <= kLaneSeen) {
                const Dock& in = post.docks[c.dock_to < post.docks.size() / 2 && !flies ? c.dock_to : c.dock_from % (post.docks.size() / 2)];
                return {.at = in.at - in.out * into_lane(n.speed, since), .speed = -in.out * into_lane_speed(n.speed, since), .facing = looks(-in.out), .work = 1, .docked = true, .in_lane = true};
            }
            return {d.at, {}, looks(d.out), 0, true};
        }
        // It has come in with its nose ahead and goes out with its nose ahead: in between it turns round, slowly.
        const double turned = glm::smoothstep(0.15, 0.75, std::clamp((seconds - c.docked) / (0.45 * n.stays), 0.0, 1.0));         // nobody leaves before half of the usual time
        const glm::dquat in = d.lift > 0 ? glm::quatLookAt(-d.out, d.up) : looks(-d.out);
        return {d.at, {}, glm::normalize(in * glm::angleAxis(turned * 3.14159265358979, dvec3(0, 1, 0))), 0, true};
    }
    const double all = c.course.length();
    const double since = seconds - c.leaves;
    Gone g = gone(n, c.course, hurried(c.hurry, since));
    g.speed *= c.hurry - (c.hurry - 1) * std::exp(-since / kHurries);
    const double wide = averaged(c.course, g.metres, n.length);       // a mean over some metres before and behind it
    // Over a pad on a wall it keeps the nose where the way out is, and its back away from the wall; farther out it turns upright, little by little.
    const auto beside_pad = [&](glm::dquat& facing, uint32_t post, uint32_t dock, double metres, double nose) {
        const Dock& d = life.posts[post].docks[dock];
        if (!(d.lift > 0) || metres > d.lift + 260) return;
        const double leans = 1 - glm::smoothstep(0.0, 1.0, std::clamp((metres - d.lift - 20) / 240, 0.0, 1.0));
        // Nose and back each for themselves: between two attitudes that are nearly opposite there is no shortest way that stays the same.
        const dvec3 ahead = glm::normalize(glm::mix(facing * dvec3(0, 0, -1), d.out * nose, leans)), back = glm::normalize(glm::mix(facing * dvec3(0, 1, 0), d.up, leans));
        facing = glm::quatLookAt(ahead, glm::normalize(back - ahead * glm::dot(ahead, back)));
    };
    const auto beside_pads = [&](glm::dquat& facing) {
        if (c.course.rises > 0) beside_pad(facing, c.from, c.dock_from, g.metres, 1);
        if (c.course.sinks > 0) beside_pad(facing, c.to, c.dock_to, all - g.metres, -1);
    };
    if (wide < 0.5) {
        const dvec3 way = glm::normalize(place_on(c.course, std::min(all, g.metres + 1)) - place_on(c.course, std::max(0.0, g.metres - 1)));
        glm::dquat facing = looks(way);
        beside_pads(facing);
        return {place_on(c.course, g.metres), way * g.speed, facing, static_cast<float>(g.work), false};
    }
    const auto chord = [&](double metres) { return (place_on(c.course, metres + wide) - place_on(c.course, metres - wide)) / (2 * wide); };
    const dvec3 way = chord(g.metres);
    glm::dquat facing = looks(glm::normalize(way + dvec3(0, 1e-9, 0)));
    // book-begin: past-the-vertical
    // Whoever climbs steeply passes close by the vertical, and there the direction over ground turns round within no time. So a steep one takes the mean of where he will look and has looked, a second before and after.
    const double level = std::hypot(way.x, way.z) / std::max(glm::length(way), 1e-9), steep = glm::smoothstep(0.0, 1.0, std::clamp((0.9 - level) / 0.35, 0.0, 1.0));
    if (steep > 0) {
        constexpr int kLooks = 9;
        const double apart = steep * 1.3 * std::max(g.speed, 20.0) / kLooks;
        const auto over_ground = [&](double metres) { const dvec3 d = chord(metres); return std::atan2(d.x, d.z); };
        const double here = std::atan2(way.x, way.z);
        double sum = 0, weights = 0;
        for (const int side : {-1, 1}) {
            double last = here, turned = 0;
            for (int i = 1; i <= kLooks; ++i) {
                const double next = over_ground(std::clamp(g.metres + side * i * apart, 0.0, all));
                turned += std::remainder(next - last, 2 * 3.14159265358979), last = next;
                const double weight = 1 - static_cast<double>(i) / (kLooks + 1);
                sum += weight * turned, weights += weight;
            }
        }
        facing = glm::angleAxis(sum / (weights + 1), dvec3(0, 1, 0)) * facing;
    }
    // book-end: past-the-vertical
    beside_pads(facing);
    const auto stands = [&](double when) {
        const Gone at = gone(n, c.course, hurried(c.hurry, when - c.leaves));
        const double half = averaged(c.course, at.metres, n.length);
        return half < 0.5 ? place_on(c.course, at.metres) : mean_of(c.course, at.metres - half, at.metres + half);
    };
    // For whoever flees one asks how fast he is, and does not work it out: he begins in the middle of a way, and there the mean itself grows.
    const double before = std::max(c.leaves, seconds - 0.004), after = std::max(std::min(c.arrives, seconds + 0.004), before + 0.004);
    const dvec3 speed = c.order == Craft::Order::Runs ? (stands(after) - stands(before)) / (after - before) : way * g.speed;
    return {mean_of(c.course, g.metres - wide, g.metres + wide), speed, facing, static_cast<float>(g.work), false, g.metres > c.course.fast_from && g.metres < c.course.fast_to};
}

void craft_runs(Life& life, uint32_t id, const dvec3& speed)
{
    const auto c = std::ranges::find(life.craft, id, &Craft::id);
    if (c == life.craft.end() || c->beat >= 0) return;
    const Flown f = craft_at(life, *c, life.now);
    std::optional<uint32_t> gate;
    for (uint32_t i = 0; i < life.posts.size(); ++i) if (is_far(life.posts[i]) && (!gate || glm::distance(life.posts[i].at, f.at) < glm::distance(life.posts[*gate].at, f.at))) gate = i;
    // From inside a hall there is only one way, and it is not the one he would take.
    const bool in_port = std::ranges::any_of(life.posts, [&](const Post& p) { return p.kind == Post::Kind::Port && glm::distance(p.at, f.at) < p.keeps_away + 250; });
    if (!gate || f.docked || f.carried || in_port) return;
    // What was agreed on does not come, and what waits for it lies there again.
    if (c->tonnes > 0) {
        const auto w = static_cast<size_t>(c->ware);
        Post& waits = life.posts[c->order == Craft::Order::Fetches ? c->then_to : c->to];
        waits.coming[w] = std::max(0.0, waits.coming[w] - c->tonnes);
        if (c->order == Craft::Order::Fetches) life.posts[c->to].has[w] += c->tonnes, c->tonnes = 0;
    }
    const TradeNumbers& n = kTradeNumbers[static_cast<size_t>(c->trade)];
    c->order = Craft::Order::Runs, c->from = c->to, c->to = *gate, c->dock_to = c->id % static_cast<uint32_t>(life.posts[*gate].docks.size() / 2);
    const Dock& in = life.posts[*gate].docks[c->dock_to];
    const dvec3 ahead = glm::length(speed) > 1 ? glm::normalize(speed) : f.facing * dvec3(0, 0, -1);
    std::vector<dvec3> way = {f.at + ahead * 350.0, in.at + in.out * 700.0};
    goes_round(life.posts, way);
    way.insert(way.begin(), f.at), way.push_back(in.at);
    Course course;
    for (const dvec3& p : way) course.far.push_back(course.over.empty() ? 0 : course.far.back() + glm::distance(course.over.back(), p)), course.over.push_back(p);
    course.from_gate = course.to_gate = true;       // it neither starts from rest nor stops
    c->course = std::move(course), c->leaves = life.now, c->hurry = std::clamp(215.0 / static_cast<double>(n.speed), 1.2, 2.6);
    // When his faster clock says that he is there.
    const double takes = fly_seconds(n, c->course);
    double low = 0, high = takes;
    for (int i = 0; i < 50; ++i) (hurried(c->hurry, (low + high) / 2) < takes ? low : high) = (low + high) / 2;
    c->arrives = life.now + high;
}

Course course_along(const std::vector<dvec3>& over)
{
    Course c;
    for (const dvec3& p : over)
        if (c.over.empty() || glm::distance(c.over.back(), p) > 0.5) c.far.push_back(c.over.empty() ? 0 : c.far.back() + glm::distance(c.over.back(), p)), c.over.push_back(p);
    return c;
}
double course_seconds(const Course& c, const TradeNumbers& n) { return fly_seconds(n, c); }
Flown course_at(const Course& c, const TradeNumbers& n, double seconds)
{
    const Gone g = gone(n, c, seconds);
    const double wide = averaged(c, g.metres, n.length);
    const dvec3 way = wide < 0.5 ? place_on(c, std::min(c.length(), g.metres + 1)) - place_on(c, std::max(0.0, g.metres - 1)) : place_on(c, g.metres + wide) - place_on(c, g.metres - wide), ahead = glm::normalize(way + dvec3(0, 0, 1e-9));
    return {.at = wide < 0.5 ? place_on(c, g.metres) : mean_of(c, g.metres - wide, g.metres + wide), .speed = ahead * g.speed, .facing = glm::quatLookAt(ahead, std::abs(ahead.y) < 0.98 ? dvec3(0, 1, 0) : dvec3(1, 0, 0)), .work = static_cast<float>(g.work)};
}
void course_goes_round(const std::vector<Post>& posts, std::vector<dvec3>& over) { goes_round(posts, over); }

const Craft* craft_find(const Life& life, uint32_t id)
{
    const auto found = std::ranges::find(life.craft, id, &Craft::id);
    return found == life.craft.end() ? nullptr : &*found;
}

void craft_lost(Life& life, uint32_t id)
{
    const auto c = std::ranges::find(life.craft, id, &Craft::id);
    if (c == life.craft.end()) return;
    const auto w = static_cast<size_t>(c->ware);
    if (c->tonnes > 0) {
        Post& waits = life.posts[c->order == Craft::Order::Fetches ? c->then_to : c->to];
        waits.coming[w] = std::max(0.0, waits.coming[w] - c->tonnes);
        if (c->order == Craft::Order::Fetches) life.posts[c->to].has[w] += c->tonnes;     // it had not been fetched yet
    }
    life.missing.push_back({c->trade, c->owner, life.now + kAnotherAfter * chance_in(life.chance, 0.7, 1.6), c->beat, c->slot});
    life.craft.erase(c);
    ++life.facts.lost;
}

std::string craft_says(const Life& life, const Craft& c)
{
    using Order = Craft::Order;
    const std::string &from = life.posts[c.from].name, &to = life.posts[c.to].name;
    switch (c.order) {
    case Order::Waits: return life.posts[c.to].kind == Post::Kind::Field ? "digging" : std::format("at {}", to);
    case Order::Carries: return std::format("{:.0f} t {}, {} to {}", c.tonnes, kWareNames[static_cast<size_t>(c.ware)], from, to);
    case Order::Fetches: return c.tonnes > 0 ? std::format("empty, fetches {} at {}", kWareNames[static_cast<size_t>(c.ware)], to) : std::format("empty, to {}", to);
    case Order::Digs: return "empty, to the rocks";
    case Order::Runs: return "runs for the lane";
    case Order::Rounds: return c.beat >= 0 ? std::format("on patrol, {} of {}", c.slot + 1, life.beats[static_cast<size_t>(c.beat)].ships) : std::format("on patrol, towards {}", to);
    case Order::Brings: return std::format("{}{} to {}", c.trade == Trade::Yacht ? "" : "passengers, ", from, to);
    }
    return {};
}
