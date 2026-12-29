// Ways through caves: they are found, they keep off the walls, and they lead from anywhere to anywhere.
#include "check.h"
#include "game/journey.h"
#include "game/sim/ways.h"

#include <algorithm>
#include <chrono>
#include <cmath>

int main()
{
    System system;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    const Place& p = system.places[3];
    Station s = station_at(p.place, p.looks, p.shape, p.file);
    const auto begin = std::chrono::steady_clock::now();
    s.ways = ways_of(p.shape);
    const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
    CHECK(s.ways == ways_of(p.shape), "found once");
    const size_t n = s.ways->nodes.size();
    const auto inside = std::ranges::count_if(s.ways->nodes, &Ways::Node::inside);
    size_t lost = 0;
    double least = 1e9;
    for (size_t a = 0; a < n; ++a) {
        least = std::min(least, s.ways->nodes[a].room);
        for (size_t b = 0; b < n; ++b) lost += s.ways->next[a * n + b] == Ways::kNoWay;
    }
    std::printf("the nest: %zu nodes, %td of them inside, %.1f m to a wall at the least, %.0f %% of pairs without a way, found in %.2f s\n", n, inside, least, 100.0 * static_cast<double>(lost) / static_cast<double>(n * n), took);
    CHECK(n < 1200 && inside > 40 && took < 3, "%zu nodes, %td inside, %.2f s", n, inside, took);

    const auto world = [&](const glm::dvec3& own) { return s.place + s.stands * own; };
    constexpr glm::dvec3 kHall = {90, 30, 130}, kBack = {-700, 125, -312}, kSqueeze = {300, 560, -250}, kBlind = {375, -462, 112}, kThroat = {31, -78, 700};
    for (const glm::dvec3& own : {kHall, kBack, kSqueeze, kBlind, kThroat}) CHECK(way_inside(s, world(own)), "inside: %.0f %.0f %.0f", own.x, own.y, own.z);
    for (const glm::dvec3& own : {glm::dvec3(0, 0, 1400), glm::dvec3(-1200, 500, 300), glm::dvec3(0, 900, 0), glm::dvec3(5000, 0, 0)}) CHECK(!way_inside(s, world(own)), "outside: %.0f %.0f %.0f", own.x, own.y, own.z);

    // A ball that does what it is told gets everywhere, from everywhere, and touches nothing.
    constexpr glm::dvec3 kEnds[] = {kHall, kBack, kSqueeze, kBlind, kThroat, {-500, 120, 90}, {0, 0, 1400}, {-1300, 300, 300}, {300, 900, 600}, {0, -1000, 0}};
    int arrived = 0, tried = 0;
    double closest = 1e9, microseconds = 0, asked = 0;
    for (const glm::dvec3& from : kEnds)
        for (const glm::dvec3& to : kEnds) {
            if (from == to) continue;
            glm::dvec3 at = world(from);
            const glm::dvec3 goal = world(to);
            ++tried;
            double flown = 0;
            const double said = way_to(s, at, goal, 9).length;
            for (int i = 0; i < 2000 && glm::distance(at, goal) > 12; ++i) {
                const auto t = std::chrono::steady_clock::now();
                const Route way = way_to(s, at, goal, 9);
                microseconds += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t).count(), ++asked;
                if (!way.found) break;
                const glm::dvec3 off = way.next - at;
                at += off * std::min(1.0, 5 / std::max(glm::length(off), 1e-6)), flown += 5;
                closest = std::min(closest, station_distance(s, at));
            }
            const bool there = glm::distance(at, goal) <= 12;
            arrived += there;
            if (!there) std::printf("  from %.0f %.0f %.0f to %.0f %.0f %.0f: stuck at %.0f m from it\n", from.x, from.y, from.z, to.x, to.y, to.z, glm::distance(at, goal));
            else CHECK(flown < 1.35 * said + 60 && flown > 0.5 * said, "%.0f m flown, %.0f m said", flown, said);
        }
    std::printf("%d of %d ways lead there, %.1f m from a wall at the closest; %.0f microseconds to ask for one\n", arrived, tried, closest, microseconds / asked);
    CHECK(arrived == tried && closest > 7, "%d of %d, %.1f m", arrived, tried, closest);

    // The same way at once, for whoever is to be shown it: it ends where it should, and no piece of it goes through a wall.
    int whole = 0;
    for (const glm::dvec3& from : kEnds)
        for (const glm::dvec3& to : system.places[3].den->cores) {
            // A reactor stands there: the way ends beside it.
            const glm::dvec3 goal = world(to) + 30.0 * station_normal(s, world(to));
            const std::vector<glm::dvec3> way = way_all(s, world(from), goal, 9);
            CHECK(!way.empty() && way.size() < 25 && way.back() == goal, "%zu places", way.size());
            glm::dvec3 at = world(from);
            bool free = true;
            for (const glm::dvec3& next : way) {
                if (const double length = glm::distance(at, next); length > 1) free &= ray_to_station(s, at, (next - at) / length, length, 4) >= length;
                at = next;
            }
            whole += free;
        }
    CHECK(whole == static_cast<int>(std::size(kEnds) * system.places[3].den->cores.size()), "%d whole ways to a reactor lead through no wall", whole);

    uint64_t chance = 5;
    for (int i = 0; i < 20; ++i) {
        const glm::dvec3 aside = way_aside(s, world(kHall), world({40, -20, 60}), 150, 500, chance);
        CHECK(way_inside(s, aside) && glm::distance(aside, world(kHall)) > 60 && glm::distance(aside, world(kHall)) < 520, "aside, %.0f m", glm::distance(aside, world(kHall)));
    }
    return all_checked("ways");
}
