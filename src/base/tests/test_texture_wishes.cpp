// Which texture has to be how fine, by arithmetic one can do by hand; and a plan that never takes more than there is, never asks twice and comes to rest.
#include "base/texture_wishes.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>

namespace {

int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

// A wall of 2 by 2 metres, with one picture on it, at these places.
ModelData walls(const std::vector<glm::mat4>& places, float times = 1)
{
    ModelData m;
    for (const glm::vec2 c : {glm::vec2(0, 0), glm::vec2(1, 0), glm::vec2(1, 1), glm::vec2(0, 1)}) {
        m.vertices.push_back({{2 * c.x - 1, 2 * c.y - 1, 0}, times * c.x, {0, 0, 1}, times * c.y, {1, 0, 0, 1}});
    }
    m.indices = {0, 1, 2, 0, 2, 3};
    m.primitives = {{0, 6, 0, 4, 0, {-1, -1, 0}, {1, 1, 0}}};
    m.materials = {{.tex_base_color = 0, .tex_normal = 0}};       // the same picture twice in one material counts once
    m.textures = {{.width = 1024, .height = 1024}};
    m.meshes = {{0, 1}};
    for (const glm::mat4& p : places) {
        m.nodes.push_back({.mesh = 0, .first_instance = static_cast<uint32_t>(m.instances.size()), .world = p});
        m.instances.push_back({0, p});
    }
    return m;
}
glm::mat4 at(float x, float y, float z, float size = 1)
{
    glm::mat4 m(size);
    m[3] = {x, y, z, 1};
    return m;
}

uint8_t wish(const ModelData& m, glm::vec3 from, glm::vec3 to, float pixels = 1000)
{
    const float size = 1024;
    return texture_wishes(texture_spots(m), {&size, 1}, {from, to, pixels})[0];
}
uint8_t wish(const ModelData& m, glm::vec3 from, float pixels = 1000) { return wish(m, from, from, pixels); }

void check_wishes()
{
    // 1024 texels on two metres are 512 on one. At one metre a metre is 1000 pixels: the finest is not fine enough. At four metres it is 250, two texels
    // for a pixel; at 8 four, and so on: each doubling is a level.
    const ModelData one = walls({at(0, 0, 0)});
    CHECK(texture_spots(one).rest.size() == 1);
    CHECK(wish(one, {0, 0, 1}) == 0 && wish(one, {0, 0, 3.9f}) == 0 && wish(one, {0, 0, 4}) == 1 && wish(one, {0, 0, 7.8f}) == 1 && wish(one, {0, 0, 8}) == 2 && wish(one, {0, 0, 64}) == 5);
    CHECK(wish(one, {0, 0, -64}) == 5);                                 // from behind as well, and wherever one looks
    CHECK(wish(one, {33, 0, 0}) == 4);                                  // to its nearest point, not to its middle: 32 metres
    CHECK(wish(one, {0, 0, 8}, 2000) == 1);                             // a picture twice as large wants a level more
    CHECK(wish(walls({at(0, 0, 0)}, 4), {0, 0, 8}) == 4);               // four times as often on it: finer than it need be
    CHECK(wish(walls({at(0, 0, 0, 4)}), {0, 0, 32}) == 2);              // a wall of eight metres: coarser
    CHECK(wish(one, {0, 0, 0}) == 0);                                   // within it
    // The nearest one decides, and several beside each other count as one.
    std::vector<glm::mat4> row;
    for (int i = 0; i < 100; ++i) row.push_back(at(2.0f * static_cast<float>(i), 0, 0));
    const TextureSpots spots = texture_spots(walls(row));
    CHECK(spots.rest.size() >= 200 / static_cast<size_t>(kSpotsApart) && spots.rest.size() <= 200 / static_cast<size_t>(kSpotsApart) + 1 && spots.moving.empty());
    CHECK(wish(walls(row), {150, 0, 16}) == 3 && wish(walls(row), {-129, 0, 0}) == 6);
    // Whoever drives towards it wants now what is needed then.
    CHECK(wish(one, {0, 0, 64}, {0, 0, 8}) <= 2 && wish(one, {0, 0, 64}, {0, 0, 8}) >= 0 && wish(one, {0, 0, 8}, {0, 0, 64}) <= 2);
    // Things that move are listed one by one, so that somebody can say where they are.
    ModelData moving = walls({at(0, 0, 0), at(50, 0, 0)});
    moving.moving_instances = 1;
    const TextureSpots both = texture_spots(moving);
    CHECK(both.rest.size() == 1 && both.moving.size() == 1 && both.part[0] == 0);
    // A texture that nobody wears.
    const float sizes[2] = {1024, 512};
    CHECK(texture_wishes(texture_spots(one), sizes, {}).at(1) == kNoWish);
}

TextureLevels chain(uint32_t side, uint8_t tail)
{
    TextureLevels x;
    for (uint32_t s = side; s > 0; s /= 2) x.bytes.push_back(std::max(s, 4u) * std::max(s, 4u));
    x.tail = x.there = x.coming = tail;
    return x;
}

// What a loader would do, one step at a time.
struct World {
    std::vector<TextureLevels> textures;
    std::vector<uint8_t> wishes;
    uint64_t memory = 0;
    uint64_t fetched = 0, most = 0;

    uint64_t taken() const
    {
        uint64_t sum = 0;
        for (const TextureLevels& x : textures) sum += bytes_from(x, x.there) + (x.coming != x.there ? bytes_from(x, x.coming) : 0);
        return sum;
    }
    size_t step(std::mt19937& random, float seconds)
    {
        const TexturePlan plan = texture_plan(textures, wishes, memory);
        for (const auto* orders : {&plan.fetch, &plan.drop}) {
            for (const TextureOrder& o : *orders) {
                TextureLevels& x = textures.at(o.texture);
                CHECK(x.coming == x.there && o.first != x.there && o.first <= x.tail);       // never twice, never for nothing
                CHECK((orders == &plan.fetch) == (o.first < x.there));
                x.coming = o.first;
                fetched += orders == &plan.fetch;
            }
        }
        most = std::max(most, taken());
        size_t on_their_way = 0;
        for (size_t t = 0; t < textures.size(); ++t) {
            TextureLevels& x = textures[t];
            on_their_way += x.coming != x.there;
            if (x.coming != x.there && random() % 3 == 0) x.there = x.coming;       // some arrive
            const uint8_t want = x.whole ? 0 : std::min(wishes[t] == kNoWish ? x.tail : wishes[t], x.tail);
            x.idle = x.there < want ? x.idle + seconds : 0;
        }
        CHECK(on_their_way <= kMostOnTheirWay);
        return plan.fetch.size() + plan.drop.size();
    }
    bool as_wished() const
    {
        for (size_t t = 0; t < textures.size(); ++t) {
            const uint8_t want = textures[t].whole ? 0 : std::min(wishes[t] == kNoWish ? textures[t].tail : wishes[t], textures[t].tail);
            if (textures[t].there != want) return false;
        }
        return true;
    }
};

void check_plan()
{
    std::mt19937 random(3);
    World w;
    for (int i = 0; i < 60; ++i) w.textures.push_back(chain(i % 3 == 0 ? 4096 : 1024, i % 3 == 0 ? 6 : 4));
    w.textures[7].whole = true;
    w.wishes.assign(60, 3);
    w.wishes[5] = kNoWish;
    w.memory = 1ull << 40;
    for (int i = 0; i < 400; ++i) w.step(random, 0.1f);
    CHECK(w.as_wished() && w.textures[7].there == 0 && w.textures[5].there == w.textures[5].tail);
    CHECK(w.step(random, 0.1f) == 0);                       // at rest nothing happens
    // Turning round and back within a moment fetches nothing again.
    const uint64_t before = w.fetched;
    std::vector<uint8_t> other(60, 5);
    for (int i = 0; i < 10; ++i) {
        std::swap(w.wishes, other);
        for (int k = 0; k < 10; ++k) w.step(random, 0.1f);
    }
    CHECK(w.fetched == before);
    // The most urgent one first: who is three levels behind comes before who is one behind.
    World two;
    two.textures = {chain(1024, 4), chain(1024, 4), chain(256, 4)};
    two.wishes = {3, 1, 1};
    two.memory = 1ull << 40;
    const TexturePlan plan = texture_plan(two.textures, two.wishes, two.memory);
    CHECK((plan.fetch == std::vector<TextureOrder>{{2, 1}, {1, 1}, {0, 3}}));       // of two that are equally far behind the cheaper one

    // Never more than there is, whatever happens; and once the wishes stay the same, it comes to rest.
    for (int round = 0; round < 200; ++round) {
        World r;
        const size_t count = 1 + random() % 80;             // the budget: from hardly anything to plenty
        uint64_t tails = 0;
        for (size_t t = 0; t < count; ++t) {
            const uint32_t side = 64u << random() % 7;
            r.textures.push_back(chain(side, static_cast<uint8_t>(std::max(0, static_cast<int>(std::log2(side)) - 6))));
            tails += bytes_from(r.textures.back(), r.textures.back().tail);
        }
        r.wishes.resize(count);
        r.memory = 2 * tails + random() % (round % 2 ? 20u << 20 : 200u << 20);
        for (int k = 0; k < 40; ++k) {
            for (uint8_t& wish : r.wishes) wish = random() % 9 == 0 ? kNoWish : static_cast<uint8_t>(random() % 9);
            for (int i = 0; i < 8; ++i) r.step(random, 0.3f);
        }
        CHECK(r.most <= r.memory);
        size_t did = 1;
        for (int i = 0; i < 2000 && did + (r.taken() != 0 ? 0 : 1) > 0; ++i) {
            did = r.step(random, 0.3f);
            const bool waits = std::ranges::any_of(r.textures, [](const TextureLevels& x) { return x.coming != x.there; });
            if (did == 0 && !waits && i > 40) break;
            did = 1;
        }
        const TexturePlan last = texture_plan(r.textures, r.wishes, r.memory);
        CHECK(last.fetch.empty() && last.drop.empty());
        if (last.coarser == 0) CHECK(r.as_wished());
    }
    // Too little for anybody: all get along with less, and nobody with nothing.
    World poor;
    for (int i = 0; i < 10; ++i) poor.textures.push_back(chain(1024, 4));
    poor.wishes.assign(10, 0);
    poor.memory = 10 * bytes_from(poor.textures[0], 2) + bytes_from(poor.textures[0], 0) + 1000;
    CHECK(texture_plan(poor.textures, poor.wishes, poor.memory).coarser == 2);
    for (int i = 0; i < 300; ++i) poor.step(random, 0.3f);
    CHECK(std::ranges::all_of(poor.textures, [](const TextureLevels& x) { return x.there == 2; }) && poor.most <= poor.memory);
}

}   // namespace

int main()
{
    check_wishes();
    check_plan();
    std::printf(g_failures == 0 ? "textures are as fine as they have to be\n" : "textures are NOT as fine as they have to be\n");
    return g_failures == 0 ? 0 : 1;
}
