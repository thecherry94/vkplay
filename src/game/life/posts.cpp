// What each kind of post needs and makes, and where all of them stand around a large station.
#include "game/life/life.h"

#include "game/fight.h"
#include "game/sim/lane.h"
#include "game/sim/station.h"

#include <algorithm>
#include <cmath>

using glm::dvec3;

namespace {

// Tonnes an hour, and how many hours its stores last or take to fill.
struct Work {
    Ware ware;
    double an_hour;
};
Post with(Post p, double hours, std::initializer_list<Work> work)
{
    for (const Work& w : work) {
        p.makes[static_cast<size_t>(w.ware)] = w.an_hour;
        p.most[static_cast<size_t>(w.ware)] = std::max(std::abs(w.an_hour) * hours, 120.0);
    }
    return p;
}

Post worked(Post p)
{
    using enum Ware;
    using Kind = Post::Kind;
    switch (p.kind) {
    case Kind::Port: return with(std::move(p), 0.7, {{Plates, -2300}, {Fuel, -1300}, {Food, -1700}, {Parts, 1700}});
    case Kind::Habitat: return with(std::move(p), 0.8, {{Food, -1700}, {Parts, -170}});
    case Kind::Smelter: return with(std::move(p), 0.6, {{Ore, -5200}, {Fuel, -260}, {Plates, 3400}});
    case Kind::Farm: return with(std::move(p), 0.8, {{Ice, -800}, {Parts, -70}, {Food, 2150}});
    case Kind::Depot: return with(std::move(p), 0.8, {{Ice, -1800}, {Parts, -60}, {Fuel, 1650}});
    case Kind::Store: return with(std::move(p), 1.2, {{Plates, -300}, {Food, -120}, {Parts, 90}});
    case Kind::Watch: return with(std::move(p), 0.8, {{Fuel, -260}, {Food, -70}, {Parts, -40}});
    case Kind::Gate: return with(std::move(p), 0.6, {{Ore, 2000}, {Plates, -700}, {Food, -250}, {Parts, -500}});
    case Kind::Power: return with(std::move(p), 0.9, {{Parts, -70}, {Food, -60}, {Fuel, 700}});       // what the sun gives goes away in cells
    case Kind::Shabby: return with(std::move(p), 2.0, {{Food, -30}, {Fuel, -20}, {Parts, 60}});            // nobody asks where those come from
    case Kind::Field: break;
    }
    return p;
}

}   // namespace

Highway highway_around(const std::vector<Post>& posts)
{
    std::vector<Passed> passed;
    for (const Post& p : posts) if (p.keeps_away > 0 && p.kind != Post::Kind::Shabby) passed.push_back({p.at, p.keeps_away});
    return highway_past(passed);
}

std::vector<Beat> beats_around(const std::vector<Post>& posts)
{
    using Kind = Post::Kind;
    const auto past = [&](std::initializer_list<Kind> kinds) {
        std::vector<Passed> out;
        for (const Post& p : posts) if (p.keeps_away > 0 && p.kind != Post::Kind::Shabby && (kinds.size() == 0 || std::ranges::find(kinds, p.kind) != kinds.end())) out.push_back({p.at, p.keeps_away});
        return out;
    };
    std::vector<Beat> beats;
    const auto flies = [&](const std::vector<Passed>& by, double beside, double high, Owner owner, double speed, uint32_t ships) {
        if (by.size() < 3) return;
        Beat b = {.way = round_past(by, beside, high), .owner = owner, .speed = speed, .ships = ships};
        b.ahead = 0.37 * static_cast<double>(beats.size()) * b.way.length();
        beats.push_back(std::move(b));
    };
    flies(past({}), 700, 350, Owner::Watch, 130, 5);
    flies(past({Kind::Port, Kind::Watch, Kind::Habitat}), 900, -300, Owner::Watch, 120, 4);
    flies(past({Kind::Port, Kind::Store, Kind::Smelter, Kind::Farm}), 800, 700, Owner::Guild, 110, 3);
    flies(past({Kind::Smelter, Kind::Depot, Kind::Farm}), 1000, -500, Owner::Miners, 105, 3);
    flies(past({}), 1500, 900, Owner::Guild, 125, 5);
    // And where everybody passes: close around the large station, and before each lane that leads away. "Didn't notice many police/military faction ships" (Philipp, 2026-12-29).
    const auto circles = [&](const dvec3& at, double radius, double tilt, double speed, uint32_t ships, Trade leads, Owner owner = Owner::Watch) {
        Beat b = {.way = round_about(at, radius, tilt), .owner = owner, .speed = speed, .ships = ships, .leads = leads};
        b.ahead = 0.37 * static_cast<double>(beats.size()) * b.way.length();
        beats.push_back(std::move(b));
    };
    for (const Post& p : posts) {
        if (p.kind == Kind::Port) circles(p.at, 1900, 0.16, 62, 5, Trade::Frigate), circles(p.at, 2700, -0.3, 105, 4, Trade::Patrol), circles(p.at, 2300, 0.42, 56, 3, Trade::Frigate, Owner::Port);
        if (p.kind == Kind::Gate) circles(p.at, 1300, 0.45, 52, 3, Trade::Frigate);
    }
    return beats;
}

std::vector<Post> posts_around(const System& system, size_t place, std::vector<Dock> digs)
{
    std::vector<Post> posts;
    const Place& middle = system.places[place];
    // The large station turns, and nobody could moor at its rim. So ships wait before its bay, side by side, and boats go in and out.
    const Station s = station_at(middle.place, middle.shape ? middle.looks : kStationLooks);
    Post port = {.kind = Post::Kind::Port, .name = middle.name, .owner = Owner::Port, .at = {}, .keeps_away = 1190, .docks = {}};
    const auto harbour = std::ranges::find_if(system.posts, [&](const SmallStation& p) { return p.near == place && p.kind == "harbour"; });
    if (harbour != system.posts.end()) {
        const Station h = station_at(harbour->place, harbour->looks);
        for (const Dock& d : harbour->docks) port.docks.push_back({harbour->place - middle.place + h.stands * d.at, h.stands * d.out, d.room, d.lift, h.stands * d.up, d.clear});
    } else for (int i = 0; i < 46; ++i) {
        const double a = 2.399963 * i, r = 330 + 27 * i, z = 560 + 150 * (i % 4);
        const dvec3 out = glm::normalize(dvec3(0.55 * std::cos(a), 0.55 * std::sin(a), 1));
        port.docks.push_back({s.stands * dvec3(r * std::cos(a), r * std::sin(a), z), s.stands * out, i % 3 == 0 ? 175.0f : i % 3 == 1 ? 60.0f : 40.0f});
    }
    posts.push_back(worked(std::move(port)));
    for (const SmallStation& p : system.posts) {
        if (p.near != place || p.kind == "harbour" || p.kind == "quay") continue;
        const auto kind = p.kind == "habitat" ? Post::Kind::Habitat : p.kind == "smelter" ? Post::Kind::Smelter : p.kind == "farm" ? Post::Kind::Farm : p.kind == "depot" ? Post::Kind::Depot : p.kind == "power" ? Post::Kind::Power : p.kind == "shabby" ? Post::Kind::Shabby : p.kind == "store" ? Post::Kind::Store : Post::Kind::Watch;
        const Station stands = station_at(p.place, p.looks);
        Post post = {.kind = kind, .name = p.name, .owner = kind == Post::Kind::Watch ? Owner::Watch : kind == Post::Kind::Smelter || kind == Post::Kind::Depot || kind == Post::Kind::Power ? Owner::Miners : kind == Post::Kind::Habitat ? Owner::Port : Owner::Guild, .at = p.place - middle.place, .docks = {}};
        double reach = 0;
        for (const Dock& d : p.docks) {
            post.docks.push_back({p.place - middle.place + stands.stands * d.at, stands.stands * d.out, d.room, d.clear});
            reach = std::max(reach, glm::length(d.at));
        }
        post.guest = static_cast<int>(std::ranges::min_element(post.docks, {}, &Dock::room) - post.docks.begin());
        post.keeps_away = reach * 1.05 + 60;
        posts.push_back(worked(std::move(post)));
    }
    // Lanes: whoever flies into the first ring is gone, and comes back with something from there.
    for (size_t i = 0; i < system.lanes.size(); ++i)
        for (const bool back : {false, true}) {
            const Track t = track_of(system, i, back);
            if (t.from != place) continue;
            Post gate = {.kind = Post::Kind::Gate, .name = system.places[t.to].name, .owner = Owner::Guild, .at = t.begin - middle.place, .docks = {}};
            // The first half of its docks lie behind the first ring of the track that leads away, the others before the last one of the track that comes back.
            const Track other = track_of(system, i, !back);
            for (const bool comes : {false, true}) {
                const dvec3 ahead = comes ? other.ahead : t.ahead, middle_of = (comes ? other.end - ahead * 60.0 : t.begin + ahead * 60.0) - middle.place;
                const dvec3 side = glm::normalize(glm::cross(ahead, dvec3(0, 1, 0))), up = glm::cross(side, ahead);
                for (int k = 0; k < 22; ++k) {
                    const double a = 2.399963 * k, r = 11 * std::sqrt(k);
                    gate.docks.push_back({middle_of + side * (r * std::cos(a)) + up * (r * std::sin(a)), comes ? ahead : -ahead, 180});
                }
            }
            posts.push_back(worked(std::move(gate)));
        }
    if (!digs.empty()) {
        dvec3 mean = {};
        for (const Dock& d : digs) mean += d.at / static_cast<double>(digs.size());
        posts.push_back({.kind = Post::Kind::Field, .name = "the rocks", .owner = Owner::Miners, .at = mean, .docks = std::move(digs)});
    }
    return posts;
}
