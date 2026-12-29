// The star system: the file that the game has, damaged ones, and what is near or in the way.
#include "check.h"
#include "game/sim/system.h"

#include <cmath>
#include <map>
#include <string>

namespace {

const std::string kSmall = "sun S radius=700000\nplanet P of=S at=150000000,0,0 radius=6400 ground=seas ring=1 # a comment\nmoon M of=P at=0,0,60000 radius=1700\nplace A of=P at=0,9000,0 file=a\n";

void ours()
{
    System s;
    const std::string wrong = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", s);
    CHECK(wrong.empty(), "%s", wrong.c_str());
    std::map<Body::Ground, int> of;
    int around_a_planet = 0;
    for (const Body& b : s.bodies) {
        ++of[b.ground];
        for (const Body& p : s.bodies) around_a_planet += &p != &b && b.ground != Body::Ground::Sun && p.ground != Body::Ground::Sun && glm::distance(p.place, b.place) < 2e9 && p.radius > 3 * b.radius;
    }
    CHECK(s.bodies.size() == 8 && of[Body::Ground::Sun] == 1 && around_a_planet == 4, "a sun, three planets, four moons");
    CHECK(s.places.size() >= 2 && s.places[0].name == "Kestrel", "one begins at Kestrel");
    for (const Place& p : s.places) CHECK(nearest_ground(s, p.place).above >= kLowestPlace, "%s is too low", p.name.c_str());
    // The first trip, and the way there is free.
    // Three places around one planet, each with a lane to the next one, and no world in the way of any.
    CHECK(s.lanes.size() == 3, "%zu lanes", s.lanes.size());
    for (size_t i = 0; i < s.lanes.size(); ++i) {
        const glm::dvec3 a = s.places[s.lanes[i].a].place, b = s.places[s.lanes[i].b].place;
        CHECK(s.lanes[i].a == i && s.lanes[i].b == (i + 1) % s.lanes.size(), "one after the other, and round again");
        CHECK(glm::distance(a, b) > 4.5e7 && glm::distance(a, b) < 6.2e7 && !in_the_way(s, a, b, 1.2), "lane %zu is %.0f km long", i, glm::distance(a, b) / 1000);
    }
    const double trip = glm::distance(s.places[0].place, s.places[1].place);
    CHECK(trip > 5e7 && trip < 7e7 && !in_the_way(s, s.places[0].place, s.places[1].place, 1.2), "%.0f km from Kestrel to the mine", trip / 1000);
}

void damaged()
{
    System s;
    CHECK(system_read(kSmall, s).empty() && s.bodies.size() == 3 && s.places.size() == 1, "%s", system_read(kSmall, s).c_str());
    CHECK(s.places[0].place == glm::dvec3(150000000e3, 9000e3, 0) && s.bodies[2].place.z == 60000e3 && s.bodies[1].ring == 1, "in metres, from the sun");
    const auto refused = [&](const std::string& was, const std::string& now, int line) {
        std::string text = kSmall;
        text.replace(text.find(was), was.size(), now);
        System other = s;
        const std::string wrong = system_read(text, other);
        CHECK(wrong.starts_with("line " + std::to_string(line) + ":") && other.places.size() == s.places.size(), "'%s' instead of '%s': %s", now.c_str(), was.c_str(), wrong.c_str());
    };
    refused("sun S", "star S", 1), refused("sun S radius=700000\n", "", 1), refused("planet P", "sun P", 2), refused("moon M", "moon P", 3), refused("moon M", "moon M/..", 3);
    refused("of=S", "of=X", 2), refused("of=S ", "", 2), refused("at=150000000,0,0", "at=150000000,0", 2), refused("at=150000000,0,0", "at=nan,0,0", 2), refused("at=150000000,0,0", "at=0,0,0", 2), refused("at=150000000,0,0", "at=1e300,0,0", 2);
    refused("radius=6400", "radius=-1", 2), refused("radius=6400", "radius=6400km", 2), refused("radius=6400", "", 2), refused("ground=seas", "ground=cheese", 2), refused("ring=1", "ring", 2), refused("ring=1", "rings=1", 2);
    refused("file=a", "file=a\nlane A B", 5), refused("file=a", "file=a\nlane A A", 5), refused("file=a", "file=a\nplace B of=P at=0,-9000,0 file=b\nlane A B", 6), refused("at=0,9000,0", "at=0,7000,0", 4), refused("file=a", "", 4), refused("file=a", "file=../a", 4), refused("file=a", "file=a looks=0,0,0", 4), refused("file=a", "file=a looks=0,1,0", 4), refused("of=S", "looks=1,0,0 of=S", 2);
    CHECK(system_read(kSmall.substr(0, kSmall.size() - 1) + " looks=0,0,-0.5", s).empty() && s.places[0].looks == glm::dvec3(0, 0, -1) && !s.places[0].shape, "where it looks");
    System none;
    CHECK(!system_read("", none).empty() && !system_read("sun S radius=700000", none).empty(), "nowhere to begin");
    std::string many = "sun S radius=700000\n";
    for (int i = 0; i < 200; ++i) many += "planet P" + std::to_string(i) + " of=S at=" + std::to_string(1000000 * (i + 2)) + ",0,0 radius=100\n";
    CHECK(!system_read(many + "place A of=P0 at=0,9000,0 file=a", none).empty(), "too many");
}

void ways()
{
    System s;
    (void)system_read(kSmall, s);
    const glm::dvec3 planet = s.bodies[1].place;
    const Near near = nearest_ground(s, planet + glm::dvec3(0, 6500e3, 0));
    CHECK(near.body == 1 && std::abs(near.above - 100e3) < 1, "100 km above the planet");
    CHECK(nearest_ground(s, planet).above < 0, "inside");
    CHECK(in_the_way(s, planet - glm::dvec3(2e7, 0, 0), planet + glm::dvec3(2e7, 0, 0)) == size_t{1}, "through the planet");
    CHECK(!in_the_way(s, planet - glm::dvec3(2e7, 0, 0), planet - glm::dvec3(1e7, 0, 0)) && !in_the_way(s, planet, planet), "before it, and nowhere");
    CHECK(!in_the_way(s, planet + glm::dvec3(-2e7, 7e6, 0), planet + glm::dvec3(2e7, 7e6, 0)) && in_the_way(s, planet + glm::dvec3(-2e7, 7e6, 0), planet + glm::dvec3(2e7, 7e6, 0), 1.2) == size_t{1}, "past it, and too close to it");
}

}   // namespace

int main()
{
    ours();
    damaged();
    ways();
    return all_checked("system");
}
