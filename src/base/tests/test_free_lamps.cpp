// Lamps that travel, change, appear and vanish (base/free_lamps.h, shaders/free_lamps.slang, free_cells.slang), without a GPU: their handles, the
// script that stands in for a game, the table and the cells they are drawn from, and whether what is drawn is right on average.
#include "base/lamp_script.h"
#include "base/log.h"
#include "base/tests/free_lamps_on_cpu.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

extern "C" void ask_free(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

using glm::dvec3;
using glm::vec3;
using glm::vec4;

int g_failures = 0;
void expect(bool ok, const std::string& what)
{
    std::printf("%s %s\n", ok ? "  ok" : "FAIL", what.c_str());
    if (!ok) ++g_failures;
}
std::string text(const char* format, auto... values)
{
    char line[320];
    std::snprintf(line, sizeof(line), format, values...);
    return line;
}

// As in free_lamps.slang.
enum Mistake : uint32_t { kConeForgotten = 960, kOthersUnpaid, kOthersTwice, kChanceUnpaid, kSecondAlone, kNarrowBlocks };

struct Asked {
    vec4 origin, normal, viewer, color;
};
struct Answer {
    vec4 mean, squares;
};

struct Lamps {
    std::vector<FreeLamp> lamps;
    CpuFreeLamps card;
    FreeLampsRef ref;

    Lamps(std::vector<FreeLamp> all, vec3 eye, uint32_t mistake = 0) : lamps(std::move(all)), ref(card.draw(lamps, eye, mistake)) {}
    static void run(CpuEntry entry, uint32_t count, const void* push)
    {
        CpuGroups groups = {{0, 0, 0}, {count, 1, 1}};
        entry(&groups, nullptr, &push);
    }
    std::vector<Answer> ask(const std::vector<Asked>& asked, uint32_t mistake = 0) const
    {
        std::vector<Answer> answers(asked.size());
        const struct {
            FreeLampsRef lamps;
            const Asked* asked;
            Answer* answers;
            uint32_t mistake, count;
        } push = {ref, asked.data(), answers.data(), mistake, static_cast<uint32_t>(asked.size())};
        run(ask_free, push.count, &push);
        return answers;
    }
};

std::vector<FreeLamp> many_lamps(uint32_t count, float reach, uint32_t seed)
{
    std::mt19937 random(seed);
    const auto next = [&] { return static_cast<float>(random() >> 8) / 16777216.0f; };
    std::vector<FreeLamp> out;
    for (uint32_t i = 0; i < count; ++i) {
        const float x = next(), y = next(), z = next(), power = next(), r = next(), g = next(), b = next();
        FreeLamp l = {.place = {(2 * x - 1) * reach, 0.5f + 5 * y, (2 * z - 1) * reach}, .radius = 0.02f + 0.05f * r, .light = std::pow(10.0f, 2 * power) * vec3(0.4f + r, 0.4f + g, 0.4f + b)};
        if (i % 3 == 0) {
            l.ahead = {2 * next() - 1, next() - 1, 2 * next() - 1.01f};
            l.cone = 20 + 40 * next();
            l.edge = l.cone * 0.6f;
        }
        out.push_back(l);
    }
    return out;
}

// The mean cosine to a ball at a surface behind which some of it has sunk: 0 for that part.
double cosine_to_ball(dvec3 w, double sin2, dvec3 n)
{
    const double open = sin2 / (1 + std::sqrt(1 - sin2));
    const dvec3 side = glm::normalize(glm::cross(w, std::abs(w.y) < 0.9 ? dvec3(0, 1, 0) : dvec3(1, 0, 0))), other = glm::cross(w, side);
    constexpr int kSteps = 200;
    double sum = 0;
    for (int i = 0; i < kSteps; ++i) {
        const double cos_a = 1 - (i + 0.5) / kSteps * open, sin_a = std::sqrt(1 - cos_a * cos_a);
        for (int k = 0; k < kSteps; ++k) {
            const double phi = 2 * glm::pi<double>() * (k + 0.5) / kSteps;
            sum += std::max(glm::dot(cos_a * w + sin_a * (std::cos(phi) * side + std::sin(phi) * other), n), 0.0);
        }
    }
    return sum / (kSteps * kSteps) * 2 / (1 + std::sqrt(1 - sin2));
}

// All lamps together at a place, worked out here: what the choice has to come to on average. exactly: as the reference; the others light by a lamp's middle alone.
dvec3 arrives_from_all(const std::vector<FreeLamp>& lamps, dvec3 origin, dvec3 n, bool exactly)
{
    dvec3 sum(0);
    for (const FreeLamp& l : lamps) {
        const dvec3 way = dvec3(l.place) - origin;
        const double d = glm::length(way), sin2 = l.radius * l.radius / (d * d);
        double cosine = std::max(glm::dot(way / d, n), 0.0);
        if (sin2 >= 1) continue;
        if (exactly) cosine = cosine_to_ball(way / d, sin2, n);
        double share = 1;
        if (l.cone > 0) {
            const double turned = -glm::dot(way / d, glm::normalize(dvec3(l.ahead))), outer = std::cos(glm::radians(static_cast<double>(l.cone))), inner = std::cos(glm::radians(static_cast<double>(l.edge)));
            share = std::clamp((turned - outer) / (inner - outer), 0.0, 1.0);
            share *= share;
        }
        sum += dvec3(l.light) * (cosine * share / (d * d));
    }
    return sum;
}

void test_handles()
{
    std::printf("handles\n");
    FreeLamps lamps;
    const Handle a = lamp_add(lamps, {.place = {1, 0, 0}}), b = lamp_add(lamps, {.place = {2, 0, 0}}), c = lamp_add(lamps, {.place = {3, 0, 0}});
    expect(a && b && c && lamps.lamps.size() == 3, "three lamps are there");
    expect(lamp_remove(lamps, a) && lamps.lamps.size() == 2, "one goes");
    expect(!lamp_find(lamps, a) && lamp_find(lamps, b)->place.x == 2 && lamp_find(lamps, c)->place.x == 3, "the others are still found, and it is not");
    expect(!lamp_remove(lamps, a) && !lamp_change(lamps, a, {}) && lamps.lamps.size() == 2, "its handle does nothing any more");
    const Handle d = lamp_add(lamps, {.place = {4, 0, 0}});
    expect(d.number == a.number && d.turn != a.turn && !lamp_find(lamps, a) && lamp_find(lamps, d)->place.x == 4, "whoever gets its number has another handle");
    expect(lamp_change(lamps, c, {.place = {5, 0, 0}}) && lamp_find(lamps, c)->place.x == 5 && lamp_find(lamps, b)->place.x == 2, "a change reaches the right one");
    expect(!lamp_find(lamps, {}) && !lamp_remove(lamps, {}) && !lamp_find(lamps, {1000, 1}), "no handle, no lamp");

    const float nan = std::nanf("");
    const FreeLamp wrong[] = {{.place = {nan, 0, 0}}, {.radius = 0}, {.radius = nan}, {.light = {-1, 0, 0}}, {.light = {INFINITY, 0, 0}}, {.cone = 100}, {.ahead = {0, 0, 0}, .cone = 20}, {.ahead = {nan, 0, 0}, .cone = 20}, {.cone = 20, .edge = nan}};
    bool all = true;
    for (const FreeLamp& w : wrong) all = all && !lamp_add(lamps, w) && !lamp_change(lamps, b, w);
    expect(all && lamps.lamps.size() == 3 && lamp_find(lamps, b)->place.x == 2, "what is no lamp is refused, and a lamp stays as it was");
    while (lamps.lamps.size() < kMostFreeLamps) lamp_add(lamps, {});
    expect(!lamp_add(lamps, {}) && lamps.lamps.size() == kMostFreeLamps, "one too many is refused");
    // Come and go at random, beside a plain list that remembers everything.
    std::mt19937 random(3);
    std::vector<std::pair<Handle, float>> known;
    FreeLamps some;
    bool right = true;
    for (int i = 0; i < 20000; ++i) {
        if (known.size() < 40 && random() % 2 == 0) {
            known.push_back({lamp_add(some, {.place = {static_cast<float>(i), 0, 0}}), static_cast<float>(i)});
        } else if (!known.empty()) {
            const size_t which = random() % known.size();
            right = right && lamp_find(some, known[which].first)->place.x == known[which].second && lamp_remove(some, known[which].first) && !lamp_find(some, known[which].first);
            known.erase(known.begin() + static_cast<std::ptrdiff_t>(which));
        }
    }
    for (const auto& [handle, x] : known) right = right && lamp_find(some, handle)->place.x == x;
    expect(right && some.lamps.size() == known.size() && some.turns.size() <= 40, "20,000 that come and go are never mixed up");
}

void test_day()
{
    std::printf("by day\n");
    const std::vector<FreeLamp> lamps = {{.light = {300, 280, 250}}, {.light = {0, 0, 0}}, {.light = {1, 1, 1}}, {.light = {2, 2, 2}}};
    const auto brights = [&](float noticed) {
        std::string all;
        for (const FreeLamp& l : lamps_noticed(lamps, noticed)) all += text("%g ", static_cast<double>(l.light.x));
        return all;
    };
    expect(brights(0) == "300 1 2 ", "by night whatever shines counts, and a lamp that is out does not");
    expect(brights(5.6f) == "300 2 ", "by day a torch does, and a candle not");
}

void test_script()
{
    std::printf("script\n");
    const auto refused_in = [](const char* lines) {
        LampScript script;
        uint32_t line = 0;
        return parse_lamp_script(lines, script, line) ? 0u : line;
    };
    LampScript script;
    uint32_t line = 9;
    const char* const good = "# a car and a torch\n"
                             "1 2.0  0 1 0  90 0  10 20 30  0.05  30 10\n"
                             "1 4.0  8 1 0  90 0  30 20 10  0.05  30 10   # further on\n"
                             "\n"
                             "7 held 0.2 -0.3 -0.1  0 0  5 5 5  0.02\n";
    expect(parse_lamp_script(good, script, line) && line == 0 && script.lamps.size() == 2, "is read");
    expect(refused_in("1 2 0 1 0 90 0 10 20 30") == 1 && refused_in("1 2 0 1 0 90 0 10 20 30 0.05 30") == 1 && refused_in("\n1 2 0 1 0 0 0 1 1 1 0\n") == 2 && refused_in("a 2 0 1 0 0 0 1 1 1 1") == 1 &&
               refused_in("1 2 0 1 0 0 0 1 1 1 1\n1 2 0 1 0 0 0 1 1 1 1") == 2 && refused_in("1 held 0 1 0 0 0 1 1 1 1\n1 3 0 1 0 0 0 1 1 1 1") == 2 && refused_in("1 2 0 1 0 0 0 1 1 1 1\n1 3 0 1 0 0 0 1 1 1 1 30 10") == 2 &&
               refused_in("1 2 0 1 0 0 0 1 1 1 1 2 3 4") == 1,
           "too few or too many numbers, no radius, no number, time that stands still, two hands and a cone out of nothing are refused, with their line");
    expect(!parse_lamp_script("1 2", script, line) && script.lamps.size() == 2, "and what was read before stays");

    FreeLamps lamps;
    const glm::mat4 view = glm::inverse(glm::mat4({0, 0, -1, 0}, {0, 1, 0, 0}, {1, 0, 0, 0}, {10, 2, 0, 1}));      // stands at (10, 2, 0) and looks along -x
    lamp_script_play(script, 1, view, lamps);
    expect(lamps.lamps.size() == 1, "before its first line a lamp is not there");
    const FreeLamp held = lamps.lamps[0];
    expect(glm::distance(held.place, vec3(9.9f, 1.7f, -0.2f)) < 1e-5f && glm::distance(held.ahead, vec3(-1, 0, 0)) < 1e-5f, "a torch is where the hand is, and shines where one looks");
    lamp_script_play(script, 2.5, view, lamps);
    const Handle car = script.there[1];
    expect(lamps.lamps.size() == 2 && glm::distance(lamp_find(lamps, car)->place, vec3(2, 1, 0)) < 1e-5f && glm::distance(lamp_find(lamps, car)->light, vec3(15, 20, 25)) < 1e-4f && glm::distance(lamp_find(lamps, car)->ahead, vec3(-1, 0, 0)) < 1e-5f,
           "on the way it is as far as the time is");
    lamp_script_play(script, 4, view, lamps);
    expect(script.there[1] == car && lamp_find(lamps, car)->place.x == 8, "it is the same lamp until its last line");
    lamp_script_play(script, 4.01, view, lamps);
    expect(lamps.lamps.size() == 1 && !lamp_find(lamps, car), "and then it is gone");
    lamp_script_play(script, 3, view, lamps);
    expect(lamps.lamps.size() == 2, "if the clock goes back, it is there again");
}

void test_table()
{
    std::printf("the table\n");
    std::vector<FreeLamp> lamps = many_lamps(300, 50, 1);
    lamps[7].light = {};
    float whole = 0;
    const std::vector<FreeSlot> table = free_lamp_table(lamps, whole);
    std::vector<double> chance(lamps.size());
    for (size_t i = 0; i < table.size(); ++i) {
        chance[i] += table[i].own / static_cast<double>(table.size());
        chance[table[i].other] += (1 - table[i].own) / static_cast<double>(table.size());
    }
    double worst = 0;
    for (size_t i = 0; i < lamps.size(); ++i) worst = std::max(worst, std::abs(chance[i] - glm::dot(lamps[i].light, vec3(0.2126f, 0.7152f, 0.0722f)) / whole));
    expect(worst < 1e-6, text("each lamp is drawn as often as its share of all light (worst %.1e off)", worst));
}

// What a cell should hold, worked out lamp by lamp.
double weight_of(const FreeLamp& l, dvec3 middle, double size)
{
    const double half_way = 0.5 * std::sqrt(3.0) * size;
    const dvec3 way = middle - dvec3(l.place);
    const double away = glm::length(way);
    if (l.cone > 0 && away > half_way) {
        const double angle = std::acos(std::clamp(glm::dot(way / away, glm::normalize(dvec3(l.ahead))), -1.0, 1.0)) - std::asin(half_way / away);
        if (angle > glm::radians(static_cast<double>(l.cone))) return 0;
    }
    const double d = std::max(away - half_way, 0.5 * half_way);
    return glm::dot(dvec3(l.light), dvec3(0.2126, 0.7152, 0.0722)) / (d * d);
}
struct CellFaults {
    uint32_t missing = 0, chances = 0, order = 0, most_in_block = 0;
    uint64_t kept = 0;          // in all blocks together
};
CellFaults cell_faults(const Lamps& l, vec3 eye)
{
    CellFaults out;
    for (const FreeBlock& b : l.card.blocks) {
        uint32_t kept = 0;
        for (uint32_t w = 0; w < (l.ref.count + 31) / 32; ++w) kept += static_cast<uint32_t>(std::popcount(b.keeps[w]));
        out.most_in_block = std::max(out.most_in_block, kept);
        out.kept += kept;
    }
    for (uint32_t level = 0; level < kFreeLevels; ++level) {
        const double size = kFinestCell * std::pow(4.0, level);
        const dvec3 corner = (glm::floor(dvec3(eye) / size) - dvec3(kFreeCells / 2u)) * size;
        for (uint32_t i = 0; i < kCellsOfLevel; ++i) {
            const glm::uvec3 cell = {i % kFreeCells.x, i / kFreeCells.x % kFreeCells.y, i / (kFreeCells.x * kFreeCells.y)}, block = cell / 4u, in = cell & 3u;
            const uint32_t number = (((level * (kFreeCells.z / 4) + block.z) * (kFreeCells.y / 4) + block.y) * (kFreeCells.x / 4) + block.x) * 64 + in.z * 16 + in.y * 4 + in.x;
            const dvec3 middle = corner + (dvec3(cell) + 0.5) * size;
            std::vector<double> weights;
            for (const FreeLamp& lamp : l.lamps) weights.push_back(weight_of(lamp, middle, size));
            std::vector<double> best = weights;
            std::sort(best.rbegin(), best.rend());
            const FreeCell& c = l.card.cells[number];
            uint32_t chances = 0, there = 0;
            double before = 1e30;
            for (uint32_t k = 0; k < kFreeBest; ++k) {
                const uint32_t lamp = c.best[k / 2] >> (16 * (k & 1)) & 0xffff;
                chances += c.chances[k / 4] >> (8 * (k & 3)) & 0xff;
                const double its = lamp == kNoFreeLamp ? 0 : lamp < weights.size() ? weights[lamp] : -1;
                // Two that are as strong as each other may change places, and rounding decides at the edge of a cone.
                if (std::abs(its - best[k]) > 1e-3 * best[k]) ++out.missing;
                if (its > before * 1.001) ++out.order;
                before = its;
                if (lamp != kNoFreeLamp) ++there;
            }
            const bool others = best.size() > kFreeBest && best[kFreeBest] > 0;
            if (there == 0 ? chances != 0 : others ? chances >= 255 || chances < 90 : there < kFreeBest && chances != 255) ++out.chances;
        }
    }
    return out;
}
void test_cells()
{
    std::printf("cells\n");
    const vec3 eye(3.4f, 1.7f, -2.6f);
    for (const auto& [count, reach] : {std::pair(9u, 10.0f), std::pair(40u, 12.0f), std::pair(300u, 60.0f), std::pair(512u, 20.0f)}) {
        const Lamps l(many_lamps(count, reach, count), eye);
        const CellFaults f = cell_faults(l, eye);
        // Of 393,216 entries. At the edge of a cone the shader's 32 bits may say something else.
        expect(f.missing <= 20 && f.order == 0 && f.chances == 0,
               text("%u lamps: each cell holds its strongest (%u entries differ), in their order, with chances that add up; %.0f of them are looked at in a block on average, at most %u", count, f.missing, static_cast<double>(f.kept) / kFreeBlocks, f.most_in_block));
    }
    const Lamps wrong(many_lamps(300, 60, 300), eye, kNarrowBlocks);
    expect(cell_faults(wrong, eye).missing > 200, text("mistake %u is noticed: %u entries differ", kNarrowBlocks, cell_faults(wrong, eye).missing));
}

void test_ball()
{
    std::printf("a ball\n");
    // Rays reach its near side, spread evenly over the angle under which it is seen: then the mean cosine is halfway between 1 and that of its edge. What
    // it lacks to 1 is asked for: far away that is little.
    std::vector<Asked> asked;
    const std::vector<double> distances = {0.06, 0.1, 0.5, 3, 40};
    for (const double d : distances) asked.push_back({vec4(static_cast<float>(d), 1, 0, 200000), {}, {}, {0, 0, 0, 2}});
    const std::vector<Answer> got = Lamps({{.place = {0, 1, 0}, .radius = 0.05f}}, {}).ask(asked);
    for (size_t i = 0; i < distances.size(); ++i) {
        const double sin2 = 0.0025 / (distances[i] * distances[i]), lacks = sin2 / (1 + std::sqrt(1 - sin2)) / 2;
        const double beyond = got[i].mean.x * 0.05;
        expect(std::abs(got[i].mean.y - lacks) < 6e-3 * lacks && beyond >= -1e-5 && beyond < 0.0011 * distances[i] + 1e-4 && got[i].mean.z > 0.999 * distances[i] - 0.0501 && got[i].mean.z < distances[i],
               text("from %.2f m: rays end %.2f mm before it, the mean cosine lacks %.3e to 1, as it should %.3e", distances[i], beyond * 1000, static_cast<double>(got[i].mean.y), lacks));
    }
}

// How many standard errors the worst place is off, and by which share.
struct Off {
    double errors = 0, share = 0;
    size_t clearly = 0;         // places that are off by more than 5 of them and 1 %
};
// way: Asked::color.w.
Off how_far_off(const Lamps& l, float way, uint32_t mistake)
{
    std::mt19937 random(11);
    const auto next = [&] { return static_cast<float>(random() >> 8) / 16777216.0f; };
    constexpr float kDraws = 60000;
    std::vector<Asked> asked;
    for (int i = 0; i < 60; ++i) {
        const vec3 n = glm::normalize(vec3(next() - 0.5f, 0.2f + next(), next() - 0.5f)), v = glm::normalize(n + 0.9f * glm::normalize(vec3(next() - 0.5f, next() - 0.5f, next() - 0.5f)));
        const float x = 24 * next() - 12, y = 2 * next(), z = 24 * next() - 12, roughness = 0.1f + 0.9f * next(), metallic = i % 5 == 0 ? 1.0f : 0.0f;
        asked.push_back({vec4(x, y, z, kDraws), vec4(n, roughness), vec4(v, metallic), {0.6f, 0.5f, 0.4f, way}});
    }
    const std::vector<Answer> got = l.ask(asked, mistake);
    Off off;
    for (size_t i = 0; i < asked.size(); ++i) {
        const dvec3 right = arrives_from_all(l.lamps, dvec3(asked[i].origin), dvec3(asked[i].normal), way == 3);
        const double mean = got[i].mean.y, error = std::sqrt(std::max(static_cast<double>(got[i].squares.y) - mean * mean, 0.0) / kDraws) + 2e-4 * right.y;
        if (right.y <= 0) continue;
        const double errors = std::abs(mean - right.y) / error, share = std::abs(mean - right.y) / right.y;
        off.errors = std::max(off.errors, errors);
        if (errors > 5) off.share = std::max(off.share, share);
        if (errors > 5 && share > 0.01) ++off.clearly;
    }
    return off;
}
void test_choice()
{
    std::printf("the choice, on average\n");
    const std::vector<FreeLamp> few = many_lamps(6, 8, 21), many = many_lamps(60, 14, 22);
    for (const auto* lamps : {&few, &many}) {
        const Lamps l(*lamps, {0, 1.7f, 0});
        for (const auto& [way, what] : {std::pair(0.0f, "two of them where one looks"), std::pair(4.0f, "three of them where one looks"), std::pair(1.0f, "one of them after a bounce"), std::pair(3.0f, "one of all, in the reference")}) {
            const Off off = how_far_off(l, way, 0);
            expect(off.errors < 5, text("%zu lamps, %s: right to %.1f standard errors at the worst of 60 places", lamps->size(), what, off.errors));
        }
    }
    const struct {
        uint32_t mistake;
        const std::vector<FreeLamp>* lamps;
        bool one;
    } wrong[] = {{kConeForgotten, &few, false}, {kConeForgotten, &many, true}, {kOthersUnpaid, &many, false}, {kOthersTwice, &many, false}, {kChanceUnpaid, &many, true}, {kChanceUnpaid, &few, true}, {kSecondAlone, &many, false}, {kSecondAlone, &few, false}};
    for (const auto& w : wrong) {
        const Off off = how_far_off(Lamps(*w.lamps, {0, 1.7f, 0}), w.one ? 1.0f : 0.0f, w.mistake);
        expect(off.clearly >= 5, text("mistake %u with %zu lamps%s is noticed at %zu of 60 places", w.mistake, w.lamps->size(), w.one ? ", one of them," : "", off.clearly));
    }
}

}   // namespace

int main()
{
    test_handles();
    test_script();
    test_day();
    test_table();
    test_ball();
    test_cells();
    test_choice();
    std::printf("%d failure(s)\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
