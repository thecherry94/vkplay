// Which places are on the card: whatever somebody does, never more than there are berths, never one gone that is still in use, and whoever waits gets what he waits for.
#include "scenes/space/place_loader.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>

namespace {

int g_failures = 0;
void expect(bool ok, const char* what)
{
    if (ok) return;
    if (++g_failures < 20) std::printf("FAIL %s\n", what);
}

// Brings things after some frames, and lets go of them after some.
struct Door {
    struct Mesh {
        std::string file;
        uint32_t berth;
        int in, out = -1;
        bool never;
    };
    std::map<uint32_t, Mesh> meshes;
    uint32_t next = 1;
    uint64_t chance;
    std::set<std::string> broken;
    std::string stands;                 // the file of the place that is shown just now

    PlaceDoor door()
    {
        PlaceDoor d;
        d.arrives = [this](const std::string& file, const std::string&, uint32_t berth) {
            for (const auto& [n, m] : meshes) expect(m.berth != berth || m.file == file, "two places in one berth");
            meshes[next] = {file, berth, static_cast<int>(chance_next(chance) % 90), -1, broken.contains(file)};
            return Handle{next++, 1};
        };
        d.how_far = [this](Handle h) { const Mesh& m = meshes.at(h.number); return m.never ? PlaceDoor::Far::Never : m.in <= 0 ? PlaceDoor::Far::Ready : PlaceDoor::Far::Comes; };
        d.leaves = [this](Handle h) {
            Mesh& m = meshes.at(h.number);
            expect(m.file != stands, "somebody takes away what is still shown");
            if (m.out < 0) m.out = static_cast<int>(chance_next(chance) % 6);
            return m.out-- == 0 && (meshes.erase(h.number), true);
        };
        return d;
    }
    void frame() { for (auto& [n, m] : meshes) --m.in; }
};

void by_chance()
{
    uint32_t came = 0, longest = 0;
    for (uint64_t seed = 1; seed <= 60; ++seed) {
        Door world{.chance = seed};
        if (seed % 5 == 0) world.broken = {"p3"};
        const PlaceDoor door = world.door();
        PlaceLoader loader;
        uint64_t chance = seed * 31;
        const auto body = [](uint64_t i) { return PlaceBody{"p" + std::to_string(i), {"it", "its lights"}}; };
        std::vector<PlaceBody> wanted = {body(0)};
        uint32_t waits = 0;
        for (int frame = 0; frame < 6000; ++frame) {
            if (chance_share(chance) < 0.01) {
                // He goes somewhere else: whatever is shown stays wanted until it is not shown any more.
                const uint64_t to = chance_next(chance) % 7;
                std::vector<PlaceBody> now;
                if (!world.stands.empty() && chance_share(chance) < 0.5) now.push_back(body(static_cast<uint64_t>(world.stands[1] - '0')));
                else world.stands.clear();
                if (now.empty() || now[0].file != body(to).file) now.push_back(body(to));
                wanted = now, waits = 0;
            }
            loader.step(door, wanted), world.frame();
            const PlaceBody& first = wanted[0];
            const PlaceDoor::Far far = loader.how_far(first);
            expect((far == PlaceDoor::Far::Ready) == bool(loader.mesh(first, "it")) && !loader.mesh(first, "something else"), "its meshes are there when it is");
            if (far == PlaceDoor::Far::Ready) world.stands = first.file;
            waits = far == PlaceDoor::Far::Comes ? waits + 1 : 0, longest = std::max(longest, waits);
            expect(far != PlaceDoor::Far::Never || world.broken.contains(first.file), "only what is broken never comes");
            std::set<std::string> there;
            for (const auto& [n, m] : world.meshes) there.insert(m.file);
            expect(there.size() <= kBerths, "no more places than berths");
        }
        came += loader.facts().came;
    }
    std::printf("%u places came; the longest wait was %u frames\n", came, longest);
    expect(came > 1000 && longest < 260, "everybody gets what he waits for");
}

// What a journey wants.
void wanted()
{
    System system;
    expect(system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", system).empty() && system.places.size() >= 4, "the system");
    Journey j;
    j.system = system, j.fixed = system.places.size();
    j.fight.world.ships = {{.id = 1, .place = system.places[0].place + glm::dvec3(3000, 0, 0)}}, j.fight.player = 1;
    const auto is = [&](std::vector<size_t> right, const char* what) { expect(places_wanted(j) == right, what); };
    j.here = 0, j.last_station = 0, j.drive.goal = 1;
    is({0, 1}, "at the first one, and a goal chosen: that one is fetched early");
    j.drive.state = Drive::State::On, j.main_goal = 1;
    is({0, 1}, "on the way, still close");
    j.here = {}, j.fight.world.ships[0].place += glm::dvec3(5e9, 0, 0);
    is({1, 0}, "far out: the goal first, and where one would begin again");
    j.drive.goal = 3, j.main_goal = 3, j.last_station = 1;
    is({3, 1}, "another goal");
    j.system.places.push_back({.name = "", .file = "rubble", .place = j.fight.world.ships[0].place, .held = false}), j.here = 4;
    is({3, 1}, "in rubble nothing has to be fetched");
    j.system.places[3].gone = true;
    is({1}, "what is gone is not fetched");
    expect(place_around(system, 0).objects.size() == system.posts.size() + 1 && !system.posts.empty() && std::ranges::count(place_around(system, 0).objects, "harbour_town") == 1 && place_around(system, 1).file.empty(), "small stations stand around the first one, and one more body turns in the harbour");
    expect(place_body(system.places[3]).objects.size() == 3 && place_body(system.places[0]).objects == std::vector<std::string>{"station"}, "a nest has lights that go out");
}

}   // namespace

int main()
{
    by_chance();
    wanted();
    if (g_failures == 0) std::printf("places come and go in order\n");
    return g_failures ? 1 : 0;
}
