// The farms of the hamlet: what lies around a house and a barn. Gravel where wheels and boots go, a garden behind a fence, short grass where somebody mows, a meadow with fruit trees behind it.
//
// A farm is a plan in metres (Farm below), counted from the edge of the way that it lies at. Four such plans, each also the other way round, with seven houses and three barns, are enough that no two farms
// look the same. What a place on the ground is (ground_at) follows from the plan, and all that grows, lies or stands there asks for that.
#include "outskirts.h"
#include "plants.h"

#include "../paint.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <span>
#include <string>
#include <utility>

namespace land {

namespace {

struct Box { vec2 low, high; };
float inside(const Box& b, vec2 p)          // metres to its edge, outside of it below 0
{
    const vec2 d = glm::max(b.low - p, p - b.high);
    return d.x > 0 && d.y > 0 ? -glm::length(d) : -std::max(d.x, d.y);
}
Box grown(const Box& b, float by) { return {b.low - by, b.high + by}; }

enum class What { Bench, Cans, Firewood, LessFirewood, Trailer, Compost, Washing, Pot, Vine, Lime, OldLime, RoundBench, Trough, Board, Shelter, StopSign, Grave, IronGate, Yew, Hut, Butt, Tunnel, Pallets, Tank, Crates, Tyres, Shrub };

// book-begin: farm
// X leads away from the way, Z along it. Whatever stands has a turn: 0 looks along +Z, -90 to the way, 90 away from it.
struct Farm {
    Box plot, lawn;                         // all that belongs to it, and where it is mown; the rest of it is a meadow
    struct Standing { int kind; vec2 at; float turn; };
    std::vector<Standing> houses, barns;    // kHouses, kBarns; at: their middle
    struct Roof { vec2 at; float turn, wide, deep; };
    std::vector<Roof> sheds;                // at: the middle of the wall they lean on
    std::vector<Box> gravel, paths, gardens;
    struct Way { vec2 from, to; };
    std::vector<Way> ways;                  // of wheels and boots over the gravel
    enum Kind { Laths, Hedge, Wall, Iron, Boards, Slabs };
    struct Border { vec2 from, to; Kind kind; };
    std::vector<Border> borders;
    struct Gate { vec2 at; float turn, opens; };
    std::vector<Gate> gates;
    struct Thing { What what; vec2 at; float turn; };
    std::vector<Thing> things;
    struct Flowers { vec2 at; float turn, length; bool tall; };
    std::vector<Flowers> flowers;
    std::vector<vec2> apples;
    bool open = false;                      // the way leads into it: people walk there, so what lies on the ground is as fine as on the way

    Spot spot = {};                         // where on the land
    vec2 right = {}, back = {};             // its axes there, to be asked quickly
    std::vector<Box> built = {};            // houses and barns, and what the plan itself names
    vec2 middle = {};                       // of the plot on the land, and how far around it anybody has to ask
    float reach = 0;
    vec2 inside(vec2 at) const { const vec2 off = at - vec2(spot.at.x, spot.at.z); return {glm::dot(off, right), glm::dot(off, back)}; }
};
// book-end: farm

// ---- Plans ----------------------------------------------------------------------------------------------------------

// The gable at the way, the barn across the yard behind it, and a garden on the other side of the yard.
Farm yard_with_barn(int house, int barn)
{
    return {.plot = {{1.3f, -27}, {41, 33}}, .lawn = {{1.3f, -27}, {23.5f, 17}}, .houses = {{house, {12.5f, -15.3f}, 0}}, .barns = {{barn, {29, -5.5f}, -90}}, .sheds = {{{29, 2}, 0, 8, 5.4f}},
            .gravel = {{{0, -10.4f}, {25.5f, 2.6f}}, {{19.4f, -11.5f}, {33, 7}}, {{18, -19}, {25.5f, -8}}}, .paths = {{{0.8f, 9.28f}, {3.3f, 10.12f}}, {{7.58f, 2}, {8.42f, 4.9f}}}, .gardens = {{{3, 4.6f}, {13, 14.8f}}},
            .ways = {{{0, -3.4f}, {13, -3.4f}}, {{13, -3.4f}, {24.5f, -5.5f}}, {{13, -3.4f}, {21, 1.5f}}, {{21, 1.5f}, {33, 5}}, {{12.35f, -11}, {12.35f, -4}}, {{13.35f, -9.7f}, {20.5f, -10}}, {{20.5f, -10}, {23, -8}}, {{0.8f, 9.7f}, {8, 9.7f}}, {{8, 9.7f}, {8, 0}}},
            .borders = {{{3, 4.6f}, {3, 9.14f}, Farm::Laths}, {{3, 10.26f}, {3, 14.8f}, Farm::Laths}, {{3, 14.8f}, {13, 14.8f}, Farm::Laths}, {{13, 14.8f}, {13, 4.6f}, Farm::Laths}, {{13, 4.6f}, {8.56f, 4.6f}, Farm::Laths}, {{7.44f, 4.6f}, {3, 4.6f}, Farm::Laths}},
            .gates = {{{3, 9.7f}, -90, 84}, {{8, 4.6f}, 180, -95}},
            .things = {{What::Bench, {9.9f, -10.94f}, 0}, {What::Cans, {16.95f, -10.52f}, -25}, {What::Pot, {8.75f, -10.7f}, 0}, {What::Firewood, {24.44f, -1.9f}, -90}, {What::LessFirewood, {24.44f, 0.55f}, -90}, {What::Trailer, {28.6f, 4.9f}, 176}, {What::Compost, {14.6f, 13.6f}, 6},
                       {What::Washing, {16.8f, 9.4f}, -90}, {What::Vine, {6.3f, -15.3f}, -90}, {What::Lime, {21.5f, -23}, 70}},
            .flowers = {}, .apples = {{17, 18.8f}, {24.2f, 19.1f}, {31, 18.4f}, {37.8f, 18.9f}, {17.4f, 25.2f}, {24, 24.7f}, {38, 25.3f}, {16.7f, 31}, {24.4f, 31.3f}, {30.7f, 30.9f}, {37.6f, 31.2f}}};
}

// The house looks at the way, over a fence and a strip of flowers. A drive leads past it to a barn, and behind it lies the garden.
Farm behind_flowers(int house, bool with_barn)
{
    Farm f = {.plot = {{0.9f, -11}, {30, 12}}, .lawn = {{0.9f, -11}, {24, 12}}, .houses = {{house, {10.5f, -2.6f}, -90}}, .barns = {}, .sheds = {}, .gravel = {{{0, 6.0f}, {24, 9.8f}}}, .paths = {{{0.6f, -3.4f}, {5.2f, -2.4f}}}, .gardens = {{{17.5f, -9.5f}, {24.5f, -1.5f}}},
              .ways = {{{0, 7.9f}, {24, 7.9f}}, {{0.6f, -2.9f}, {5, -2.9f}}},
              .borders = {{{1.7f, -10.5f}, {1.7f, -3.46f}, Farm::Laths}, {{1.7f, -2.34f}, {1.7f, 5.4f}, Farm::Laths}, {{1.7f, 5.4f}, {5.5f, 5.4f}, Farm::Laths}, {{1.7f, -10.5f}, {23, -10.5f}, Farm::Hedge}},
              .gates = {{{1.7f, -2.9f}, -90, 74}},
              .things = {{What::Washing, {21.5f, 2.6f}, -90}, {What::Compost, {26.2f, -6.5f}, 4}, {What::Cans, {16.2f, 1.2f}, 60}, {What::Firewood, {14.8f, -4.6f}, 90}},
              .flowers = {{{2.35f, -6.9f}, 90, 6, true}, {{2.35f, 1.5f}, 90, 6.6f, true}}, .apples = {{27, 1.5f}, {26.5f, 10.4f}, {27.6f, -9.5f}}};
    if (with_barn) f.barns = {{1, {27.5f, 5.0f}, -90}}, f.plot.high.x = 33, f.gravel.push_back({{19.5f, 1.0f}, {24.5f, 11.0f}}), f.apples = {{28.5f, -4.5f}, {29, -9.8f}}, f.things[0].at = {17.6f, 3.0f};
    else f.sheds = {{{23.4f, 6.6f}, -90, 6.4f, 4.6f}}, f.gravel[0].high.x = 21, f.things.push_back({What::Trailer, {21.4f, 6.9f}, 4});
    return f;
}

// House and barn stand in one line, away from the way, and the yard runs beside them.
Farm in_a_line(int house, int barn)
{
    return {.plot = {{0.9f, -8}, {40, 22}}, .lawn = {{0.9f, 12}, {34, 22}}, .houses = {{house, {9.8f, 0.5f}, 0}}, .barns = {{barn, {25.5f, 0.6f}, 0}}, .sheds = {}, .gravel = {{{0, 5.0f}, {34.5f, 12.4f}}}, .paths = {{{17.6f, 11}, {18.4f, 14.3f}}}, .gardens = {{{8, 14}, {18.0f + 6.0f, 21}}},
            .ways = {{{0, 9}, {25.5f, 9}}, {{25.5f, 9}, {25.5f, 5}}, {{18, 9}, {18, 14}}, {{9.5f, 5}, {9.5f, 9}}},
            .borders = {{{8, 14}, {17.44f, 14}, Farm::Laths}, {{18.56f, 14}, {24, 14}, Farm::Laths}, {{24, 14}, {24, 21}, Farm::Laths}, {{24, 21}, {8, 21}, Farm::Laths}, {{8, 21}, {8, 14}, Farm::Laths}, {{1.7f, 13}, {1.7f, 21.5f}, Farm::Hedge}, {{1.7f, 21.5f}, {7.6f, 21.5f}, Farm::Hedge}},
            .gates = {{{18, 14}, 180, -80}},
            .things = {{What::LessFirewood, {31.4f, 5.7f}, 0}, {What::Trailer, {30.5f, 10.7f}, 8}, {What::Washing, {29.5f, 17.5f}, 90}, {What::Compost, {26, 20}, 12}, {What::Cans, {14.4f, 5.3f}, -20}, {What::Lime, {37, 13}, 30}},
            .flowers = {}, .apples = {{4.5f, 17}, {36.5f, 19.5f}, {38, 4}}};
}

// A long low house along the way, the barn beside its yard, and the garden behind.
Farm along_the_way(int house, int barn)
{
    return {.plot = {{0.9f, -9}, {39, 25}}, .lawn = {{0.9f, -9}, {30, 8}}, .houses = {{house, {9.5f, 0}, -90}}, .barns = {{barn, {28, 15.5f}, -90}}, .sheds = {}, .gravel = {{{0, 8.0f}, {23.5f, 22}}, {{14.6f, 5.5f}, {20, 9}}}, .paths = {{{0.6f, 0.75f}, {4.9f, 1.85f}}}, .gardens = {{{18.5f, -8}, {27.5f, 3.5f}}},
            .ways = {{{0, 14}, {12, 14}}, {{12, 14}, {23, 15.5f}}, {{12, 14}, {16.5f, 8}}, {{0.6f, 1.3f}, {4.9f, 1.3f}}},
            .borders = {{{18.5f, -8}, {18.5f, -2.8f}, Farm::Laths}, {{18.5f, -1.68f}, {18.5f, 3.5f}, Farm::Laths}, {{18.5f, 3.5f}, {27.5f, 3.5f}, Farm::Laths}, {{27.5f, 3.5f}, {27.5f, -8}, Farm::Laths}, {{27.5f, -8}, {18.5f, -8}, Farm::Laths}, {{1.7f, -8.5f}, {1.7f, 0.6f}, Farm::Hedge}},
            .gates = {{{18.5f, -2.24f}, -90, 70}},
            .things = {{What::Bench, {4.64f, -1.6f}, -90}, {What::Firewood, {23.44f, 20.0f}, -90}, {What::Trailer, {17.5f, 20.5f}, 96}, {What::Washing, {32.5f, -3.5f}, 90}, {What::Compost, {29.5f, 5}, 0}, {What::Lime, {3.4f, 23}, 200}},
            .flowers = {{{3.95f, 4.2f}, -90, 3.6f, false}}, .apples = {{33, 3.8f}, {36.3f, -6}, {36, 7}}};
}

// Two that are no farms. The square: a lime tree older than all houses, water, a board, the stop of the bus.
Farm square()
{
    return {.plot = {{0.9f, -13.5f}, {15.5f, 12.5f}}, .lawn = {{0.9f, -13.5f}, {15.5f, 12.5f}}, .houses = {}, .barns = {}, .sheds = {}, .gravel = {{{0, -11.5f}, {8.6f, 5.6f}}, {{6, -9.2f}, {12.5f, -2.6f}}, {{5, -4}, {10.9f, 4.6f}}, {{1.8f, 3}, {7.2f, 9.6f}}}, .paths = {}, .gardens = {}, .ways = {{{0, 0}, {5, 0}}, {{5, 0}, {5, -8}}, {{5, -8}, {2, -9}}, {{5, 0}, {7.2f, 0.8f}}, {{5, 0}, {5, 6}}, {{5, -4}, {10.2f, -6}}},
            .borders = {}, .gates = {}, .things = {{What::OldLime, {8.6f, 1.2f}, 15}, {What::RoundBench, {8.6f, 1.2f}, 0}, {What::Trough, {11.4f, -6.2f}, -90}, {What::Board, {5.6f, 7.6f}, -110}, {What::Shelter, {3.0f, -10.2f}, -90}, {What::StopSign, {1.0f, -7.6f}, -90}}, .flowers = {}, .apples = {}, .open = true};
}
// The churchyard, counted from the middle of the church: X to the choir, Z to the south.
Farm churchyard()
{
    Farm f = {.plot = {{-20, -11}, {21, 13.4f}}, .lawn = {{-20, -11}, {21, 13.4f}}, .houses = {}, .barns = {}, .sheds = {}, .gravel = {}, .paths = {{{-8.4f, 5.6f}, {28.4f, 7.3f}}, {{-8.2f, 4.9f}, {-5.0f, 7.3f}}}, .gardens = {}, .ways = {{{-7, 6.4f}, {28, 6.4f}}},
              .borders = {{{-20, -11}, {21, -11}, Farm::Wall}, {{21, -11}, {21, 4.95f}, Farm::Wall}, {{21, 7.75f}, {21, 13.4f}, Farm::Wall}, {{21, 13.4f}, {-20, 13.4f}, Farm::Wall}, {{-20, 13.4f}, {-20, -11}, Farm::Wall}},
              .gates = {}, .things = {{What::IronGate, {21, 6.35f}, 90}, {What::Yew, {17.6f, -7.2f}, 0}, {What::Yew, {-17.4f, 9.8f}, 90}, {What::Bench, {8.6f, 8.4f}, 0}}, .flowers = {}, .apples = {}, .open = true, .built = {{{-9.1f, -4.9f}, {9.1f, 4.9f}}, {{9, -3.5f}, {14.6f, 3.5f}}, {{-14.5f, -2.8f}, {-9, 2.8f}}}};
    for (int i = 0; i < 9; ++i) if (i != 5) f.things.push_back({What::Grave, {-12.8f + 3.1f * static_cast<float>(i), 9.2f + 0.15f * static_cast<float>(i % 2)}, 0});
    for (int i = 0; i < 6; ++i) f.things.push_back({What::Grave, {-7.5f + 3.4f * static_cast<float>(i), -9.6f}, 0});
    return f;
}

// Allotments, eleven metres of the way each, for the edge of a town. No house: a hut, a butt below its roof, and what grows.
Farm allotment(int kind)
{
    using B = Farm::Border;
    const B front_a = {{1.6f, -5.5f}, {1.6f, 3.04f}, Farm::Laths}, front_b = {{1.6f, 4.16f}, {1.6f, 5.5f}, Farm::Laths};
    Farm f = {.plot = {{0.9f, -5.5f}, {16, 5.5f}}, .lawn = {{0.9f, -5.5f}, {16, 5.5f}}, .houses = {}, .barns = {}, .sheds = {}, .gravel = {}, .paths = {{{0.6f, 3.15f}, {12.6f, 4.05f}}}, .gardens = {}, .ways = {{{0.6f, 3.6f}, {12.6f, 3.6f}}}, .borders = {front_a, front_b}, .gates = {{{1.6f, 3.6f}, -90, 80}},
              .things = {{What::Hut, {12.8f, 3.4f}, -90}, {What::Butt, {13.3f, 1.62f}, 0}}, .flowers = {}, .apples = {}};
    const auto add = [&](std::initializer_list<Farm::Thing> more) { f.things.insert(f.things.end(), more); };
    switch (kind) {
        case 0:
            f.gardens = {{{3.2f, -4.8f}, {11.4f, 2.5f}}}, f.apples = {{14.0f, -1.6f}};
            f.borders.insert(f.borders.end(), {B{{1.6f, -5.5f}, {16, -5.5f}, Farm::Laths}, B{{16, -5.5f}, {16, 5.5f}, Farm::Hedge}});
            add({{What::Compost, {14.2f, -4.3f}, 5}, {What::Cans, {12.1f, 1.9f}, 40}});
            break;
        case 1:
            f.gardens = {{{3.2f, -4.8f}, {7.4f, 2.5f}}}, f.flowers = {{{2.35f, 4.9f}, 90, 0.9f, true}};
            f.borders.insert(f.borders.end(), {B{{1.6f, -5.5f}, {16, -5.5f}, Farm::Hedge}, B{{16, -5.5f}, {16, 5.5f}, Farm::Boards}});
            add({{What::Tunnel, {9.8f, 1.6f}, 0}, {What::Tank, {14.6f, -0.4f}, 90}, {What::Compost, {14.4f, -4.2f}, -8}, {What::Crates, {12.3f, -3.6f}, 90}});
            break;
        case 2:
            f.apples = {{4.6f, -2.6f}, {9.6f, 0.4f}, {14.2f, -2.4f}}, f.flowers = {{{2.35f, -1.4f}, 90, 7.6f, true}};
            f.borders.insert(f.borders.end(), {B{{1.6f, -5.5f}, {16, -5.5f}, Farm::Boards}, B{{16, -5.5f}, {16, 5.5f}, Farm::Hedge}});
            add({{What::Washing, {8.2f, -4.0f}, 0}, {What::Bench, {12.5f, 1.2f}, -90}, {What::Pot, {12.4f, 5.0f}, 0}});
            break;
        default:                                // nobody has come for some years
            f.lawn = {{0.9f, 1.5f}, {13, 5.5f}}, f.apples = {{6.5f, -1.2f}};
            f.borders.insert(f.borders.end(), {B{{1.6f, -5.5f}, {16, -5.5f}, Farm::Iron}, B{{16, -5.5f}, {16, 5.5f}, Farm::Boards}});
            add({{What::Pallets, {10.6f, 0.6f}, 20}, {What::Tyres, {11.9f, -0.5f}, 0}, {What::Shrub, {4.0f, -4.0f}, 0}, {What::Shrub, {13.6f, -3.4f}, 90}, {What::Tank, {14.9f, 0.4f}, 90}});
            break;
    }
    return f;
}

Farm mirrored(Farm f)                       // the other way round along the way
{
    const auto box = [](Box& b) { std::swap(b.low.y, b.high.y), b.low.y = -b.low.y, b.high.y = -b.high.y; };
    const auto turned_round = [](float turn) { return 180 - turn; };
    box(f.plot), box(f.lawn);
    for (std::vector<Box>* all : {&f.gravel, &f.paths, &f.gardens}) for (Box& b : *all) box(b);
    for (std::vector<Farm::Standing>* all : {&f.houses, &f.barns}) for (Farm::Standing& s : *all) s.at.y = -s.at.y, s.turn = turned_round(s.turn);
    for (Farm::Roof& r : f.sheds) r.at.y = -r.at.y, r.turn = turned_round(r.turn);
    for (Farm::Way& w : f.ways) w.from.y = -w.from.y, w.to.y = -w.to.y;
    for (Farm::Border& b : f.borders) b.from.y = -b.from.y, b.to.y = -b.to.y;
    for (Farm::Gate& g : f.gates) g.at.y = -g.at.y, g.turn = turned_round(g.turn), g.opens = -g.opens;
    for (Farm::Thing& t : f.things) t.at.y = -t.at.y, t.turn = turned_round(t.turn);
    for (Farm::Flowers& w : f.flowers) w.at.y = -w.at.y, w.turn = turned_round(w.turn);
    for (vec2& a : f.apples) a.y = -a.y;
    return f;
}

Box around(vec2 at, float turn, float wide, float deep)
{
    const bool across = std::abs(std::sin(glm::radians(turn))) > 0.7f;
    const vec2 half = vec2(across ? deep : wide, across ? wide : deep) / 2.0f;
    return {at - half, at + half};
}

size_t g_in_hamlet = 0;                     // so many of them; what follows lies beside a town
const std::vector<Farm>& all_farms()
{
    static const std::vector<Farm> all = [] {
        std::vector<Farm> list;
        // away: the way that X leads from `edge`
        const auto settle_at = [&](Farm f, vec2 edge, vec2 away) {
            f.spot = {{edge.x, floor_height(edge), edge.y}, glm::degrees(std::atan2(-away.y, away.x))};
            f.right = f.spot.ground({1, 0}) - edge, f.back = f.spot.ground({0, 1}) - edge;
            // Each kind has its door elsewhere, and a plan that is turned over keeps the houses as they are: so a house that looks at the way moves until its door is where the path ends.
            for (Farm::Standing& h : f.houses) if (std::abs(std::remainder(h.turn + 90, 360.0f)) < 1 && !f.paths.empty()) h.at.y = (f.paths[0].low.y + f.paths[0].high.y) / 2 - kHouses[h.kind].door_at;
            for (const Farm::Standing& h : f.houses) f.built.push_back(around(h.at, h.turn, kHouses[h.kind].wide, kHouses[h.kind].deep));
            for (const Farm::Standing& b : f.barns) f.built.push_back(around(b.at, b.turn, kBarns[b.kind].wide, kBarns[b.kind].deep));
            const vec2 half = (f.plot.high - f.plot.low) * 0.5f;
            f.middle = f.spot.ground(f.plot.low + half), f.reach = glm::length(half) + 18;
            list.push_back(f);
        };
        // Beside the track, to its right if one comes from the meadow; across 1.3 m from its middle the plans begin.
        const auto at_track = [&](Farm f, float along, bool right) {
            vec2 way;
            const vec2 on = on_track(along, way);
            settle_at(std::move(f), on, right ? vec2(-way.y, way.x) : vec2(way.y, -way.x));
        };
        Farm first = yard_with_barn(0, 0);
        first.open = true;
        at_track(first, 1060, true);
        at_track(behind_flowers(6, false), 1052, false);
        // Beside the road, near this x.
        const auto at_road = [&](Farm f, float x, bool south) {
            const std::vector<vec2>& road = valley_road();
            size_t i = 0;
            while (i + 2 < road.size() && road[i + 1].x < x) ++i;
            const vec2 way = glm::normalize(road[i + 1] - road[i]), on = glm::mix(road[i], road[i + 1], (x - road[i].x) / (road[i + 1].x - road[i].x)), away = south ? vec2(-way.y, way.x) : vec2(way.y, -way.x);
            settle_at(std::move(f), on + 2.4f * away, away);
        };
        at_road(behind_flowers(5, true), -258, true);
        at_road(mirrored(in_a_line(1, 2)), -226, false);
        at_road(mirrored(behind_flowers(3, false)), -196, true);
        at_road(yard_with_barn(2, 1), -152, false);
        at_road(along_the_way(4, 0), -66, false);
        at_road(behind_flowers(1, false), -36, true);
        at_road(in_a_line(6, 1), -28, false);
        at_road(mirrored(behind_flowers(5, false)), -10, true);
        at_road(behind_flowers(3, true), 16, false);
        at_road(in_a_line(0, 2), 30, true);
        at_road(mirrored(along_the_way(4, 0)), 62, false);
        at_road(behind_flowers(2, false), 58, true);
        at_road(mirrored(behind_flowers(6, true)), 84, true);
        at_road(square(), -71, true);
        settle_at(churchyard(), kChurch, {std::cos(glm::radians(kChurchTurn)), -std::sin(glm::radians(kChurchTurn))});
        g_in_hamlet = list.size();

        // Beside the road out of a town, `south` metres from the middle of its quarter; row 1 lies behind row 0, with a path between them.
        const auto at_site = [&](Farm f, const Site& site, float south, bool east, int row = 0) {
            size_t i = 0;
            while (i + 2 < site.road.size() && site.road[i + 1].y - site.middle.y < south) ++i;
            const vec2 a = site.road[i], b = site.road[i + 1], way = glm::normalize(b - a), on = glm::mix(a, b, (south + site.middle.y - a.y) / (b.y - a.y)), away = east ? vec2(way.y, -way.x) : vec2(-way.y, way.x);
            settle_at(std::move(f), on + (2.4f + 18.6f * static_cast<float>(row)) * away, away);
        };
        for (size_t n = 0; n < sites().size(); ++n) {
            const Site& site = sites()[n];
            if (n == 0) {
                // Whoever goes to the garages cuts the corner.
                const vec2 from(41.0f, 42.6f), to(57.0f, 33.6f);
                settle_at({.plot = {{-0.5f, -1.2f}, {glm::distance(from, to), 1.2f}}, .lawn = {}, .houses = {}, .barns = {}, .sheds = {}, .gravel = {}, .paths = {{{-0.6f, -0.38f}, {glm::distance(from, to) + 0.5f, 0.38f}}}, .gardens = {}, .ways = {{{0, 0}, {glm::distance(from, to), 0}}},
                           .borders = {}, .gates = {}, .things = {}, .flowers = {}, .apples = {}}, site.middle + from, glm::normalize(to - from));
                at_site(allotment(0), site, 52.3f, true), at_site(mirrored(allotment(1)), site, 63.4f, true);
                at_site(allotment(2), site, 52.3f, true, 1), at_site(allotment(3), site, 63.4f, true, 1);
                at_site(mirrored(behind_flowers(5, false)), site, 81.5f, true);
                at_site(mirrored(allotment(1)), site, 52.3f, false), at_site(allotment(2), site, 63.4f, false), at_site(allotment(0), site, 74.5f, false), at_site(allotment(3), site, 85.6f, false);
                at_site(allotment(0), site, 52.3f, false, 1), at_site(mirrored(allotment(3)), site, 63.4f, false, 1), at_site(allotment(1), site, 74.5f, false, 1);
            } else {                            // nobody walks here but along the road
                const int k = static_cast<int>(n);
                at_site(allotment(k + 1), site, 52.3f, true), at_site(mirrored(allotment(k)), site, 63.4f, true), at_site(allotment(k - 1), site, 74.5f, true), at_site(allotment(3), site, 52.3f, true, 1);
                at_site(mirrored(behind_flowers(n == 1 ? 1 : 3, false)), site, 57.5f, false), at_site(allotment(2 - k + 1), site, 76.0f, false), at_site(mirrored(allotment(0)), site, 76.0f, false, 1);
            }
        }
        return list;
    }();
    return all;
}

// ---- The ground of a farm ----------------------------------------------------------------------------------------------

float from_line(vec2 p, vec2 a, vec2 b)
{
    const vec2 way = b - a, off = p - a;
    return glm::length(off - way * std::clamp(glm::dot(off, way) / glm::dot(way, way), 0.0f, 1.0f));
}
// Metres to where wheels and boots go.
float off_the_ways(const Farm& f, vec2 p)
{
    float best = 1e9f;
    for (const Farm::Way& w : f.ways) best = std::min(best, from_line(p, w.from, w.to));
    return best;
}
// Where nobody goes grass has come back: 0 to 1.
float overgrown(const Farm& f, vec2 p) { return ramp(1.2f, 2.6f, off_the_ways(f, p) + 0.9f * noise2(p / 1.7f, 0, 0, 853)) * ramp(-0.35f, 0.15f, noise2(p / 4.3f, 0, 0, 854) + 0.4f * noise2(p / 1.3f, 0, 0, 855)); }

float in_any(std::span<const Box> all, vec2 p)
{
    float best = -1e9f;
    for (const Box& b : all) best = std::max(best, inside(b, p));
    return best;
}
// How far inside the yard; its edge is worn, not drawn.
float in_yard(const Farm& f, vec2 p)
{
    const float gravel = in_any(f.gravel, p), path = in_any(f.paths, p);
    if (std::max(gravel, path) < -2) return -2;
    const float worn = 0.55f * noise2(p / 5.3f, 0, 0, 839) + 0.38f * noise2(p / 1.9f, 0, 0, 840) + 0.16f * noise2(p / 0.55f, 0, 0, 841);
    return std::max(std::min(gravel + worn, -0.45f - in_any(f.gardens, p)), path + 0.10f * noise2(p / 0.7f, 0, 0, 856));
}
bool in_shed(const Farm& f, vec2 p) { return std::ranges::any_of(f.sheds, [&](const Farm::Roof& r) { return inside(around(r.at + vec2(std::sin(glm::radians(r.turn)), std::cos(glm::radians(r.turn))) * (r.deep / 2), r.turn, r.wide, r.deep), p) > 0; }); }

Ground ground_of(const Farm& f, vec2 p)
{
    if (in_any(f.built, p) > -0.05f) return Ground::Built;
    if (in_any(f.gardens, p) > 0) return Ground::Bed;
    if (in_yard(f, p) > 0.12f || in_shed(f, p)) return Ground::Yard;
    return inside(f.lawn, p) > 0 ? Ground::Lawn : Ground::Orchard;
}

float yard_height(const Farm& f, vec2 p)     // in the world
{
    const float in = in_yard(f, p), off = f.ways.empty() ? 9.0f : from_line(p, f.ways[0].from, f.ways[0].to), wheels = ramp(0.55f, 0.15f, std::abs(off + 0.4f * noise2({p.x / 7, 1.5f}, 0, 0, 842) - 0.78f));
    return floor_height(f.spot.ground(p)) + 0.055f - 0.13f * ramp(0.25f, -0.55f, in) + 0.022f * noise2(p / 2.3f, 0, 0, 843) + 0.009f * noise2(p / 0.6f, 0, 0, 844) - 0.022f * wheels;
}
float foot_height(const Farm& f, vec2 p) { const float ground = floor_height(f.spot.ground(p)); return in_yard(f, p) > -0.5f ? std::max(ground, yard_height(f, p)) : ground; }
Spot spot_on(const Farm& f, vec2 p, float turns = 0) { const vec2 at = f.spot.ground(p); return {{at.x, foot_height(f, p), at.y}, f.spot.turn + turns}; }

// A piece of ground of `apart` metres' squares, where `there(p)` says so.
MeshData floor_mesh(const Farm& f, const Box& b, float apart, float picture, const std::function<bool(vec2)>& there, const std::function<float(vec2)>& height)
{
    const auto nx = static_cast<int>(std::ceil((b.high.x - b.low.x) / apart)), nz = static_cast<int>(std::ceil((b.high.y - b.low.y) / apart));
    const vec2 step = (b.high - b.low) / vec2(nx, nz);
    const uint32_t row = static_cast<uint32_t>(nx) + 1;
    MeshData m;
    for (int j = 0; j <= nz; ++j) {
        for (int i = 0; i <= nx; ++i) {
            const vec2 p = b.low + step * vec2(i, j), w = f.spot.ground(p);
            m.vertices.push_back({{w.x, height(p), w.y}, {}, w / picture});
        }
    }
    for (int j = 0; j < nz; ++j) {
        for (int i = 0; i < nx; ++i) {
            if (!there(b.low + step * (vec2(i, j) + 0.5f))) continue;
            const uint32_t a = static_cast<uint32_t>(j) * row + static_cast<uint32_t>(i), c = a + row;
            m.indices.insert(m.indices.end(), {a, c, c + 1, a, c + 1, a + 1});
        }
    }
    return finish(m, 80);
}

// ---- What is on it -----------------------------------------------------------------------------------------------------------

// A garden of vegetables. A path leads through its middle, if it is large enough two that cross, with beds a boot's width from each other; along the fence at the way there are flowers.
void garden(const Farm& f, const Box& g, uint64_t seed)
{
    constexpr float kPath = 0.55f, kBetween = 0.32f, kFlowersWide = 0.85f;
    const bool open = from_sites(f.middle) < 110;            // in the hamlet a fence stands around it
    const vec2 size = g.high - g.low, middle = (g.low + g.high) * 0.5f;
    file().object("garden", {{"yard", floor_mesh(f, g, 0.45f, 3.2f, [](vec2) { return true; }, [&](vec2 p) { return floor_height(f.spot.ground(p)) + 0.036f - (open && inside(g, p) < 0.05f ? 0.10f : 0.0f); })}});       // open: its border goes down into the lawn
    static constexpr Bed kinds[] = {Bed::Lettuce, Bed::Onions, Bed::Carrots, Bed::Cabbage, Bed::Lettuce, Bed::Cabbage, Bed::Beans, Bed::Carrots, Bed::Marigolds, Bed::Potatoes, Bed::Potatoes, Bed::Onions};
    const bool flowers = size.x > 8 && size.y > 8;
    size_t next = seed * 5;
    const float x_low = g.low.x + (flowers ? kFlowersWide + 0.25f : 0.25f), x_high = g.high.x - (flowers ? kFlowersWide + 0.1f : 0.25f);
    for (float z = g.low.y + 0.42f; z + kBedWide < g.high.y - 0.2f;) {
        if (size.y > 8 && z + kBedWide > middle.y - kPath && z < middle.y + kPath) {            // the path across
            z = middle.y + kPath;
            continue;
        }
        for (const Box part : {Box{{x_low, 0}, {middle.x - kPath, 0}}, Box{{middle.x + kPath, 0}, {x_high, 0}}}) {
            Bed kind = kinds[next++ % std::size(kinds)];
            if (kind == Bed::Beans && next % 2 == 0) kind = Bed::Onions;                 // one row of poles is enough
            bed(spot_on(f, {(part.low.x + part.high.x) / 2, z + kBedWide / 2}), part.high.x - part.low.x, kind);
        }
        z += kBedWide + kBetween;
    }
    if (flowers) {
        const float half = size.y / 2 - kPath;
        for (const float side : {-1.0f, 1.0f}) {
            flower_bed(spot_on(f, {g.low.x + kFlowersWide / 2 + 0.05f, middle.y + side * (kPath + half / 2)}, 90), half - 0.1f, true);
            flower_bed(spot_on(f, {g.high.x - kFlowersWide / 2 - 0.05f, middle.y + side * (kPath + half / 2)}, 90), half - 0.1f, false);
        }
    }
    Rng rng(8950 + seed);
    for (int i = 0; i < (f.open ? 35 : 8); ++i) {           // weeds that the hoe has missed
        const vec2 at = f.spot.ground({rng.in(g.low.x + 0.1f, g.high.x - 0.1f), rng.in(g.low.y + 0.1f, g.high.y - 0.1f)});
        const float u = rng.unit();
        stand("clump", clump_mesh(u < 0.4f ? Clump::Turf : u < 0.7f ? Clump::Plantain : Clump::Clover, rng.next()), {.at = {at.x, floor_height(at) + 0.03f, at.y}, .turn = turned(rng.in(0, 360)), .scale = vec3(rng.in(0.4f, 0.8f))}, 0.55f);
    }
}

// Along the foot of a wall that looks to the left of the way from a to b.
void grass_along(const Farm& f, vec2 a, vec2 b, Rng& rng, float nettles)
{
    const float length = glm::distance(a, b);
    if (length < 0.6f) return;
    const vec2 out = vec2((b - a).y, -(b - a).x) / length;
    const int n = std::max(static_cast<int>(std::lround(length / 1.5f)), 1);
    for (int i = 0; i < n; ++i) {
        const auto place = [&](float t) { return glm::mix(a, b, t / static_cast<float>(n)) + 0.09f * out; };
        const vec2 p = place(static_cast<float>(i) + 0.5f), p0 = place(static_cast<float>(i)), p1 = place(static_cast<float>(i) + 1), way = f.spot.ground(p1) - f.spot.ground(p0), at = f.spot.ground(p);
        const bool nettle = noise2(at / 1.7f, 0, 0, 849) + 0.5f < nettles;
        stand("grass row", grass_row(static_cast<int>(rng.next() % 4), nettle), {.at = {at.x, foot_height(f, p) - 0.005f, at.y}, .turn = turned(glm::degrees(std::atan2(-way.y, way.x)) + 180), .scale = {length / static_cast<float>(n) / 1.5f, rng.in(0.8f, 1.15f), 1},
                                                                                                 .slope = way * (foot_height(f, p1) - foot_height(f, p0)) / glm::dot(way, way)}, nettle ? 0.3f : 0.5f);
    }
}
// All around something that stands at `at` and looks where `turn` says; its front has a gap from x = gap.x to gap.y.
void grass_around(const Farm& f, vec2 at, float turn, float wide, float deep, vec2 gap, Rng& rng, float nettles)
{
    const vec3 x = turned(turn) * vec3(1, 0, 0), z = turned(turn) * vec3(0, 0, 1);
    const auto corner = [&](float u, float v) { return at + u * vec2(x.x, x.z) + v * vec2(z.x, z.z); };
    const float w = wide / 2, d = deep / 2;
    grass_along(f, corner(-w, d), corner(gap.x, d), rng, 0), grass_along(f, corner(gap.y, d), corner(w, d), rng, 0);
    grass_along(f, corner(w, d), corner(w, -d), rng, nettles), grass_along(f, corner(w, -d), corner(-w, -d), rng, 2 * nettles), grass_along(f, corner(-w, -d), corner(-w, d), rng, nettles);
}

void put(const Farm& f, const Farm::Thing& t, Rng& rng)
{
    const Spot at = spot_on(f, t.at, t.turn);
    const auto one = [&](const char* name, int mesh, float high = 1) { stand(name, mesh, at.place({}, 0, {1, high, 1})); };
    switch (t.what) {
        case What::Bench: return one("bench", bench());
        case What::Cans: return one("cans", cans());
        case What::Firewood: return one("firewood", firewood(0));
        case What::LessFirewood: return one("firewood", firewood(1), 0.86f);
        case What::Trailer: return one("trailer", trailer());
        case What::Compost: return one("compost", compost());
        case What::Washing: return washing_line(at);
        case What::Pot: return one("flower pot", flower_pot(2));
        case What::Vine: return one("vine", vine());
        case What::RoundBench: return one("round bench", square_thing(0));
        case What::Trough: return one("trough", square_thing(1));
        case What::Board: return one("notice board", square_thing(2));
        case What::Shelter: return one("bus shelter", square_thing(3));
        case What::StopSign: return one("stop sign", square_thing(4));
        case What::Grave: return one("gravestone", churchyard_thing(static_cast<int>(rng.next() % 4)));
        case What::IronGate: return one("iron gate", churchyard_thing(4));
        case What::Hut: return one("hut", hut(static_cast<int>(rng.next() % 4)));
        case What::Butt: return one("barrel", barrel());
        case What::Tunnel: return one("foil tunnel", foil_tunnel());
        case What::Pallets: return one("pallets", pallets(static_cast<int>(rng.next() % 3)));
        case What::Tank: return one("water tank", water_tank());
        case What::Crates: return one("crates", crates(static_cast<int>(rng.next() % 2)));
        case What::Tyres: return one("tyres", tyres(static_cast<int>(rng.next() % 2)));
        case What::Shrub: return stand("bush", tree_for(kBush, 40, rng), {.at = at.at - vec3(0, 0.05f, 0), .turn = turned(at.turn), .scale = vec3(rng.in(0.55f, 0.8f))}, tree_sways(kBush, 40));
        case What::OldLime: return stand("lime", tree_for(kLime, 40, rng), {.at = at.at - vec3(0, 0.05f, 0), .turn = turned(at.turn), .scale = vec3(0.92f)}, tree_sways(kLime, 40));
        case What::Yew: return stand("bush", tree_for(kBush, 40, rng), {.at = at.at - vec3(0, 0.05f, 0), .turn = turned(at.turn), .scale = vec3(0.9f, 1.25f, 0.9f)}, tree_sways(kBush, 40));
        case What::Lime: return stand("lime", tree_for(kLime, 40, rng), {.at = at.at - vec3(0, 0.05f, 0), .turn = turned(at.turn), .scale = vec3(rng.in(0.62f, 0.75f))}, tree_sways(kLime, 40));
    }
}

// The house stands so that its steps lead down to the ground.
Spot house_spot(const Farm& f, const Farm::Standing& h)
{
    const HouseKind& kind = kHouses[h.kind];
    const vec3 door = turned(h.turn) * vec3(kind.door_at, 0, kind.deep / 2 + 1.9f);
    Spot s = spot_on(f, h.at, h.turn);
    s.at.y = floor_height(f.spot.ground(h.at + vec2(door.x, door.z))) + 0.05f + door_height(kind);
    return s;
}

void build(const Farm& f, uint64_t number)
{
    Rng rng(8970 + number);
    for (const Farm::Standing& h : f.houses) {
        const HouseKind& kind = kHouses[h.kind];
        const Spot house = house_spot(f, h);
        build_house(house, kind);
        grass_around(f, h.at, h.turn, kind.wide, kind.deep, {kind.door_at - 1, kind.door_at + 1}, rng, 0.1f);
        // Beside the door, and below the downpipe.
        const float front = kind.deep / 2;
        for (const vec3 p : {vec3(kind.door_at + 0.68f, -0.02f, 0.30f), vec3(kind.door_at + 0.70f, -0.02f, 0.62f)}) if (rng.unit() < 0.75f) stand("flower pot", flower_pot(static_cast<int>(rng.next() % 4)), house.place(p + vec3(0, 0, front), rng.in(0, 360)));
        const auto before = [&](float x, float out, const char* name, int mesh, float turns) {
            const vec3 p = turned(h.turn) * vec3(x, 0, front + out);
            stand(name, mesh, spot_on(f, h.at + vec2(p.x, p.z), h.turn).place({}, turns));
        };
        before(kind.wide / 2 - 0.85f, 0.42f, "barrel", barrel(), 40);
        if (!f.open && rng.unit() < 0.6f) before(kind.door_at > 0 ? kind.door_at - 2.45f : kind.door_at + 2.45f, 0.06f, "bench", bench(), 0);
    }
    for (const Farm::Standing& b : f.barns) {
        const BarnKind& kind = kBarns[b.kind];
        const vec3 gate = turned(b.turn) * vec3(0, 0, kind.deep / 2 + 0.3f);
        Spot barn = spot_on(f, b.at, b.turn);
        barn.at.y = floor_height(f.spot.ground(b.at + vec2(gate.x, gate.z))) + 0.10f;
        build_barn(barn, kind);
        grass_around(f, b.at, b.turn, kind.wide, kind.deep, {-2.1f, 2.1f}, rng, 0.45f);
    }
    for (const Farm::Roof& r : f.sheds) shed(spot_on(f, r.at, r.turn), r.wide, r.deep);

    // Gravel, and between it and the grass no line.
    Box all = {vec2(1e9f), vec2(-1e9f)};
    for (const std::vector<Box>* boxes : {&f.gravel, &f.paths}) for (const Box& b : *boxes) all = {glm::min(all.low, b.low - 1.2f), glm::max(all.high, b.high + 1.2f)};
    file().object("yard", {{"yard", floor_mesh(f, all, f.open ? 0.30f : 0.45f, 3.2f, [&](vec2 p) { return in_yard(f, p) > -0.75f && in_any(f.built, p) < 0.4f && in_any(f.gardens, p) < 0.5f; }, [&](vec2 p) { return yard_height(f, p); })}});
    for (int i = 0; i < (f.open ? 1500 : number >= g_in_hamlet ? 90 : 350); ++i) {
        const vec2 p(rng.in(all.low.x, all.high.x), rng.in(all.low.y, all.high.y)), at = f.spot.ground(p);
        const float in = in_yard(f, p), chance = std::max(ramp(0.9f, -0.1f, in), 0.8f * overgrown(f, p)) * ramp(0.7f, 1.3f, off_the_ways(f, p)) + 0.02f;
        if (in < -0.25f || rng.unit() > chance || in_any(f.built, p) > -0.3f || beside_roads(at, 3) < 0.3f || std::abs(beside_track(at).across) < 1.8f) continue;
        const float u = rng.unit();
        stand("clump", clump_mesh(u < 0.60f ? Clump::Turf : u < 0.78f ? Clump::Plantain : u < 0.92f ? Clump::Clover : Clump::Dandelion, rng.next()),
              {.at = {at.x, yard_height(f, p) - 0.008f, at.y}, .turn = turned(rng.in(0, 360)), .scale = vec3(rng.in(0.45f, 0.95f))}, 0.55f);
    }
    for (float z = all.low.y; z < all.high.y; z += 0.88f) {
        for (float x = all.low.x; x < all.high.x; x += 0.88f) {
            const vec2 p = vec2(x, z) + vec2(rng.in(-0.2f, 0.2f), rng.in(-0.2f, 0.2f)), at = f.spot.ground(p);
            if (in_yard(f, p) < 0.3f || overgrown(f, p) < 0.62f || in_any(f.built, p) > -0.7f || in_shed(f, p) || beside_roads(at, 3) < 0.5f) continue;
            // Turned by any angle and smaller towards the edge, or one sees that it is squares.
            Place low = on_slope(at, 1, rng.in(0, 360), 0.55f + 0.5f * overgrown(f, p), {});
            const float wide = glm::mix(0.60f, 1.12f, ramp(0.62f, 0.95f, overgrown(f, p)));
            low.at.y = yard_height(f, p) - 0.012f, low.scale.x *= wide, low.scale.z *= wide;
            stand("short grass", short_grass(rng.next()), low, 0.4f);
        }
    }

    for (size_t i = 0; i < f.gardens.size(); ++i) garden(f, f.gardens[i], number + i);
    for (const Farm::Border& b : f.borders) {
        const vec2 from = f.spot.ground(b.from), to = f.spot.ground(b.to);
        if (b.kind == Farm::Hedge) hedge(from, to);
        else if (b.kind == Farm::Wall) low_wall(from, to);
        else if (b.kind != Farm::Laths) barrier(b.kind == Farm::Iron ? Barrier::Iron : b.kind == Farm::Boards ? Barrier::Boards : Barrier::Slabs, from, to);
        else fence(from, to);
    }
    for (const Farm::Gate& g : f.gates) garden_gate(f.spot.ground(g.at), f.spot.turn + g.turn, g.opens);
    for (const Farm::Flowers& w : f.flowers) flower_bed(spot_on(f, w.at, w.turn), w.length, w.tall);
    for (const Farm::Thing& t : f.things) put(f, t, rng);
    for (const vec2 a : f.apples) {
        const vec2 at = f.spot.ground(a + vec2(rng.in(-0.5f, 0.5f), rng.in(-0.5f, 0.5f)));
        stand("apple", tree_for(kApple, 25, rng), {.at = {at.x, floor_height(at) - 0.04f, at.y}, .turn = turned(rng.in(0, 360)), .scale = vec3(rng.in(0.82f, 1.10f))}, tree_sways(kApple, 25));
    }
}

struct Tended { Spot spot; vec2 right, back; Box box; Ground what; };
std::vector<Tended>& all_tended()
{
    static std::vector<Tended> all;
    return all;
}

}   // namespace

void tend(const Spot& s, vec2 low, vec2 high, Ground what)
{
    const vec2 middle(s.at.x, s.at.z);
    all_tended().push_back({s, s.ground({1, 0}) - middle, s.ground({0, 1}) - middle, {low, high}, what});
}

// book-begin: ground-at
Ground ground_at(vec2 at)
{
    for (const Tended& t : all_tended()) {
        const vec2 off = at - vec2(t.spot.at.x, t.spot.at.z);
        if (inside(t.box, {glm::dot(off, t.right), glm::dot(off, t.back)}) > 0) return t.what;
    }
    if (glm::distance(at, kHamlet) > 270 && from_sites(at) > 110) return Ground::Wild;
    float beside = -1e9f;
    for (const Farm& f : all_farms()) {
        if (glm::distance(at, f.middle) > f.reach) continue;
        const vec2 p = f.inside(at);
        const float in = inside(f.plot, p);
        if (in > 0) {
            const Ground of = ground_of(f, p);
            return of == Ground::Orchard && !clear_of_sites(at, 0.7f) ? Ground::Wild : of;            // no meadow on the gravel around a town
        }
        if (in > -9 && in_yard(f, p) > 0.12f) return Ground::Yard;          // a drive or a path reaches the way
        beside = std::max(beside, in);
    }
    return beside > -13 + 4 * noise2(at / 19.0f, 0, 0, 857) && clear_of_sites(at, 0.7f) ? Ground::Orchard : Ground::Wild;       // no field comes closer to a farm than its cows used to
}
// book-end: ground-at

float from_open_yards(vec2 at)
{
    float best = 1e9f;
    if (glm::distance(at, kHamlet) < 400) for (const Farm& f : all_farms()) if (f.open) best = std::min(best, off_the_ways(f, f.inside(at)));
    return best;
}

void farms()
{
    for (size_t i = 0; i < all_farms().size(); ++i) build(all_farms()[i], i);
    build_church({{kChurch.x, floor_height(kChurch + vec2(-5, 7)) + 0.40f, kChurch.y}, kChurchTurn});
}

// The current comes along the road on poles, with a lamp on every other one, and from the nearest pole to the gable of each house.
void wires()
{
    struct Pole { Spot spot; };
    std::vector<Pole> poles;
    beside_walked_roads(1.1f, 0.5f, [&](vec2 at, vec2 way) {
        const vec2 right(-way.y, way.x);
        if ((glm::distance(at, kHamlet) > 215 && from_sites(at) > 110) || from_sites(at) < 6 || beside_roads(at + 0.2f * right) < beside_roads(at) || ground_at(at) == Ground::Yard || ground_at(at + 1.2f * way) == Ground::Yard || ground_at(at - 1.2f * way) == Ground::Yard) return;      // on the south side, and in nobody's drive
        if (!poles.empty() && glm::distance(vec2(poles.back().spot.at.x, poles.back().spot.at.z), at) < 34) return;
        if (std::abs(beside_track(at).across) < 4) return;
        poles.push_back({{{at.x, floor_height(at), at.y}, glm::degrees(std::atan2(-way.y, way.x))}});
    });
    Kit lines;
    for (size_t i = 0; i < poles.size(); ++i) {
        stand("wire pole", wire_pole(i % 2 == 0), {.at = poles[i].spot.at, .turn = turned(poles[i].spot.turn)});
        if (i == 0 || (!sites().empty() && glm::distance(poles[i - 1].spot.at, poles[i].spot.at) > 60)) continue;         // that one stands beside another road
        lines.add("rubber", cable(poles[i - 1].spot.world(kCable), poles[i].spot.world(kCable), 0.55f));
    }
    for (const Farm& f : all_farms()) {
        for (const Farm::Standing& h : f.houses) {
            const HouseKind& kind = kHouses[h.kind];
            const Spot house = house_spot(f, h);
            float best = 1e9f;
            vec3 from{};
            const Pole* nearest = nullptr;
            for (const Pole& p : poles) for (const float side : {-1.0f, 1.0f}) {
                const vec3 at = house.world({side * (kind.wide / 2 + 0.05f), kind.eaves + 1.6f, 0.5f});
                if (const float away = glm::distance(at, p.spot.at); away < best) best = away, from = at, nearest = &p;
            }
            if (nearest == nullptr || best > 60) continue;
            lines.add("rubber", cable(nearest->spot.world(kCable), from, 0.012f * best));
        }
    }
    file().object("wires", lines.parts);
}

// ---- Life, and ways through it -------------------------------------------------------------------------------------------------

namespace {

std::string place_text(vec3 p) { return std::format("{:.2f} {:.3f} {:.2f}", p.x, p.y, p.z); }
const Farm& home_farm() { return all_farms().front(); }                       // the one that the track passes
const Farm& churchyard_plan() { return all_farms()[g_in_hamlet - 1]; }

}   // namespace

// steam.txt: smoke from one chimney. people.txt: two cats, one on the wall of the churchyard and one in the yard. hamlet.txt: a walk from the track through the garden and the yard, past the square to the door of the church.
bool write_life(const std::filesystem::path& dir)
{
    std::string smoke = "# Smoke over the hamlet, with --set steam=1 (src/base/steam.h). Written by make_land.\n# x y z  radius  height  density  speed  lean_x lean_z\n";
    for (const Farm& f : all_farms()) {
        for (const Farm::Standing& h : f.houses) {
            if (h.kind != 4) continue;
            const HouseKind& kind = kHouses[h.kind];
            const vec3 top = house_spot(f, h).world({0.21f * kind.wide, kind.eaves + kind.steep * kind.deep / 2 + kThick + 0.95f, 0});
            smoke += place_text(top) + "  0.20 8.0 3.2 0.9   3.6 -1.2\n";
            break;
        }
    }
    const Farm &farm = home_farm(), &yard = churchyard_plan();
    const auto on = [](const Farm& f, vec2 p, float lift = 0) { const vec2 w = f.spot.ground(p); return vec3(w.x, foot_height(f, p) + lift, w.y); };
    std::string life = "# Two cats, with --set people=1 (src/base/people.h). Written by make_land.\ncast assets/models/cat/cat.gltf        # looked for in all folders above this one\n";
    // A foot goes where this file says that the ground is, so there is a point for every half metre. But turning towards the first one takes some steps.
    const auto along = [&](std::initializer_list<vec2> points) {
        std::string text;
        for (const vec2* p = points.begin(); p + 1 != points.end(); ++p) {
            const int n = static_cast<int>(glm::distance(p[0], p[1]) / 0.5f) + 1;
            for (int k = p == points.begin() ? 4 : 1; k <= n; ++k) text += "  " + place_text(on(farm, glm::mix(p[0], p[1], static_cast<float>(k) / static_cast<float>(n))));
        }
        return text;
    };
    life += std::format("person mouser cat\n  tint 0.42 0.40 0.38\n  from {} {:.0f}\n  stands sit_wash sit_look\n  walks{}\n  stands sit_look\n  walks{}\n", place_text(on(farm, {17.0f, -9.4f})), farm.spot.turn + 160,
                        along({{17.0f, -9.4f}, {17.6f, -6.5f}, {19.6f, -3.6f}, {21.6f, -2.2f}}), along({{21.6f, -2.2f}, {20.2f, -4.6f}, {18.2f, -7.6f}, {17.0f, -9.4f}}));
    const vec2 wall = yard.spot.ground({21, 2.4f});
    life += std::format("person watcher cat\n  tint 1.10 0.84 0.62\n  from {} {:.0f}\n  stands sit_look sit_still sit_wash\n", place_text({wall.x, floor_height(wall) + 0.99f, wall.y}), yard.spot.turn - 90);

    // From plan to plan, each point with the farm that it is counted from.
    std::vector<vec3> way;
    const auto go = [&](const Farm& f, std::initializer_list<vec2> points) { for (const vec2 p : points) way.push_back(on(f, p)); };
    go(farm, {{-0.7f, 30}, {-0.6f, 14}, {0.6f, 10.6f}, {2.2f, 9.72f}, {5, 9.7f}, {7.85f, 9.5f}, {8, 7.5f}, {8, 4.6f}, {8.6f, 1.5f}, {11.5f, -3.0f}, {12.2f, -6.2f}, {10.5f, -7.6f}, {6, -5.6f}, {1.5f, -4.4f}});
    vec2 to;
    for (const float along : {1072.0f, 1090.0f, 1104.0f}) { const vec2 at = on_track(along, to); way.push_back({at.x, floor_height(at) + 0.05f, at.y}); }
    go(yard, {{26.5f, 6.4f}, {21, 6.35f}, {16, 6.45f}, {2, 6.45f}, {-3.6f, 6.6f}, {-6.1f, 7.2f}});
    std::string walk = "# Into the hamlet: through the garden of the first farm, over its yard, up the track and to the door of the church. seconds x y z yaw pitch\n";
    const std::vector<vec3> line = curve(way, 6);
    float seconds = 0, next = 0, yaw = 0;
    for (size_t i = 0; i < line.size(); ++i) {
        if (i > 0) seconds += glm::distance(vec2(line[i].x, line[i].z), vec2(line[i - 1].x, line[i - 1].z)) / 1.35f;
        if (seconds < next && i + 1 < line.size()) continue;
        next = seconds + 0.45f;
        const vec3 ahead = line[std::min(i + 5, line.size() - 1)] - line[i > 0 && i + 1 == line.size() ? i - 1 : i];
        const float wanted = glm::length(vec2(ahead.x, ahead.z)) > 0.05f ? glm::degrees(std::atan2(-ahead.x, -ahead.z)) : yaw;
        yaw = i == 0 ? wanted : yaw + std::remainder(wanted - yaw, 360.0f);
        walk += std::format("{:.2f} {:.2f} {:.2f} {:.2f} {:.1f} -3\n", seconds, line[i].x, line[i].y + 1.65f, line[i].z, yaw);
    }
    // There one stops, turns to the door and looks up at the tower.
    const float to_door = yaw + std::remainder(yard.spot.turn - yaw, 360.0f);
    for (const auto& [later, turned_by, pitch] : {std::array{1.0f, 0.35f, -3.0f}, {2.2f, 1.0f, 2.0f}, {3.6f, 1.0f, 8.0f}, {6.2f, 0.66f, 36.0f}, {8.5f, 0.66f, 36.0f}}) {
        const vec3 at = line.back();
        walk += std::format("{:.2f} {:.2f} {:.2f} {:.2f} {:.1f} {:.0f}\n", seconds + later, at.x, at.y + 1.65f, at.z, glm::mix(yaw, to_door, turned_by), pitch);
    }
    bool written = true;
    for (const auto& [name, text] : {std::pair<const char*, const std::string&>{"steam.txt", smoke}, {"people.txt", life}, {"hamlet.txt", walk}}) {
        std::ofstream out(dir / name, std::ios::binary);
        written = written && (out << text).good();
    }
    return written;
}

}   // namespace land
