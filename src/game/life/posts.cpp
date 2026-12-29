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
    case Kind::Port: return with(std::move(p), 0.7, {{Plates, -2300}, {Fuel, -1300}, {Food, -1100}, {Parts, 1700}});
    case Kind::Habitat: return with(std::move(p), 0.8, {{Food, -1000}, {Parts, -170}});
    case Kind::Smelter: return with(std::move(p), 0.6, {{Ore, -5200}, {Fuel, -260}, {Plates, 3400}});
    case Kind::Farm: return with(std::move(p), 0.8, {{Ice, -800}, {Parts, -70}, {Food, 2150}});
    case Kind::Depot: return with(std::move(p), 0.8, {{Ice, -1800}, {Parts, -60}, {Fuel, 1650}});
    case Kind::Store: return with(std::move(p), 1.2, {{Plates, -300}, {Food, -120}, {Parts, 90}});
    case Kind::Watch: return with(std::move(p), 0.8, {{Fuel, -260}, {Food, -70}, {Parts, -40}});
    case Kind::Gate: return with(std::move(p), 0.6, {{Ore, 2000}, {Plates, -700}, {Food, -250}, {Parts, -500}});
    case Kind::Field: break;
    }
    return p;
}

}   // namespace

Highway highway_around(const std::vector<Post>& posts)
{
    std::vector<Passed> passed;
    for (const Post& p : posts) if (p.keeps_away > 0) passed.push_back({p.at, p.keeps_away});
    return highway_past(passed);
}

std::vector<Post> posts_around(const System& system, size_t place, std::vector<Dock> digs)
{
    std::vector<Post> posts;
    const Place& middle = system.places[place];
    // The large station turns, and nobody could moor at its rim. So ships wait before its bay, side by side, and boats go in and out.
    const Station s = station_at(middle.place, middle.shape ? middle.looks : kStationLooks);
    Post port = {.kind = Post::Kind::Port, .name = middle.name, .owner = Owner::Port, .at = {}, .keeps_away = 800, .docks = {}};
    for (int i = 0; i < 34; ++i) {
        const double a = 2.399963 * i, r = 330 + 27 * i, z = 560 + 150 * (i % 4);
        const dvec3 out = glm::normalize(dvec3(0.55 * std::cos(a), 0.55 * std::sin(a), 1));
        port.docks.push_back({s.stands * dvec3(r * std::cos(a), r * std::sin(a), z), s.stands * out, i % 3 == 0 ? 175.0f : i % 3 == 1 ? 60.0f : 40.0f});
    }
    posts.push_back(worked(std::move(port)));
    for (const SmallStation& p : system.posts) {
        if (p.near != place) continue;
        const auto kind = p.kind == "habitat" ? Post::Kind::Habitat : p.kind == "smelter" ? Post::Kind::Smelter : p.kind == "farm" ? Post::Kind::Farm : p.kind == "depot" ? Post::Kind::Depot : p.kind == "store" ? Post::Kind::Store : Post::Kind::Watch;
        const Station stands = station_at(p.place, p.looks);
        Post post = {.kind = kind, .name = p.name, .owner = kind == Post::Kind::Watch ? Owner::Watch : kind == Post::Kind::Smelter || kind == Post::Kind::Depot ? Owner::Miners : kind == Post::Kind::Habitat ? Owner::Port : Owner::Guild, .at = p.place - middle.place, .docks = {}};
        double reach = 0;
        for (const Dock& d : p.docks) {
            post.docks.push_back({p.place - middle.place + stands.stands * d.at, stands.stands * d.out, d.room});
            reach = std::max(reach, glm::length(d.at));
        }
        post.keeps_away = reach * 1.05 + 60;
        posts.push_back(worked(std::move(post)));
    }
    // Lanes: whoever flies into the first ring is gone, and comes back with something from there.
    for (size_t i = 0; i < system.lanes.size(); ++i)
        for (const bool back : {false, true}) {
            const Track t = track_of(system, i, back);
            if (t.from != place) continue;
            Post gate = {.kind = Post::Kind::Gate, .name = system.places[t.to].name, .owner = Owner::Guild, .at = t.begin - middle.place, .docks = {}};
            const dvec3 side = glm::normalize(glm::cross(t.ahead, dvec3(0, 1, 0))), up = glm::cross(side, t.ahead);
            for (int k = 0; k < 22; ++k) {
                const double a = 2.399963 * k, r = 11 * std::sqrt(k);
                gate.docks.push_back({t.begin - middle.place + t.ahead * 380.0 + side * (r * std::cos(a)) + up * (r * std::sin(a)), -t.ahead, 180});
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
