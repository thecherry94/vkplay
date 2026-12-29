// Places and room that are given out and come back, by the rules and then by chance; and changes that are collected.
#include "base/comings_plan.h"
#include "base/room.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cstdio>
#include <random>
#include <set>

namespace {

int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

void places()
{
    ComingPlaces p(3);
    CHECK(!Handle{} && !p.has({}) && p.count() == 3);
    const Handle a = p.take(0), b = p.take(0), c = p.take(0);
    CHECK(a && b && c && a.number == 0 && b.number == 1 && c.number == 2 && p.taken() == 3);
    CHECK(!p.take(0));                                      // all taken
    CHECK(p.leave(b) && !p.has(b) && p.has(a) && p.taken() == 2);
    CHECK(!p.leave(b));                                     // not twice
    CHECK(!p.take(500));                                    // it is still in the tables, however long that takes
    p.emptied(b.number, 10);
    CHECK(!p.take(10) && !p.take(11) && !p.take(12));       // it rests: frame 10 and 11 change the two lists, 12 may still find 11 running
    const Handle d = p.take(13);
    CHECK(d.number == 1 && d.turn != b.turn && p.has(d) && !p.has(b) && !p.leave(b) && p.has(d));       // an old handle does no harm to whoever came after
    CHECK(!p.has({7, 1}) && !p.leave({7, 1}));
    CHECK(!ComingPlaces().take(0));

    // By chance, held against a plain list of what there is.
    std::mt19937 random(5);
    ComingPlaces q(40);
    std::map<uint32_t, Handle> there;
    std::map<uint32_t, uint64_t> left;
    std::set<uint32_t> leaving;
    std::vector<Handle> old;
    for (uint64_t frame = 0; frame < 20'000; ++frame) {
        for (uint32_t k = random() % 4; k > 0; --k) {
            if (random() % 2) {
                const Handle h = q.take(frame);
                if (!h) {
                    // Then really none was free.
                    uint32_t rest = 0;
                    for (const auto& [number, when] : left) rest += frame < when + kPlaceRests;
                    CHECK(there.size() + rest + leaving.size() == 40);
                    continue;
                }
                CHECK(h.number < 40 && !there.contains(h.number) && !leaving.contains(h.number));
                if (left.contains(h.number)) CHECK(frame >= left[h.number] + kPlaceRests);
                left.erase(h.number);
                there[h.number] = h;
            } else if (!there.empty()) {
                const auto who = std::next(there.begin(), static_cast<ptrdiff_t>(random() % there.size()));
                CHECK(q.leave(who->second));
                leaving.insert(who->first);
                old.push_back(who->second);
                there.erase(who);
            }
        }
        if (random() % 6 == 0) {                            // the tables are changed for all of them
            for (const uint32_t number : leaving) q.emptied(number, frame), left[number] = frame;
            leaving.clear();
        }
        if (!old.empty()) CHECK(!q.has(old[random() % old.size()]));
        CHECK(q.taken() == there.size());
    }
    for (const auto& [number, h] : there) CHECK(q.has(h));
}

void changes()
{
    ComingChanges c;
    CHECK(c.take(0).empty());
    c.want(5, {.there = true, .mesh = 1}, false);
    CHECK(c.take(0).size() == 1 && c.waiting() == 0);       // the first one waits for nobody
    c.want(5, {.there = true, .mesh = 2}, false);
    c.want(6, {.there = true}, false);
    CHECK(c.take(0.05).empty() && c.waiting() == 2);
    c.want(5, {}, false);                                   // the last word counts
    const auto both = c.take(0.1);
    CHECK(both.size() == 2 && !both.at(5).there && both.at(6).there);
    c.want(1, {.there = true}, false);
    c.want(2, {.there = true}, true);                       // now: and whoever is waiting comes along
    CHECK(c.take(0.11).size() == 2);
    c.want(3, {.there = true}, false);
    CHECK(c.take(0.15).empty() && c.take(0.22).size() == 1);

    // Strangers to the tree: whoever appears far from where his place was.
    const auto at = [](float x, float y, float z) { return glm::translate(glm::mat4(1.0f), glm::vec3(x, y, z)); };
    CHECK(!comes_as_stranger(at(5, 0, 5), at(5, 0, 5)) && !comes_as_stranger(at(5, 0, 5), at(6, 0.5f, 6)) && comes_as_stranger(at(5, 0, 5), at(5, 0, 7.1f)) && comes_as_stranger(at(0, 0, 0), at(0, 40, 0)));

    // Never more often than allowed, unless somebody insists; and nobody waits longer than that.
    std::mt19937 random(6);
    ComingChanges d;
    double last = -1, oldest = -1;
    for (int frame = 0; frame < 30'000; ++frame) {
        const double now = frame / 60.0;
        if (random() % 3 == 0) {
            d.want(random() % 100, {.there = random() % 2 == 0}, false);
            if (oldest < 0) oldest = now;
        }
        const bool waits = d.waiting() > 0;
        if (d.take(now).empty()) {
            CHECK(!waits || now - oldest < kBetweenChanges);
            continue;
        }
        CHECK(now - last >= kBetweenChanges - 1e-9);
        last = now, oldest = -1;
    }
    // Whoever insists in every frame can be counted.
    for (int i = 0; i < 90; ++i) d.want(1, {}, true), d.take(1e6 + i / 60.0);
    CHECK(d.in_a_row() == 90);
    d.take(1e6 + 2);
    CHECK(d.in_a_row() == 0);
}

void room()
{
    Room r(100, 50);
    CHECK(r.left() == 50 && r.largest() == 50 && !r.take(0, 0) && !r.take(51, 0) && !Room().take(1, 0));
    const auto a = r.take(20, 0), b = r.take(20, 0), c = r.take(10, 0);
    CHECK(a == 100u && b == 120u && c == 140u && r.left() == 0 && !r.take(1, 0));
    CHECK(r.give_back(120, 5) && !r.give_back(120, 5) && !r.give_back(121, 5) && !r.take(1, 7));        // it rests
    CHECK(r.take(5, 8) == 120u && r.largest() == 15);
    CHECK(r.give_back(100, 10) && r.give_back(120, 10) && r.take(41, 20) == std::nullopt && r.largest() == 40);       // three gaps became one
    CHECK(r.take(40, 20) == 100u);

    // By chance, held against a list of who has which number.
    std::mt19937 random(9);
    // What nobody has used is free at once.
    {
        Room p(0, 100);
        const auto a = p.take(60, 5);
        CHECK(a && !p.take(60, 5) && p.put_back(*a) && !p.put_back(*a) && !p.rests() && p.take(60, 5) == 0u);
        CHECK(p.give_back(0, 5) && p.rests() && !p.take(60, 5) && p.take(60, 5 + kPlaceRests) == 0u && !p.rests());
    }
    Room q(7, 1000);
    std::vector<uint32_t> owner(1007, 0);                       // 0: free
    std::vector<uint64_t> left(1007, 0);                        // when it was given back last
    std::map<uint32_t, uint32_t> there;
    uint32_t next = 1;
    for (uint64_t frame = kPlaceRests; frame < 60'000; ++frame) {
        if (random() % 2) {
            const uint32_t count = 1 + random() % 90;
            const auto first = q.take(count, frame);
            if (!first) {                                       // then there is really no gap that large
                uint32_t gap = 0, most = 0;
                for (uint32_t i = 7; i < 1007; ++i) most = std::max(most, gap = owner[i] == 0 && (left[i] == 0 || frame >= left[i] + kPlaceRests) ? gap + 1 : 0);
                CHECK(most < count && most == q.largest());
                continue;
            }
            CHECK(*first >= 7 && *first + count <= 1007);
            for (uint32_t i = *first; i < *first + count; ++i) {
                CHECK(owner[i] == 0 && (left[i] == 0 || frame >= left[i] + kPlaceRests));
                owner[i] = next;
            }
            there[*first] = count;
            ++next;
        } else if (!there.empty()) {
            const auto who = std::next(there.begin(), static_cast<ptrdiff_t>(random() % there.size()));
            CHECK(q.give_back(who->first, frame));
            for (uint32_t i = who->first; i < who->first + who->second; ++i) owner[i] = 0, left[i] = frame;
            there.erase(who);
        }
    }
    for (const auto& [first, count] : there) CHECK(q.give_back(first, 60'000));
    CHECK(q.take(1000, 70'000) == 7u);                          // everything has come back, in one piece
}

}   // namespace

int main()
{
    places();
    changes();
    room();
    std::printf(g_failures == 0 ? "whoever comes finds a place, and whoever goes leaves it\n" : "comings are WRONG\n");
    return g_failures == 0 ? 0 : 1;
}
