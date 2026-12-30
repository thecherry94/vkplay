// The shapes of ships: a made-up one whose distances are known, damaged files, and the real ones, where shots hit what one sees and pass by where nothing is.
#include "check.h"
#include "base/platform.h"
#include "game/sim/hull.h"
#include "game/sim/touch.h"
#include "game/sim/tuning.h"
#include "game/sim/weapons.h"

#include <cmath>
#include <string>
#include <vector>

namespace {

Tuning g_tuning;

// A ball of 3 metres, in cells of half a metre.
std::vector<uint8_t> ball_file()
{
    const std::string head = "hull 1\n21 21 21\n0.5 -5 -5 -5\n0.05\n1\n0 0 0 3\ncells\n";
    std::vector<uint8_t> bytes(head.begin(), head.end());
    for (int z = 0; z < 21; ++z)
        for (int y = 0; y < 21; ++y)
            for (int x = 0; x < 21; ++x) bytes.push_back(static_cast<uint8_t>(static_cast<int8_t>(std::lround((glm::length(glm::dvec3(x, y, z) * 0.5 - 5.0) - 3) / 0.05))));
    return bytes;
}

void known()
{
    HullShape s;
    const std::vector<uint8_t> file = ball_file();
    CHECK(hull_read(file, s).empty(), "the ball is a hull");
    CHECK(std::abs(hull_distance(s, {0, 0, 4}) - 1) < 0.06 && std::abs(hull_distance(s, {1, 1, 0.3}) + 3 - glm::length(glm::dvec3(1, 1, 0.3))) < 0.1, "distances outside and inside");
    CHECK(hull_distance(s, {100, 0, 0}) > 90 && hull_distance(s, {100, 0, 0}) < 97.1, "far away: never more than it is");
    CHECK(glm::distance(hull_normal(s, {2, 2, 1}), glm::normalize(glm::dvec3(2, 2, 1))) < 0.05, "the way it looks");
    CHECK(std::abs(way_to_hull(s, {0, 0, 1000}, {0, 0, -2000}, 1) - 0.498) < 2e-4, "from far away, to a metre above it");
    CHECK(way_to_hull(s, {4.2, 0, 1000}, {0, 0, -2000}, 1) == 2 && way_to_hull(s, {3.8, 0, 1000}, {0, 0, -2000}, 1) < 1, "past it, and just not past it");
    CHECK(way_to_hull(s, {0, 0, 1000}, {0, 0, -900}, 1) == 2 && way_to_hull(s, {0, 0, 1000}, {0, 0, 900}, 1) == 2 && way_to_hull(s, {0, 0, 9}, {}, 1) == 2, "too short, away, nowhere");
    CHECK(way_to_hull(s, {0, 0, 3.5}, {0, 0, -9}, 1) == 0 && way_to_hull(s, {0, 0, 3.5}, {0, 0, 9}, 1) == 2, "who begins inside is hit on the way in, and not on the way out");

    // Nothing in a file is believed.
    int refused = 0, tried = 0;
    const auto refuse = [&](std::vector<uint8_t> bytes) { HullShape other = s; ++tried, refused += !hull_read(bytes, other).empty() && other.far == s.far; };
    const auto with = [&](const std::string& was, const std::string& now) {
        std::string text(file.begin(), file.end());
        text.replace(text.find(was), was.size(), now);
        refuse({text.begin(), text.end()});
    };
    refuse({}), refuse({file.begin(), file.end() - 1}), refuse({file.begin(), file.begin() + 30});
    with("hull 1", "hull 2"), with("21 21 21", "21 21 22"), with("21 21 21", "-1 21 21"), with("21 21 21", "1 1 9261"), with("0.5", "nan"), with("0.5", "0"), with("-5", "1e30"), with("0.05", "-1");
    with("\n1\n0 0", "\n0\n0 0"), with("\n1\n0 0", "\n33\n0 0"), with("0 0 0 3", "0 0 0 inf"), with("0 0 0 3", "0 0 0"), with("0 0 0 3", "0 0 0 3 4");
    CHECK(refused == tried, "%d of %d damaged files are refused", refused, tried);
}

struct Shot1 {
    float shield = 0, hull = 0;         // what is gone
    std::vector<Event> events;
};
// One laser from a place seen from the target, for one step. `spin`: how fast the target turns.
Shot1 lasers(ShipKind kind, float shield, const glm::dvec3& from, const glm::dvec3& to, float spin = 0)
{
    World world;
    Ship& target = world_add(world, g_tuning, kind, 1, {1e6, -2e5, 40});
    target.shield = shield, target.spin.y = spin;
    const uint32_t id = target.id;
    const glm::dvec3 at = target.place;
    Ship& me = world_add(world, g_tuning, ShipKind::Fighter, 0, at + from, glm::quatLookAt(glm::normalize(to - from), std::abs(glm::normalize(to - from).y) < 0.9 ? glm::dvec3(0, 1, 0) : glm::dvec3(0, 0, 1)));
    ShipInput fire;
    fire.first = fire.armed = true;
    const std::vector<ShipInput> inputs = {{}, fire};
    Shot1 out;
    me.armed = 1;
    weapons_step(world, {}, inputs, {}, g_tuning, out.events);
    const Ship* now = world_find(world, id);
    out.shield = shield - now->shield, out.hull = 1 - now->hull;
    for (Event& e : out.events) e.at -= at;
    return out;
}

void hits()
{
    g_tuning.laser.width = 0.5f;        // so that one hits only what is there
    const auto hit = [](ShipKind kind, float shield, double x, double y) { const Shot1 s = lasers(kind, shield, {x, y, 600}, {x, y, 0}); return s.shield > 0 || s.hull > 0; };
    // From behind, without a shield. What the three balls got wrong: its side engines, its wings; and nothing is where nothing is.
    CHECK(hit(ShipKind::Heavy, 0, 7.4, -1.1) && hit(ShipKind::Heavy, 0, -8.8, -1.1) && hit(ShipKind::Heavy, 0, 0, 0), "the heavy one's engines, and its middle");
    CHECK(hit(ShipKind::Fighter, 0, 6.6, -0.6) && hit(ShipKind::Light, 0, -6.0, 1.0), "wings");
    for (const ShipKind kind : {ShipKind::Fighter, ShipKind::Light}) CHECK(!hit(kind, 1, 0, 8) && !hit(kind, 1, 0, -6) && !hit(kind, 1, 6, 6), "with a shield: not where there is only space around it");
    CHECK(!hit(ShipKind::Heavy, 1, 0, 14) && !hit(ShipKind::Heavy, 1, 15, 9), "nor around the heavy one");
    // Where the shield is told to be hit it lies as far above the hull as everywhere, whatever the way there.
    int many = 0;
    double worst = 0, off_normal = 0;
    uint64_t chance = 5;
    for (int i = 0; i < 3000; ++i) {
        const ShipKind kind = static_cast<ShipKind>(i % 3);
        const HullShape& shape = *g_tuning.hulls.of[static_cast<size_t>(kind)];
        glm::dvec3 from = chance_ball(chance);
        from = glm::normalize(from) * 500.0;
        const Shot1 s = lasers(kind, 1, from, chance_ball(chance) * 6.0);
        for (const Event& e : s.events) {
            if (e.what != Event::What::HitShield) continue;
            ++many;
            worst = std::max(worst, std::abs(hull_distance(shape, e.at) - kShieldAbove));
            off_normal = std::max(off_normal, 1 - glm::dot(glm::dvec3(e.normal), hull_normal(shape, e.at)));
        }
    }
    std::printf("%d of 3000 lasers hit a shield, at most %.2f m off its surface\n", many, worst);
    CHECK(many > 1000 && worst < 0.25 && off_normal < 1e-3, "hits lie on the shield: %.3f m, %.4f", worst, off_normal);
    // It leans into its turn, and its wings with it: 40 degrees at most.
    const double c = std::cos(0.7), s = std::sin(0.7);
    const auto wing = [&](float spin, double sign) {            // its tip, 6.6 m beside and 0.6 m below the middle, turned with it
        const double x = 6.6 * c + sign * 0.6 * s, y = sign * 6.6 * s - 0.6 * c;
        return lasers(ShipKind::Fighter, 0, {x, y, 600}, {x, y, 0}, spin).hull > 0;
    };
    CHECK(wing(9, 1) && !wing(9, -1) && wing(-9, -1) && !wing(-9, 1) && !wing(0, 1), "a wing is where one sees it");
}

void touching()
{
    // The wing of a ship that flies past a rock. Three balls did not have any.
    for (const double beside : {6.2, 8.5}) {
        World world;
        Ship& ship = world_add(world, g_tuning, ShipKind::Fighter, 0, {0, 0, 0});
        ship.speed = {0, 0, -100};
        const std::vector<Before> before = {{{0, 0, 0}, ship.facing}};
        ship.place = {0, 0, -0.8};
        Rock rock;
        rock.place = {beside + 5, -0.6, 4.5}, rock.size = 5;
        std::vector<Event> events;
        touch_step(world, before, RockGrid({rock}), g_tuning, events);
        CHECK((ship.place.x < -0.01) == (beside < 7), "a wing at a rock %.1f m beside the ship", beside);
    }
    for (size_t kind = 0; kind < g_tuning.hulls.of.size(); ++kind) {
        const auto& shape = g_tuning.hulls.of[kind];
        const bool large = giant(static_cast<ShipKind>(kind));      // these are met by their measured hull, and not by balls
        const double coarse = large ? 9 : kind < 3 ? 1 : 2.6;             // whoever stands somewhere may be a little fatter than he looks: a reactor's cage, the back of a dish
        CHECK(shape->reach > (kind < 3 ? 8 : 3) && shape->reach < (kind < 3 ? 21 : kind < 6 ? 54 : large ? 360 : 85) && shape->balls.size() <= kMostHullBalls, "balls that fit, reach %.1f", shape->reach);
        double out = 0;
        for (const HullBall& b : shape->balls) {
            const double middle = hull_distance(*shape, b.place);
            CHECK(middle < 0.4 * coarse, "a ball whose middle is outside, %.1f", middle);
            out = std::max(out, middle + static_cast<double>(b.radius));
        }
        CHECK(out < 1.9 * coarse, "a ball that sticks out, by %.1f m", out);
    }
}

}   // namespace

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    known();
    hits();
    touching();
    return all_checked("hull");
}
