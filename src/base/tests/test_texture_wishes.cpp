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
    // The looser a picture lies, the finer a level one needs of it. Two walls side by side with the same picture, on one of them four times: the other one decides.
    ModelData two = walls({at(0, 0, 0), at(2, 0, 0)});
    const auto second = [&](float u, float v) {
        ModelData m = two;
        for (size_t i = 0; i < 4; ++i) m.vertices.push_back(m.vertices[i]), m.vertices.back().u *= u, m.vertices.back().v *= v;
        for (const uint32_t i : {0, 1, 2, 0, 2, 3}) m.indices.push_back(i);
        m.primitives.push_back({6, 6, 4, 4, 0, {-1, -1, 0}, {1, 1, 0}});
        m.meshes.push_back({1, 1});
        m.nodes[1].mesh = 1, m.instances[1].primitive = 1;
        return m;
    };
    CHECK(texture_spots(second(4, 4)).rest.size() == 1 && wish(second(4, 4), {0, 0, 8}) == 2 && wish(second(0.25f, 0.25f), {0, 0, 8}) == 0);
    // Four times as dense in one direction only: the filter takes several samples along that one, each as fine as the other direction wants. Up to 16 times.
    const auto stretched = [&](float u, float v) {
        ModelData m = walls({at(0, 0, 0)});
        for (ModelVertex& x : m.vertices) x.u *= u, x.v *= v;
        return m;
    };
    CHECK(wish(stretched(4, 1), {0, 0, 8}) == 2 && wish(stretched(1, 4), {0, 0, 8}) == 2 && wish(stretched(4, 4), {0, 0, 8}) == 4 && wish(stretched(64, 1), {0, 0, 8}) == 4);
    // A picture that is not square: 2048 by 512 on the same wall are 256 texels a metre in one direction.
    ModelData flat = walls({at(0, 0, 0)});
    flat.textures[0].width = 2048, flat.textures[0].height = 512;
    CHECK(wish(flat, {0, 0, 8}) == 1);
    // A splinter with hardly any picture on it does not make a whole wall fine; a tenth of the wall does.
    const auto torn = [&](float share) {
        ModelData m = walls({at(0, 0, 0)});
        const float side = 2 * std::sqrt(share / (1 - share));
        for (const glm::vec2 c : {glm::vec2(0, 0), glm::vec2(1, 0), glm::vec2(1, 1), glm::vec2(0, 1)}) m.vertices.push_back({{side * c.x, side * c.y, 0}, c.x / 1024, {0, 0, 1}, c.y / 1024, {1, 0, 0, 1}});
        for (const uint32_t i : {4, 5, 6, 4, 6, 7}) m.indices.push_back(i);
        m.primitives[0].index_count = 12, m.primitives[0].vertex_count = 8;
        return m;
    };
    CHECK(wish(torn(0.02f), {0, 0, 8}) == 2 && wish(torn(0.2f), {0, 0, 8}) == 0);
    // The nearest one decides, and several beside each other count as one.
    std::vector<glm::mat4> row;
    for (int i = 0; i < 100; ++i) row.push_back(at(2.0f * static_cast<float>(i), 0, 0));
    const TextureSpots spots = texture_spots(walls(row));
    CHECK(spots.rest.size() >= 200 / static_cast<size_t>(kSpotsApart) && spots.rest.size() <= 200 / static_cast<size_t>(kSpotsApart) + 1 && spots.moving.empty());
    CHECK(wish(walls(row), {150, 0, 16}) == 3 && wish(walls(row), {-129, 0, 0}) == 6);
    // Whoever drives towards it wants now what is needed then.
    CHECK(wish(one, {0, 0, 64}, {0, 0, 8}) <= 2 && wish(one, {0, 0, 64}, {0, 0, 8}) >= 0 && wish(one, {0, 0, 8}, {0, 0, 64}) <= 2);
    // What fills the picture: a wall of two metres at two metres fills about a unit of it. Twice as far away a quarter; close by never more than all. Behind the camera it counts less, but it counts.
    const auto fills = [&](glm::vec3 from, glm::vec3 ahead) {
        const float size = 1024;
        std::vector<float> out;
        texture_wishes(texture_spots(one), {&size, 1}, {.from = from, .to = from, .pixels = 1000, .ahead = ahead}, {}, &out);
        return out.at(0);
    };
    const glm::vec3 to_wall = {0, 0, -1};
    CHECK(std::abs(fills({0, 0, 2}, to_wall) - 1) < 0.01f && std::abs(fills({0, 0, 4}, to_wall) - 0.25f) < 0.01f && fills({0, 0, 0.1f}, to_wall) <= kFillsAll);
    CHECK(fills({0, 0, 4}, -to_wall) > 0 && fills({0, 0, 4}, -to_wall) < 0.3f * fills({0, 0, 4}, to_wall) && fills({0, 0, 4}, {}) == fills({0, 0, 4}, to_wall));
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
        for (const TextureLevels& x : textures) sum += bytes_from(x, x.there) + (on_its_way(x) ? bytes_from(x, x.coming) : 0);
        return sum;
    }
    size_t step(std::mt19937& random, float seconds)
    {
        const TexturePlan plan = texture_plan(textures, wishes, memory);
        for (const auto* orders : {&plan.fetch, &plan.drop}) {
            for (const TextureOrder& o : *orders) {
                TextureLevels& x = textures.at(o.texture);
                CHECK(!on_its_way(x) && !x.fixed && (o.first != x.there || x.renew) && o.first <= x.tail);       // never twice, never for nothing
                CHECK(x.renew || (orders == &plan.fetch) == (o.first < x.there));
                x.coming = o.first, x.renewing = x.renew;
                fetched += orders == &plan.fetch;
            }
        }
        most = std::max(most, taken());
        size_t on_their_way = 0;
        for (size_t t = 0; t < textures.size(); ++t) {
            TextureLevels& x = textures[t];
            on_their_way += on_its_way(x);
            if (on_its_way(x) && random() % 3 == 0) x.there = x.coming, x.renew = x.renewing = false;       // some arrive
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
    {
        // Something of everything comes before the finest of anything: nobody gets a second step while somebody still waits for the first.
        const TexturePlan first = texture_plan(w.textures, w.wishes, w.memory);
        CHECK(first.fetch.size() == kMostOnTheirWay);
        for (const TextureOrder& o : first.fetch) CHECK(w.textures[o.texture].there - o.first <= kLevelsAtOnce);
        World half = w;
        for (size_t i = 0; i < half.textures.size(); ++i) {
            TextureLevels& x = half.textures[i];
            if (i != 3) x.there = x.coming = static_cast<uint8_t>(std::max<int>(x.there - kLevelsAtOnce, x.whole ? 0 : std::min(half.wishes[i], x.tail)));
        }
        const TexturePlan next = texture_plan(half.textures, half.wishes, half.memory);
        CHECK(next.fetch.size() > 2 && next.fetch[0].texture == 3);           // the one that was forgotten
        CHECK(next.fetch.size() > 2 && next.fetch[1].texture == 7);           // then the one that is to be there whole
    }
    for (int i = 0; i < 400; ++i) w.step(random, 0.1f);
    CHECK(w.as_wished() && w.textures[7].there == 0 && w.textures[5].there == w.textures[5].tail);
    CHECK(w.step(random, 0.1f) == 0);                       // at rest nothing happens
    // Shown uncompressed at first, and now ready in the cache: exchanged once, for the same level or another. Nobody can exchange what is fixed.
    const uint64_t fetched = w.fetched;
    for (const size_t t : {0, 5, 7, 11}) w.textures[t].renew = true;
    w.textures[9].fixed = true, w.wishes[9] = 0;
    for (int i = 0; i < 60; ++i) w.step(random, 0.1f);
    CHECK(w.fetched == fetched + 4 && std::ranges::none_of(w.textures, [](const TextureLevels& x) { return x.renew || on_its_way(x); }));
    CHECK(w.textures[9].there == 3 && w.step(random, 0.1f) == 0);
    w.textures[9].fixed = false, w.wishes[9] = 3;
    CHECK(w.as_wished());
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
    CHECK((plan.fetch == std::vector<TextureOrder>{{2, 2}, {1, 2}, {0, 3}}));       // of two that are equally far behind the cheaper one; two levels at once

    // What fills the picture comes first: a level behind counts as much as twice the area. The first is two levels behind and fills a quarter, the second one level and fills all of
    // it, the third three levels and next to nothing.
    two.wishes = {2, 3, 1};
    const std::vector<float> fills = {0.25f, 1.1f, 0.001f};
    const TexturePlan seen = texture_plan(two.textures, two.wishes, two.memory, fills);
    CHECK((seen.fetch == std::vector<TextureOrder>{{1, 3}, {0, 2}, {2, 2}}));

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
            const bool waits = std::ranges::any_of(r.textures, [](const TextureLevels& x) { return on_its_way(x); });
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
