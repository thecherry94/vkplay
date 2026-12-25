// How used things look (base/ages.h, shaders/aged.slang), without a GPU: where the ground is along a foot, against rays that look
// straight down; that a pixel finds its marks through the grid; and what the shader makes of a surface: the same on a thing that has
// moved, from near and far, and after a bounce.
//   test_ages                      the tests
//   test_ages look <file.gltf>     what of a scene stands on which ground, to read through after a change to it
#include "base/ages.h"
#include "base/model.h"
#include "base/tests/cpu_shader.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <random>
#include <string>

extern "C" void cs_aged(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

int g_failures = 0;
void expect(bool ok, const std::string& what)
{
    std::printf("%s %s\n", ok ? "  ok" : "FAIL", what.c_str());
    if (!ok) ++g_failures;
}
std::string text(const char* format, auto... values)
{
    char line[256];
    std::snprintf(line, sizeof(line), format, values...);
    return line;
}

// ---- A street ----------------------------------------------------------------------

enum Of : uint32_t { kStone, kPlaster, kEnamel, kPlastic, kNew };       // materials; stone is what one stands on
struct Street {
    ModelData data;
    Street()
    {
        data.materials.resize(5);
        for (MaterialData& m : data.materials) m.metallic = 0;
        data.materials[kPlaster].age = 0.85f, data.materials[kPlaster].pale = 0.3f, data.materials[kPlaster].porosity = 0.9f;
        data.materials[kEnamel].age = 0.75f, data.materials[kEnamel].pale = 0.1f, data.materials[kEnamel].rust = 0.62f;
        data.materials[kPlastic].age = 0.60f, data.materials[kPlastic].pale = 0.1f;
    }
    // A box with its lower end at y = 0 of the mesh, in the middle of x and z. Returns the mesh.
    uint32_t box(glm::vec3 size, Of material)
    {
        const auto first = static_cast<uint32_t>(data.vertices.size()), index = static_cast<uint32_t>(data.indices.size());
        for (int axis = 0; axis < 3; ++axis) {
            for (const float side : {-1.0f, 1.0f}) {
                glm::vec3 n(0), a(0), b(0);
                n[axis] = side, a[(axis + 1) % 3] = 1, b[(axis + 2) % 3] = side;
                const auto corner = static_cast<uint32_t>(data.vertices.size());
                for (const auto& [u, v] : {std::pair{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}}) data.vertices.push_back({.position = (n + a * u + b * v) * size * 0.5f + glm::vec3(0, size.y * 0.5f, 0), .normal = n});
                for (const uint32_t k : {0, 1, 2, 0, 2, 3}) data.indices.push_back(corner - first + k);
            }
        }
        data.primitives.push_back({index, 36, first, 24, material, glm::vec3(-size.x, 0, -size.z) * 0.5f + glm::vec3(0), glm::vec3(size.x * 0.5f, size.y, size.z * 0.5f)});
        data.meshes.push_back({.first_primitive = static_cast<uint32_t>(data.primitives.size() - 1), .primitive_count = 1});
        return static_cast<uint32_t>(data.meshes.size() - 1);
    }
    uint32_t place(uint32_t mesh, glm::vec3 at, float turn = 0)
    {
        const auto number = static_cast<uint32_t>(data.instances.size());
        const glm::mat4 world = glm::rotate(glm::translate(glm::mat4(1), at), glm::radians(turn), glm::vec3(0, 1, 0));
        data.nodes.push_back({.mesh = mesh, .first_instance = number, .world = world});
        data.instances.push_back({data.meshes[mesh].first_primitive, world});
        return number;
    }
};

// Straight down from a place: the highest ground between two heights, triangle by triangle, as slowly as it can be done.
float ground_below(const ModelData& data, glm::dvec2 at, double from, double to)
{
    double best = -1e9;
    for (const Instance& instance : data.instances) {
        const Primitive& part = data.primitives[instance.primitive];
        if (part.material != kStone) continue;
        for (uint32_t i = 0; i < part.index_count; i += 3) {
            glm::dvec3 p[3];
            for (int k = 0; k < 3; ++k) p[k] = glm::dmat4(instance.world) * glm::dvec4(glm::dvec3(data.vertices[part.first_vertex + data.indices[part.first_index + i + k]].position), 1);
            const glm::dvec3 e1 = p[1] - p[0], e2 = p[2] - p[0], n = glm::cross(e1, e2);
            if (std::abs(n.y) < 1e-9) continue;
            const double height = p[0].y - (n.x * (at.x - p[0].x) + n.z * (at.y - p[0].z)) / n.y;
            const glm::dvec3 q = glm::dvec3(at.x, height, at.y);
            bool inside = true;
            for (int k = 0; k < 3; ++k) inside = inside && glm::dot(glm::cross(p[(k + 1) % 3] - p[k], q - p[k]), n) >= -1e-9;
            if (inside && height <= from && height >= to) best = std::max(best, height);
        }
    }
    return static_cast<float>(best);
}

// Mistakes of the shader, as in aged.slang.
constexpr uint32_t kDirtStaysBehind = 724, kDirtTooFine = 725, kChalkOnEnamel = 726, kStreaksEverywhere = 727, kNewLater = 728, kGroundAtZero = 729, kRustAnywhere = 730;

// ---- Asking the shader ---------------------------------------------------------------

enum Kind { kClose = 0, kMoved = 1, kBounced = 2, kGround = 3 };
struct Asked {
    glm::vec3 position = {};
    float kind = kClose;
    glm::vec3 facing = {0, 0, 1};
    float footprint = 0.001f;
    glm::vec3 color = glm::vec3(0.4f);
    float metallic = 0;
    float roughness = 0.5f, porosity = 0.9f;
    uint32_t number = 0, unused = 0;
};
struct Answer {
    glm::vec3 color;
    float metallic;
    glm::vec3 normal;
    float roughness;
};
static_assert(sizeof(Asked) == 64 && sizeof(Answer) == 32);

AgeData seen(const AgesFound& a, uint32_t mistake = 0, float much = 1) { return ages_on_cpu(a, much, mistake); }
std::vector<Answer> ask(const AgeData& age, std::vector<Asked> asked, const GpuInstance& instance = {})
{
    const size_t wanted = asked.size();
    const auto rows = static_cast<uint32_t>((asked.size() + 1023) / 1024);
    asked.resize(size_t{(rows + 7) / 8 * 8} * 1024, asked.back());
    std::vector<Answer> answers(asked.size());
    const struct {
        const AgeData* age;
        const Asked* asked;
        Answer* answers;
        const GpuInstance* instance;
    } push = {&age, asked.data(), answers.data(), &instance};
    const void* globals = &push;
    cpu_dispatch(cs_aged, {1024, rows}, [&](const auto& go) { go(&globals); });
    answers.resize(wanted);
    return answers;
}
double brightness(glm::vec3 c) { return glm::dot(glm::dvec3(c), glm::dvec3(0.2126, 0.7152, 0.0722)); }

// ---- The foot ------------------------------------------------------------------------

constexpr float kKerb = 0.112f;
// How far the ground that the shader finds along the foot of things is off, at worst, and how many places it finds ground where there is none, or none
// where there is some. Within 13 cm of a step one of the two heights is right.
struct Feet {
    double worst = 0;
    int wrong = 0, places = 0;
};
void add_foot(const Street& s, const AgesFound& ages, uint32_t mistake, uint32_t number, Feet& feet)
{
    const Instance& instance = s.data.instances[number];
    const Primitive& part = s.data.primitives[instance.primitive];
    const glm::vec3 half = (part.max - part.min) * 0.5f;
    std::vector<Asked> asked;
    std::vector<std::pair<float, float>> right;
    for (int side = 0; side < 4; ++side) {
        const glm::vec3 n = glm::mat3(instance.world) * (side == 0 ? glm::vec3(1, 0, 0) : side == 1 ? glm::vec3(-1, 0, 0) : side == 2 ? glm::vec3(0, 0, 1) : glm::vec3(0, 0, -1));
        for (int i = 0; i <= 200; ++i) {
            const float t = 0.98f * (static_cast<float>(i) / 100 - 1);
            const glm::vec3 local = side < 2 ? glm::vec3(side == 0 ? half.x : -half.x, 1, t * half.z) : glm::vec3(t * half.x, 1, side == 2 ? half.z : -half.z);
            const glm::vec3 at = instance.world * glm::vec4(local, 1), along(n.z, 0, -n.x);
            asked.push_back({.position = at, .kind = kGround, .facing = n, .number = number});
            const float bottom = instance.world[3].y;
            const auto down = [&](float step) { const glm::vec3 p = at + n * 0.06f + along * step; return ground_below(s.data, {p.x, p.z}, bottom + std::clamp(kAboveFootShare * (part.max.y - part.min.y), kLeastAboveFoot, kAboveFoot), bottom - kBelowFoot); };
            right.push_back(std::minmax({down(-0.13f), down(0), down(0.13f)}));
        }
    }
    const std::vector<Answer> got = ask(seen(ages, mistake), asked);
    for (size_t i = 0; i < got.size(); ++i) {
        const float height = got[i].color.r;
        const auto [low, high] = right[i];
        ++feet.places;
        const bool found = height > -1e8f, some = high > -1e8f, all = low > -1e8f;
        if (found && some) feet.worst = std::max(feet.worst, all ? double(std::max({low - height, height - high, 0.0f})) : double(std::max(height - high, 0.0f)));
        else if (found != some && (all || !some)) ++feet.wrong;
    }
}

struct Places {
    uint32_t front, across, steps, shaded, on_balcony, upper, behind_box, turned, hangs, at_ledge, beside_box;
};
Street a_street(Places& p)
{
    Street s;
    s.place(s.box({40, 0.2f, 40}, kStone), {0, -0.2f, 0});                        // the road, at 0
    s.place(s.box({20, 0.2f, 40}, kStone), {10, kKerb - 0.2f, 0});                // the pavement: x > 0
    for (int i = 0; i < 4; ++i) s.place(s.box({2, 0.15f, 0.5f}, kStone), {-10, 0.15f * static_cast<float>(i), -10 + 0.5f * static_cast<float>(i)});
    s.place(s.box({2, 0.15f, 6}, kStone), {-10, 0.45f, -5.25f - 0.0f});            // and a landing behind them
    p.front = s.place(s.box({6, 5, 4}, kPlaster), {6, -0.15f, -4});               // a house, which reaches down below the pavement
    p.across = s.place(s.box({6, 3, 0.3f}, kPlaster), {0, -0.15f, 8});            // a wall from the pavement over the kerb onto the road
    p.steps = s.place(s.box({0.3f, 3, 6}, kPlaster), {-11.3f, -0.15f, -8});       // one that goes along the steps, 15 cm beside them
    s.data.nodes.back().world[3].x = -11.21f, s.data.instances.back().world[3].x = -11.21f;
    s.place(s.box({4, 0.05f, 2}, kStone), {12, 2.2f, 5});                         // an awning, and a machine under it
    p.shaded = s.place(s.box({1, 1.8f, 0.7f}, kEnamel), {12, kKerb, 5});
    p.hangs = s.place(s.box({1, 0.6f, 0.4f}, kEnamel), {6, 2.5f, -1.8f});         // a cooler
    s.place(s.box({2.3f, 0.13f, 1}, kStone), {14, 3, -8});                        // a balcony, a crate on it, and one on top of that
    p.on_balcony = s.place(s.box({0.5f, 0.3f, 0.35f}, kPlastic), {14, 3.13f, -8}, 12);
    p.upper = s.place(s.box({0.5f, 0.3f, 0.35f}, kPlastic), {14, 3.43f, -8});
    p.behind_box = s.place(s.box({5, 3, 0.4f}, kPlaster), {6, 0, 12});            // a wall with a cardboard box before it
    s.place(s.box({0.4f, 0.35f, 0.4f}, kStone), {6.2f, kKerb, 12.45f});
    // What the town has taught: a balcony beside a ledge, as on many houses, and a pipe beside a box that is higher than any step.
    s.place(s.box({3, 0.1f, 0.25f}, kStone), {-15, 3.9f, 9.0f});
    p.at_ledge = s.place(s.box({2.3f, 2.3f, 1}, kPlaster), {-15, 3.6f, 9.6f});
    s.place(s.box({0.4f, 0.5f, 0.4f}, kStone), {16.35f, kKerb, 0});
    p.beside_box = s.place(s.box({0.2f, 6, 0.2f}, kEnamel), {16, kKerb, 0});
    p.turned = s.place(s.box({3, 4, 2}, kPlaster), {1, -0.1f, -12}, 37);          // on the kerb, askew
    return s;
}
Feet feet_of(const Street& s, const Places& p, uint32_t mistake = 0)
{
    const AgesFound ages = ages_find(s.data, mistake);
    Feet feet;
    if (const std::string problem = ages_problem(ages, s.data.instances.size()); !problem.empty()) feet.wrong = 1000;
    else for (const uint32_t number : {p.front, p.across, p.steps, p.shaded, p.on_balcony, p.turned, p.hangs}) add_foot(s, ages, mistake, number, feet);
    return feet;
}

void test_feet()
{
    Places p = {};
    const Street s = a_street(p);
    const Feet right = feet_of(s, p);
    expect(right.worst < 0.005 && right.wrong == 0, text("a foot on a pavement, across a kerb, along steps, under an awning, on a balcony and askew: at most %.1f mm off, %d of %d places wrong", 1000 * right.worst, right.wrong, right.places));
    const AgesFound ages = ages_find(s.data);
    expect(ages.things[p.upper].counts == 0, "a crate on top of another has no foot");
    expect(ages.things[p.hangs].counts == 0, "nor has what hangs on a wall");
    expect((ages.things[p.at_ledge].counts & 0xffffff) == 0, "nor a balcony with a ledge behind it, on the three sides that one sees");
    const auto ground = [&](uint32_t number, glm::vec3 at, glm::vec3 facing) { return ask(seen(ages), {{.position = at, .kind = kGround, .facing = facing, .number = number}})[0].color.r; };
    expect(std::abs(ground(p.beside_box, {16.1f, 1, 0}, {1, 0, 0}) - kKerb) < 0.001f && std::abs(ground(p.beside_box, {15.9f, 1, 0}, {-1, 0, 0}) - kKerb) < 0.001f, "a pipe stands on the pavement and not on the box beside it");
    double highest = -1;
    for (int i = 0; i < 100; ++i) highest = std::max(highest, double(ask(seen(ages), {{.position = {3.6f + 0.048f * static_cast<float>(i), 1, 12.2f}, .kind = kGround, .number = p.behind_box}})[0].color.r));
    expect(std::abs(highest - kKerb) < 0.001, text("a box before a wall is no step: ground at %.3f m", highest));
    for (const auto& [mistake, what] : {std::pair{kBreakFootOfBox, "720: the foot is where the box around a thing ends"}}) {
        const Feet wrong = feet_of(s, p, mistake);
        expect(wrong.worst > 0.1 || wrong.wrong > 10, text("%s: %.0f mm off, %d places wrong", what, 1000 * wrong.worst, wrong.wrong));
    }
    // What moves has no foot.
    Street moving = s;
    moving.data.nodes[moving.data.nodes.size() - 1].moving = 0;
    expect(ages_find(moving.data).things.back().counts == 0 && (ages_find(moving.data).things.back().look & kStandsStill) == 0, "what moves has no foot");
    expect(ages_find(moving.data, kBreakFootMoves).things.back().counts != 0, "721: it has one");
}

// ---- Marks ---------------------------------------------------------------------------

// A wall with sills in rows. `alone`: only every mark that lies in this one's neighbourhood.
Street a_wall(int across, int up)
{
    Street s;
    s.place(s.box({40, 0.2f, 40}, kStone), {0, -0.2f, 0});
    s.place(s.box({30, 14, 1}, kPlaster), {0, 0, -0.5f});
    const uint32_t sill = s.box({1.8f, 0.05f, 0.1f}, kStone);
    s.data.marks = {{{0, 0, 0}, 0.9f, 1.5f, 0.0f}, {{0.7f, -0.1f, 0}, 0.02f, 0.9f, 1.0f}};
    s.data.meshes[sill].first_mark = 0, s.data.meshes[sill].mark_count = 2;
    for (int j = 0; j < up; ++j) for (int i = 0; i < across; ++i) s.place(sill, {-13.1f + 2.4f * static_cast<float>(i), 2.8f + 3 * static_cast<float>(j), 0});
    return s;
}
void test_marks()
{
    const Street s = a_wall(11, 4);
    const AgesFound ages = ages_find(s.data);
    expect(ages.marks.size() == 88 && ages.dropped == 0 && ages_problem(ages, s.data.instances.size()).empty(), text("%zu marks below 44 sills, %u left out", ages.marks.size(), ages.dropped));
    std::mt19937 random(5);
    std::uniform_real_distribution<float> any(0, 1);
    std::vector<Asked> asked;
    for (int i = 0; i < 60000; ++i) asked.push_back({.position = {-14 + 28 * any(random), 0.8f + 12 * any(random), 0}, .number = 1});
    // The same marks without a grid: eight at a time in one cell as large as the wall.
    const auto by_eights = [&] {
        std::vector<Answer> darkest(asked.size(), {glm::vec3(1e9f), 0, {}, 0});
        AgesFound part = ages;
        part.corner = {-100, -100, -100}, part.per_metre = 0.001f, part.size = {1, 1, 1};
        for (uint32_t first = 0; first < ages.marks.size(); first += 8) {
            part.members.clear();
            for (uint32_t i = first; i < first + 8; ++i) part.members.push_back(i);
            part.cells = {8u << 24};
            const std::vector<Answer> got = ask(seen(part), asked);
            for (size_t i = 0; i < got.size(); ++i) if (brightness(got[i].color) < brightness(darkest[i].color)) darkest[i] = got[i];
        }
        return darkest;
    };
    const std::vector<Answer> right = by_eights();
    const auto off = [&](const AgesFound& a, uint32_t mistake) {
        const std::vector<Answer> got = ask(seen(a, mistake), asked);
        int different = 0;
        for (size_t i = 0; i < got.size(); ++i) different += std::abs(brightness(got[i].color) - brightness(right[i].color)) > 0.004 ? 1 : 0;
        return 100.0 * different / double(got.size());
    };
    const double grid = off(ages, 0), one_cell = off(ages_find(s.data, kBreakMarkInOneCell), 0);
    expect(grid < 0.6, text("through the grid a pixel finds what all marks together say, but for %.2f %% where dirt and rust cross", grid));
    expect(one_cell > 3, text("722: marks only in the cell where they begin: %.1f %% different", one_cell));

    // Streaks are below sills, and only on the wall that looks as they do.
    const auto mean = [&](float x, float y, glm::vec3 facing, uint32_t mistake) {
        std::vector<Asked> places;
        for (int i = 0; i < 4000; ++i) places.push_back({.position = {x + (any(random) - 0.5f) * 1.6f, y + (any(random) - 0.5f) * 0.3f, 0}, .facing = facing, .number = 1});
        double sum = 0;
        for (const Answer& a : ask(seen(ages, mistake), places)) sum += brightness(a.color) / 4000;
        return sum;
    };
    double below = 0, beside = 0, other = 0, wrong = 0;
    for (int i = 0; i < 11; ++i) {
        const float x = -13.1f + 2.4f * static_cast<float>(i);
        below += mean(x, 5.62f, {0, 0, 1}, 0), beside += mean(x, 4.0f, {0, 0, 1}, 0), other += mean(x, 5.62f, {1, 0, 0}, 0), wrong += mean(x, 5.62f, {1, 0, 0}, kStreaksEverywhere);
    }
    expect(below < 0.93 * beside, text("below sills a wall is darker: %.3f of its brightness further down", below / beside));
    expect(other > 0.98 * beside, text("a wall that looks another way has no streaks: %.3f", other / beside));
    expect(wrong < 0.95 * beside, text("727: it has: %.3f", wrong / beside));

    // No two sills leave the same.
    std::vector<uint32_t> strengths;
    std::vector<float> lengths;
    for (const AgeMark& m : ages.marks) strengths.push_back(m.more & 0xff), lengths.push_back(m.length);
    const auto [weakest, strongest] = std::ranges::minmax(strengths);
    const auto [shortest, longest] = std::ranges::minmax(lengths);
    expect(weakest < 60 && strongest > 200 && longest > 2.0f * shortest, text("streaks are %.2f to %.2f strong and %.2f to %.2f m long", weakest / 255.0, strongest / 255.0, shortest, longest));

    // Too many in one place: the largest stay.
    Street crowd;
    crowd.place(crowd.box({40, 0.2f, 40}, kStone), {0, -0.2f, 0});
    crowd.place(crowd.box({4, 4, 1}, kPlaster), {0, 0, -0.5f});
    const uint32_t many = crowd.box({1, 0.05f, 0.1f}, kStone);
    for (int i = 0; i < 12; ++i) crowd.data.marks.push_back({{0, 0, 0}, 0.05f + 0.05f * static_cast<float>(i), 0.6f, 0});
    crowd.data.meshes[many].first_mark = 0, crowd.data.meshes[many].mark_count = 12;
    crowd.place(many, {0, 2, 0});
    const AgesFound few = ages_find(crowd.data, kBreakAllSameAge);
    bool fits = few.dropped > 0;
    for (const uint32_t cell : few.cells) fits = fits && (cell >> 24) <= kMostInCell;
    for (const uint32_t member : few.members) fits = fits && member >= 4;
    expect(fits, text("twelve marks in one place: the eight largest stay, %u left out in %zu cells", few.dropped, few.cells.size()));
}

// ---- What it looks like ----------------------------------------------------------------

struct Mean {
    glm::dvec3 color = {};
    double spread = 0;              // of the brightness, as a share of it
};
Mean over_wall(const AgeData& age, uint32_t number, glm::vec3 color, float porosity, float footprint, Kind kind = kClose, float low = 3, float high = 12)
{
    std::mt19937 random(9);
    std::uniform_real_distribution<float> any(0, 1);
    std::vector<Asked> places;
    for (int i = 0; i < 100000; ++i) places.push_back({.position = {-14 + 28 * any(random), low + (high - low) * any(random), 0}, .kind = static_cast<float>(kind), .footprint = footprint, .color = color, .porosity = porosity, .number = number});
    Mean out;
    double squares = 0;
    for (const Answer& a : ask(age, places)) out.color += glm::dvec3(a.color) / 1e5, squares += brightness(a.color) * brightness(a.color) / 1e5;
    const double mean = brightness(out.color);
    out.spread = std::sqrt(std::max(squares - mean * mean, 0.0)) / mean;
    return out;
}
void test_looks()
{
    Street s;
    s.place(s.box({40, 0.2f, 40}, kStone), {0, -0.2f, 0});
    const uint32_t wall = s.place(s.box({30, 14, 1}, kPlaster), {0, 0, -0.5f}), door = s.place(s.box({1, 2, 0.1f}, kEnamel), {0, 0, 0.05f}), fresh = s.place(s.box({1, 1, 1}, kNew), {0, 0, 5});
    const AgesFound ages = ages_find(s.data);
    const glm::vec3 ochre(0.45f, 0.31f, 0.14f), red(0.39f, 0.039f, 0.025f);

    // New things stay as they are, and so does everything without age.
    const glm::vec3 same = ask(seen(ages), {{.color = ochre, .number = fresh}})[0].color, none = ask(seen(ages, 0, 0), {{.color = ochre, .number = wall}})[0].color;
    expect(same == ochre && glm::length(none - ochre) < 1e-6f, "what asks for no age stays as it is, bit for bit");

    // Near, far and after a bounce the same light comes back.
    for (const auto& [number, color, porosity, name] : {std::tuple{wall, ochre, 0.9f, "plaster"}, {door, red, 0.0f, "enamel"}}) {
        const Mean close = over_wall(seen(ages), number, color, porosity, 0.0005f), distant = over_wall(seen(ages), number, color, porosity, 1.0f), later = over_wall(seen(ages), number, color, porosity, 0.0005f, kBounced);
        const double a = brightness(distant.color) / brightness(close.color) - 1, b = brightness(later.color) / brightness(close.color) - 1;
        expect(std::abs(a) < 0.015 && std::abs(b) < 0.015, text("%s: from afar %+.2f %% light, after a bounce %+.2f %%", name, 100 * a, 100 * b));
        expect(close.spread > (porosity > 0 ? 0.02 : 0.007) && distant.spread < 0.002, text("%s: spots of %.1f %% close by, %.2f %% from afar", name, 100 * close.spread, 100 * distant.spread));
    }
    const Mean fine = over_wall(seen(ages, kDirtTooFine), wall, ochre, 0.9f, 1.0f);
    expect(fine.spread > 0.02, text("725: patterns finer than a pixel are drawn: %.1f %% spots from afar", 100 * fine.spread));
    const double as_new = brightness(over_wall(seen(ages, kNewLater), wall, ochre, 0.9f, 0.001f, kBounced).color) / brightness(over_wall(seen(ages), wall, ochre, 0.9f, 0.001f).color);
    expect(as_new > 1.05, text("728: after a bounce all is new: %.0f %% too much light", 100 * (as_new - 1)));

    // Colours. An ochre house is still one, and red enamel does not turn pink.
    const auto pure = [](glm::dvec3 c) { return 1 - std::min({c.r, c.g, c.b}) / std::max({c.r, c.g, c.b}); };
    const glm::dvec3 house = over_wall(seen(ages), wall, ochre, 0.9f, 0.001f).color, machine = over_wall(seen(ages), door, red, 0, 0.001f).color, pink = over_wall(seen(ages, kChalkOnEnamel), door, red, 0, 0.001f).color;
    expect(house.r > house.g && house.g > 1.15 * house.b && pure(house) < 0.8 * pure(ochre), text("an ochre wall is a faded ochre: %.3f %.3f %.3f", house.r, house.g, house.b));
    expect(machine.r < red.r && machine.g < 0.075 && pure(machine) > 0.8, text("red enamel gets duller, not pink: %.3f %.3f %.3f", machine.r, machine.g, machine.b));
    expect(pink.g > 1.25 * machine.g, text("726: chalk on enamel: %.3f %.3f %.3f", pink.r, pink.g, pink.b));

    // The foot is dark, on whatever height it stands.
    Street high;
    high.place(high.box({40, 0.2f, 40}, kStone), {0, 0.8f, 0});
    const uint32_t raised = high.place(high.box({30, 14, 1}, kPlaster), {0, 0.95f, -0.5f});
    const AgesFound up_there = ages_find(high.data);
    const auto foot = [&](uint32_t mistake) { return brightness(over_wall(seen(up_there, mistake), raised, ochre, 0.9f, 0.001f, kClose, 1.0f, 1.08f).color) / brightness(over_wall(seen(up_there, mistake), raised, ochre, 0.9f, 0.001f).color); };
    expect(foot(0) < 0.75, text("the foot of a wall that stands a metre up is dark: %.2f", foot(0)));
    expect(foot(kGroundAtZero) > 0.9, text("729: ground at height 0: %.2f", foot(kGroundAtZero)));

    // Rust: where water stays, and nowhere in the middle of a door.
    const auto rusty = [&](float low, float top, uint32_t mistake) {
        std::mt19937 random(3);
        std::uniform_real_distribution<float> any(0, 1);
        std::vector<Asked> places;
        for (int i = 0; i < 50000; ++i) places.push_back({.position = {any(random) - 0.5f, low + (top - low) * any(random), 0.1f}, .color = {0.05f, 0.15f, 0.40f}, .porosity = 0, .number = door});
        int brown = 0;
        for (const Answer& a : ask(seen(ages, mistake), places)) brown += a.color.r > a.color.b ? 1 : 0;       // the door is blue
        return 100.0 * brown / 50000;
    };
    const double at_foot = rusty(0.0f, 0.06f, 0), middle = rusty(0.6f, 1.9f, 0), anywhere = rusty(0.6f, 1.9f, kRustAnywhere);
    expect(at_foot > 5 && at_foot < 90 && middle == 0, text("rust on %.0f %% of a door's lowest 6 cm, on %.2f %% of its middle", at_foot, middle));
    expect(anywhere > 0.5, text("730: rust anywhere: on %.1f %% of its middle", anywhere));

    // Houses beside each other are of different years.
    const auto differ = [](uint32_t mistake) {
        Street row;
        row.place(row.box({90, 0.2f, 40}, kStone), {0, -0.2f, 0});
        const uint32_t mesh = row.box({6, 7, 5}, kPlaster);
        for (int i = 0; i < 12; ++i) row.place(mesh, {-36 + 6.5f * static_cast<float>(i), -0.1f, 0});
        const AgesFound found = ages_find(row.data, mistake);
        uint32_t least = 255, most = 0;
        for (size_t i = 1; i < found.things.size(); ++i) least = std::min(least, found.things[i].look >> 8 & 0xff), most = std::max(most, found.things[i].look >> 8 & 0xff);
        return double(most) / double(least);
    };
    expect(differ(0) > 1.6, text("the palest house of twelve is %.1f times as pale as the least pale", differ(0)));
    expect(differ(kBreakAllSameAge) == 1, "723: all are of the same age");
}

// The same dirt on a thing in two poses, one of them mirrored.
void test_moving()
{
    Street s;
    s.place(s.box({40, 0.2f, 40}, kStone), {0, -0.2f, 0});
    const uint32_t crate = s.place(s.box({0.5f, 0.3f, 0.4f}, kPlastic), {0, 0, 0});
    s.data.nodes.back().moving = 0;
    const AgesFound ages = ages_find(s.data);
    std::mt19937 random(21);
    std::uniform_real_distribution<float> any(-1, 1);
    std::vector<glm::vec3> on_it;
    for (int i = 0; i < 5000; ++i) on_it.push_back({0.25f * any(random), 0.15f + 0.15f * any(random), 0.2f});
    const auto colours = [&](const glm::mat4& world, uint32_t mistake) {
        GpuInstance instance = {};
        for (int r = 0; r < 3; ++r) instance.world[r] = {world[0][r], world[1][r], world[2][r], world[3][r]};
        instance.material_flags = is_mirrored(world) ? uint32_t{kInstanceMirrored} << 24 : 0;
        std::vector<Asked> places;
        for (const glm::vec3& p : on_it) places.push_back({.position = world * glm::vec4(p, 1), .kind = kMoved, .facing = glm::normalize(glm::vec3(world * glm::vec4(0, 0, 1, 0))), .porosity = 0, .number = crate});
        return ask(seen(ages, mistake), places, instance);
    };
    const glm::mat4 before(1.0f), after = glm::scale(glm::rotate(glm::translate(glm::mat4(1), glm::vec3(3.3f, 1.7f, -2.1f)), 1.1f, glm::normalize(glm::vec3(0.2f, 1, 0.4f))), glm::vec3(-1, 1, 1));
    for (const uint32_t mistake : {0u, kDirtStaysBehind}) {
        const std::vector<Answer> a = colours(before, mistake), b = colours(after, mistake);
        double worst = 0;
        for (size_t i = 0; i < a.size(); ++i) worst = std::max(worst, double(glm::length(a[i].color - b[i].color)));
        if (mistake == 0) expect(worst < 1e-3, text("a crate takes its dirt along: colours at most %.5f apart", worst));
        else expect(worst > 0.01, text("724: the dirt stays behind: %.3f apart", worst));
    }
}

// Whatever a file may say.
void test_nonsense()
{
    Street s;
    const float nan = std::numeric_limits<float>::quiet_NaN(), huge = std::numeric_limits<float>::max();
    s.place(s.box({40, 0.2f, 40}, kStone), {0, -0.2f, 0});
    const uint32_t wall = s.box({3, 3, 1}, kPlaster), flat = s.box({1, 1, 1}, kEnamel);
    for (const glm::vec3 at : {glm::vec3(nan, 0, 0), glm::vec3(huge, 0, 0), glm::vec3(0, -huge, 0), glm::vec3(1e6f, 0, 1e6f), glm::vec3(0)}) s.place(wall, at);
    s.place(flat, {0, 0, 3});
    s.data.nodes.back().world[1] = glm::vec4(0), s.data.instances.back().world[1] = glm::vec4(0);
    s.data.marks = {{{nan, 0, 0}, 1, 1, 0}, {{0, huge, 0}, 1, 1, 0}, {{0, 2, 0.5f}, -1, 1, 0}, {{0, 2, 0.5f}, 1, nan, 0}, {{0, 2, 0.5f}, 1, 1, 0}};
    s.data.meshes[wall].first_mark = 0, s.data.meshes[wall].mark_count = 5;
    const AgesFound ages = ages_find(s.data);
    const std::string problem = ages_problem(ages, s.data.instances.size());
    expect(problem.empty(), "a file full of nonsense leaves tables that can be read: " + (problem.empty() ? std::string("yes") : problem));
    std::vector<Asked> places;
    for (uint32_t number = 0; number < s.data.instances.size(); ++number) for (const glm::vec3 at : {glm::vec3(0, 1, 0.5f), glm::vec3(nan), glm::vec3(huge), glm::vec3(-huge)}) for (const glm::vec3 facing : {glm::vec3(0, 0, 1), glm::vec3(nan), glm::vec3(0)}) places.push_back({.position = at, .facing = facing, .number = number});
    ask(seen(ages), places);
    expect(true, "and nothing is read beside them");

    AgesFound damaged = ages_find(a_wall(2, 1).data);
    const size_t instances = damaged.things.size();
    damaged.members.back() = 1000;
    expect(!ages_problem(damaged, instances).empty(), "a number beyond the end of a table is noticed: " + ages_problem(damaged, instances));
    damaged = ages_find(a_wall(2, 1).data);
    damaged.things[1].first = 100000;
    expect(!ages_problem(damaged, instances).empty(), "likewise: " + ages_problem(damaged, instances));
}

// For each kind of thing: how many stand, on which heights, and how far their box reaches below the ground.
int look(const char* file)
{
    ModelData data;
    if (!model_load(file, data)) return 1;
    const AgesFound ages = ages_find(data);
    struct Kind_of {
        int stand = 0, hang = 0;
        float lowest = 1e9f, highest = -1e9f, deepest = 0;
        glm::vec3 where = {};       // of the highest
    };
    std::map<std::string, Kind_of> kinds;
    for (const NodeData& node : data.nodes) {
        const MeshRange& mesh = data.meshes[node.mesh];
        const AgedThing* thing = nullptr;
        float bottom = 1e9f;
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
            const AgedThing& t = ages.things[node.first_instance + i];
            if (t.look == 0) continue;
            glm::vec3 lo, hi;
            world_box(node.world, data.primitives[mesh.first_primitive + i].min, data.primitives[mesh.first_primitive + i].max, lo, hi);
            bottom = std::min(bottom, lo.y), thing = &t;
        }
        if (!thing) continue;
        Kind_of& kind = kinds[node.name];
        if (thing->counts == 0) {
            ++kind.hang;
            continue;
        }
        ++kind.stand;
        const uint32_t count = (thing->counts & 0xff) + (thing->counts >> 8 & 0xff) + (thing->counts >> 16 & 0xff) + (thing->counts >> 24);
        for (uint32_t i = 0; i < count; ++i) {
            const float height = ages.ground[thing->first + i];
            if (height < -1e8f) continue;
            if (height > kind.highest) kind.where = glm::vec3(node.world[3]);
            kind.lowest = std::min(kind.lowest, height), kind.highest = std::max(kind.highest, height), kind.deepest = std::max(kind.deepest, height - bottom);
        }
    }
    std::printf("%-24s stand  hang   ground from    to   box below it   the highest at\n", "");
    for (const auto& [name, k] : kinds) {
        if (k.stand) std::printf("%-24s %5d %5d %13.3f %5.3f %10.3f       %.1f, %.1f, %.1f\n", name.c_str(), k.stand, k.hang, k.lowest, k.highest, k.deepest, k.where.x, k.where.y, k.where.z);
        else std::printf("%-24s %5d %5d\n", name.c_str(), k.stand, k.hang);
    }
    std::printf("%zu marks, %u left out, cells of %.2f m, %zu numbers of ground\n", ages.marks.size(), ages.dropped, 1 / std::max(ages.per_metre, 1e-6f), ages.ground.size());
    return 0;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc == 3 && std::string(argv[1]) == "look") return look(argv[2]);
    test_feet();
    test_marks();
    test_looks();
    test_moving();
    test_nonsense();
    std::printf("%s\n", g_failures == 0 ? "all right" : "something is wrong");
    return g_failures == 0 ? 0 : 1;
}
