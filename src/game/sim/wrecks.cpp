#include "game/sim/wrecks.h"

#include "game/sim/tuning.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <utility>
#include <vector>

using glm::dvec3;

namespace {

constexpr auto kDt = static_cast<float>(kStep);

void bursts_at(std::vector<Event>& events, const Wreck& w, const dvec3& at, float size) { events.push_back({.what = Event::What::Explosion, .other = w.id, .from = at, .at = at, .strength = size}); }

// The eight pieces of this wreck, each where it was in the ship, on its way outwards.
void falls_apart(World& world, const Wreck& w, double length, const Tuning& tuning)
{
    const std::array<glm::vec3, 8>& at = tuning.hulls.pieces[static_cast<size_t>(wreck_hull(w.kind, w.side))];
    const double spreads = flies(w.kind) ? 1 : std::max(1.0, length / 24);       // a freighter is larger than the hull whose pieces stand for its own
    for (uint32_t i = 0; i < at.size(); ++i) {
        Wreck p;
        const dvec3 off = w.facing * dvec3(at[i]) * spreads, any = chance_ball(world.chance), out = glm::length(off) > 0.1 ? glm::normalize(off) : any;
        p.id = world.next_id++, p.kind = w.kind, p.side = w.side, p.shape = i, p.of = w.of;
        p.place = w.place + off, p.speed = w.speed + out * chance_in(world.chance, 9, 26) + any * 8.0;
        p.facing = w.facing, p.spin = chance_ball(world.chance) * 3.2;
        p.size = static_cast<float>(length * chance_in(world.chance, 0.15, 0.4)), p.left = static_cast<float>(chance_in(world.chance, 15, 40));
        world.wrecks.push_back(p);
    }
}

// Several pieces that go on as one: `mine` says which of them.
template <class Mine>
void hang_together(World& world, const Wreck& w, std::span<const dvec3> at, const Mine& mine, const dvec3& speed, const dvec3& wild, float fuse, float size)
{
    dvec3 middle = {};
    int many = 0;
    for (size_t i = 0; i < at.size(); ++i) if (mine(i)) middle += at[i], ++many;
    if (many == 0) return;
    middle /= many;
    const uint32_t group = world.next_id++;
    bool leads = true;
    for (size_t i = 0; i < at.size(); ++i) {
        if (!mine(i)) continue;
        Wreck p = w;
        p.id = world.next_id++, p.shape = static_cast<uint32_t>(i), p.whole = false, p.breaks = 0, p.leads = std::exchange(leads, false), p.group = group;
        p.place = w.place + w.facing * middle, p.arm = at[i] - middle, p.speed = speed, p.wild = glm::vec3(wild), p.fuse = fuse, p.size = size, p.left = fuse + 60, p.next = w.cut > 0 ? 1.4f : 0.1f;
        p.edge = w.edge - static_cast<float>(middle.z);
        world.wrecks.push_back(p);
    }
}

// Two or three parts, torn along planes that lie more or less across the ship.
void breaks(World& world, const Wreck& w, double length, const Tuning& tuning, std::vector<Event>& events)
{
    std::array<dvec3, 8> at;
    for (size_t i = 0; i < at.size(); ++i) at[i] = dvec3(tuning.hulls.pieces[static_cast<size_t>(wreck_hull(w.kind, w.side))][i]);
    const dvec3 across = glm::normalize(dvec3(0, 0, 1) + 0.7 * chance_ball(world.chance));
    std::array<double, 8> along;
    for (size_t i = 0; i < at.size(); ++i) along[i] = glm::dot(at[i], across);
    std::array<double, 8> sorted = along;
    std::ranges::sort(sorted);
    for (int part = 0; part < w.breaks; ++part) {
        const auto first = static_cast<size_t>(8 * part / w.breaks), last = static_cast<size_t>(8 * (part + 1) / w.breaks);
        const double from = sorted[first], to = last < 8 ? sorted[last] : 1e9, side = w.breaks == 2 ? (part ? 1 : -1) : part - 1;
        const dvec3 speed = w.speed + w.facing * across * (side * chance_in(world.chance, 6, 13)) + chance_ball(world.chance) * 4.0;
        hang_together(world, w, at, [&](size_t i) { return along[i] >= from && along[i] < to; }, speed, dvec3(w.spin) * 0.6 + chance_ball(world.chance) * 2.2, static_cast<float>(chance_in(world.chance, 0.7, 2.3)), static_cast<float>(length));
    }
    bursts_at(events, w, w.place, static_cast<float>(0.42 * length));
}

}   // namespace

int wreck_hull(ShipKind kind, uint8_t side)
{
    if (kind == ShipKind::Shrike) return 3;
    if (kind == ShipKind::Gyrfalcon) return 4;
    if (kind == ShipKind::Buzzard) return 5;
    if (kind == ShipKind::Harrier) return 6;
    if (kind == ShipKind::Lancer) return 7;
    if (kind == ShipKind::Bulwark) return 8;
    if (is_gnat(kind)) return 9;
    return kind == ShipKind::Heavy || kind == ShipKind::Reactor ? 2 : kind == ShipKind::Sparrow ? 0 : side == 0 ? 0 : 1;
}
glm::dvec3 wreck_at(const Wreck& w) { return w.place + w.facing * w.arm; }

void ship_ends(World& world, const Ship& ship, const Tuning& tuning, std::vector<Event>& events)
{
    const double luck = chance_share(world.chance);
    // What is tiny, or no ship at all, just bursts. Of the others one in six does as well: a fight needs that, too.
    const bool small = !flies(ship.kind) || capital(ship.kind) || ship.kind == ShipKind::Gnat;
    ship_ends(world, ship, small || luck < 0.16 ? Ends::AtOnce : luck < 0.68 ? Ends::Tumbles : Ends::Breaks, tuning, events);
}

// book-begin: ship-ends
void ship_ends(World& world, const Ship& ship, Ends how, const Tuning& tuning, std::vector<Event>& events)
{
    const float length = tuning.ships[static_cast<size_t>(ship.kind)].length;
    Wreck w;
    w.id = world.next_id++, w.kind = ship.kind, w.side = ship.side, w.of = ship.id;
    w.place = ship.place, w.speed = ship.speed, w.facing = stands(ship), w.spin = ship.spin, w.size = length;
    if (how == Ends::AtOnce) {
        events.push_back({.what = Event::What::Explosion, .ship = ship.id, .other = ship.hurt_by, .from = ship.place, .at = ship.place, .strength = 2 * length});
        return falls_apart(world, w, static_cast<double>(length), tuning);
    }
    // The light goes out, and whatever hit it last throws it round. Nobody steers any more.
    events.push_back({.what = Event::What::Explosion, .ship = ship.id, .other = ship.hurt_by, .from = ship.place, .at = ship.place, .strength = 0.24f * length});
    dvec3 any = chance_ball(world.chance);
    any = glm::normalize(any * dvec3(1, 1, 0.8) + dvec3(1e-3, 0, 0));
    w.whole = w.leads = true, w.group = world.next_id++;
    w.wild = glm::vec3(any * chance_in(world.chance, 1.5, 3.4)), w.speed = ship.speed * 0.9 + chance_ball(world.chance) * 14.0;
    w.breaks = how == Ends::Breaks ? chance_share(world.chance) < 0.65 ? 2 : 3 : 0;
    w.fuse = static_cast<float>(how == Ends::Breaks ? chance_in(world.chance, 0.7, 1.5) : chance_in(world.chance, 1.4, 3.2));
    w.left = w.fuse + 60, w.next = static_cast<float>(chance_in(world.chance, 0.10, 0.25));
    world.wrecks.push_back(w);
}

void ship_cut(World& world, const Ship& ship, std::vector<Event>& events)
{
    std::array<dvec3, kBigPieces> at;
    for (int i = 0; i < kBigPieces; ++i) at[static_cast<size_t>(i)] = big_piece(i, ship.kind);
    // Between two of its rows of pieces: the pair of rows that is closest to where the beam went through.
    float edge = 0;
    double least = 1e9;
    for (int row = 0; row < 3; ++row) {
        const double here = 0.5 * (at[static_cast<size_t>(2 * row)].z + at[static_cast<size_t>(2 * row + 2)].z);
        if (std::abs(here - static_cast<double>(ship.cut_at)) < least) least = std::abs(here - static_cast<double>(ship.cut_at)), edge = static_cast<float>(here);
    }
    Wreck w;
    w.id = world.next_id++, w.kind = ship.kind, w.side = ship.side, w.of = ship.id, w.place = ship.place, w.facing = stands(ship), w.spin = ship.spin, w.cut = kDt, w.edge = edge;
    const dvec3 axis = w.facing * dvec3(0, 0, 1);
    const double tips = chance_in(world.chance, 0.07, 0.13), rolls = chance_in(world.chance, -0.06, 0.06);
    for (const double side : {-1.0, 1.0})
        hang_together(world, w, at, [&](size_t i) { return (at[i].z - static_cast<double>(edge)) * side > 0; }, ship.speed + axis * (side * 9.0) + chance_ball(world.chance) * 1.2, {side * tips, -side * 0.6 * tips, rolls}, static_cast<float>(side < 0 ? chance_in(world.chance, 6.5, 8) : chance_in(world.chance, 5, 6.2)), 40);
    bursts_at(events, w, ship.place + axis * static_cast<double>(edge), 12);
}

void wrecks_step(World& world, const RockGrid& rocks, const Tuning& tuning, std::vector<Event>& events)
{
    std::vector<uint32_t> ends;                              // groups that something has met
    for (Wreck& w : world.wrecks) {
        const dvec3 way = w.speed * kStep;
        const double length = glm::length(way);
        if (length > 0 && ray_to_rock(rocks, w.place, way / length, static_cast<float>(length)) < static_cast<float>(length)) {
            if (w.fuse > 0) ends.push_back(w.group); else w.left = 0;
        } else w.place += way;
        w.left -= kDt;
        if (w.cut > 0) w.cut += kDt;
        if (w.fuse > 0) w.spin += (w.wild - w.spin) * static_cast<float>(1 - std::exp(-kStep / (capital(w.kind) ? 2.5 : 0.30)));
        if (const float turn = glm::length(w.spin); turn > 0) w.facing = glm::normalize(w.facing * glm::angleAxis(static_cast<double>(turn) * kStep, dvec3(w.spin / turn)));
    }
    std::vector<Wreck> done;                                 // leaders whose time is over
    for (Wreck& w : world.wrecks) {
        if (w.fuse <= 0) continue;
        const bool large = capital(w.kind);
        w.fuse = std::ranges::find(ends, w.group) != ends.end() ? 0 : std::max(0.0f, w.fuse - kDt);
        if (w.leads && w.fuse > 0 && (w.next -= kDt) <= 0) {
            // One after the other something in it bursts, faster towards the end.
            w.next = static_cast<float>(chance_in(world.chance, 0.10, 0.34)) * (large ? 1.8f : 0.6f + 0.4f * std::min(w.fuse, 1.5f));
            const dvec3 any = chance_ball(world.chance), at = large ? dvec3(any.x * 9, any.y * 7, any.z * 34) : any * (0.36 * static_cast<double>(w.size));
            bursts_at(events, w, w.place + w.facing * at, static_cast<float>(large ? chance_in(world.chance, 4, 12) : chance_in(world.chance, 0.07, 0.17) * static_cast<double>(w.size)));
        }
        if (w.fuse > 0) continue;
        if (w.leads) done.push_back(w);
        if (w.whole) { w.left = 0; continue; }
        // It hangs on nothing any more.
        const dvec3 off = w.facing * w.arm, any = chance_ball(world.chance);
        const double out = std::max(glm::length(off), 0.1);
        w.place += off, w.speed += glm::cross(w.facing * dvec3(w.spin), off) + off / out * chance_in(world.chance, large ? 4 : 9, large ? 12 : 24) + any * (large ? 3.0 : 7.0), w.arm = {}, w.spin = glm::vec3(chance_ball(world.chance) * (large ? 0.3 : 3.2));
        w.left = static_cast<float>(large ? chance_in(world.chance, 60, 100) : chance_in(world.chance, 12, 36));
    }
    for (const Wreck& w : done) {
        const auto length = static_cast<double>(w.size);
        if (w.whole && w.breaks > 0) breaks(world, w, length, tuning, events);
        else {
            bursts_at(events, w, w.place, capital(w.kind) ? 62.0f : static_cast<float>((w.whole ? 2.0 : 1.1) * length));
            if (w.whole) falls_apart(world, w, length, tuning);
        }
    }
    std::erase_if(world.wrecks, [](const Wreck& w) { return w.left <= 0; });
}
// book-end: ship-ends
