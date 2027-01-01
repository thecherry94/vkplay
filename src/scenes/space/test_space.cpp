// What a pointer says to a ship, how the camera follows, and where marks lie on the screen: all without a card.
#include "base/camera.h"
#include "base/effects.h"
#include "base/model_data.h"
#include "game/sim/system.h"
#include "scenes/space/arrivals.h"
#include "scenes/space/cockpit.h"
#include "scenes/space/fight_shown.h"
#include "scenes/space/hud.h"
#include "game/nest.h"
#include "game/pilots/pilot.h"
#include "scenes/space/mine_shown.h"
#include "scenes/space/mounts.h"
#include "scenes/space/nest_shown.h"
#include "scenes/space/ship_outline.h"
#include "base/voice.h"
#include "scenes/space/yard_shown.h"
#include "scenes/space/steering.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <future>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <cstdio>

namespace {

int g_failures = 0;
void expect(bool ok, const char* what)
{
    if (ok) return;
    std::printf("FAIL %s\n", what);
    ++g_failures;
}

void steering()
{
    expect(turn_from_pointer({0, 0}) == glm::vec2(0) && turn_from_pointer({0.02f, -0.02f}) == glm::vec2(0) && turn_from_pointer({NAN, 0}) == glm::vec2(0), "a hand at rest does not turn the ship");
    const glm::vec2 right = turn_from_pointer({0.6f, 0}), up = turn_from_pointer({0, 3});
    expect(std::abs(right.y + 1) < 1e-5f && std::abs(right.x) < 1e-6f, "far to the right: all to the right");
    expect(std::abs(up.x - 1) < 1e-5f && std::abs(up.y) < 1e-6f, "above: nose up, and never more than all");
    float before = 0;
    for (float x = 0.04f; x < 0.7f; x += 0.01f) {
        const float turns = -turn_from_pointer({x, 0}).y;
        expect(turns >= before, "farther out turns harder");
        before = turns;
    }
    expect(-turn_from_pointer({0.15f, 0}).y < 0.15f, "and gently near the middle");

    const float most = glm::radians(12.0f);
    expect(glm::distance(within_cone({0, 0, -5}, 12), {0, 0, -1}) < 1e-6f, "straight ahead stays");
    const glm::vec3 d = within_cone({1, 0, 0}, 12);
    expect(std::abs(glm::length(d) - 1) < 1e-5f && std::abs(std::acos(-d.z) - most) < 1e-4f && d.x > 0, "to the side: the edge of the cone");
    expect(within_cone({0, 0, 3}, 12) == glm::vec3(0, 0, -1) && within_cone({NAN, 0, 0}, 12) == glm::vec3(0, 0, -1), "behind, or nonsense: ahead");

    Controls c;
    c.held.set('W'), c.held.set('A'), c.held.set(Controls::Space), c.held.set('Q');
    c.buttons[1] = true;
    const ShipInput in = input_from(c, {0, 0, -1});
    expect(in.thrust == glm::vec3(-1, 0, 1) && in.turn.z == 1 && in.assist_off && in.second && in.armed && !in.first && !in.boost, "keys mean what the first picture says");
    c.buttons[1] = false;
    expect(!input_from(c, {0, 0, -1}).armed, "without a trigger nobody asks for weapons");
    c.held.set(Controls::Ctrl);
    expect(input_from(c, {0, 0, -1}).burst && input_from(c, {0, 0, -1}).thrust.x == -1, "a burst, to the left");
    c.held.reset(Controls::Ctrl);
    c.buttons[2] = true;
    expect(!input_from(c, {0, 0, -1}).missile && !input_from(c, {0, 0, -1}).armed, "who looks around shoots nothing");
}

// The weapons on their mounts: at both ends they rest where they belong, in between nothing jumps, and the lasers look where the pilot does only once they are up.
void mounts()
{
    const auto corner = [](const MountPart& p) { return glm::vec3(p.at * glm::vec4(0.3f, 0.4f, -0.9f, 1)); };
    for (const auto& [kind, side, count] : {std::tuple{ShipKind::Fighter, uint8_t{0}, 22}, {ShipKind::Light, uint8_t{1}, 1}, {ShipKind::Heavy, uint8_t{1}, 1}}) {
        const glm::vec3 aim = glm::normalize(glm::vec3(0.3f, 0.2f, -1));
        Mounts before = mounts_of(kind, side, 0, aim);
        expect(before.count == count, "as many parts as there are");
        const glm::vec3 in = before.guns[1];
        float worst = 0;
        for (int i = 1; i <= 132; ++i) {
            const Mounts now = mounts_of(kind, side, static_cast<float>(i) / 132, aim);
            for (size_t k = 0; k < static_cast<size_t>(count); ++k) worst = std::max(worst, glm::distance(corner(now.parts[k]), corner(before.parts[k])));
            before = now;
        }
        std::printf("the fastest part of a ship of kind %d moves %.2f m/s\n", static_cast<int>(kind), static_cast<double>(120 * worst));
        expect(worst < 0.12f, "nothing jumps");
        if (count == 1) {
            expect(before.barrels == 2 && before.guns[1].z < in.z - 1.5f && std::abs(before.guns[1].x + before.guns[0].x) < 1e-5f, "the barrels come out ahead, on both sides");
            continue;
        }
        expect(before.barrels == 1 && before.guns[0] == before.guns[1] && in.y > -0.85f && before.guns[1].y < -1.2f && before.guns[1].z < in.z - 0.5f, "one gun comes down out of the belly, and its barrel ahead");
        expect(mounts_of(kind, side, 1, glm::normalize(glm::vec3(0, 0.4f, -1))).guns[0].y < -1.2f, "it does not shoot into the nose");
        const Mounts stowed = mounts_of(kind, side, 0, aim), out = mounts_of(kind, side, 1, aim);
        for (const int s : {0, 1}) {
            const auto turns = [&](const Mounts& m) { return glm::normalize(glm::vec3(m.parts[static_cast<size_t>(5 + s)].at * glm::vec4(0, 0, -1, 0))); };
            expect(glm::distance(turns(stowed), {0, 0, -1}) < 1e-5f && glm::distance(turns(out), aim) < 1e-5f, "a laser looks ahead in its bay, and where the pilot does when it is out");
            expect(stowed.lasers[s].y < 0.6f && out.lasers[s].y > 1.1f, "it comes up out of the engine");
        }
    }
}

// Out of fast flight: first a light, then it comes from far behind, drawn out, and stands at its place without a jump, before the rules let anybody shoot at it.
void arrivals()
{
    for (const float length : {8.0f, 18.0f, 150.0f}) {
        const float ends = kOmen + arrival_brakes(length);
        float back = 1e9f, longer = 1e9f, jump = 0;
        for (float t = kOmen; t <= ends + 0.02f; t += 1.0f / 240) {
            const ArrivalLook a = arrival_look(t, length);
            expect(a.there && a.back <= back && a.longer <= longer && a.longer >= 1, "nearer and shorter all the time");
            if (t > ends - 0.05f) jump = std::max(jump, back - a.back);
            back = a.back, longer = a.longer;
        }
        expect(back == 0 && longer == 1 && jump < 0.05f * length, "and then it stands, without a jerk");
        expect(!arrival_look(0.1f, length).there && arrival_look(0.3f, length).omen > 0.3f && arrival_look(ends + kWakeLasts + 0.1f, length).over, "a light first, and in the end nothing");
        if (length < 60) expect(ends <= kFallsOutFor + 1e-3f, "nobody shoots at a streak");
    }
    float out = 0, most = 0;
    for (float t = 0; t < kTears + kPushes + kDrifts; t += 1.0f / 120) {
        const float now = tear_look(t).out;
        expect(now >= out, "it only comes out"), most = std::max(most, now - out), out = now;
    }
    expect(out == 1 && most < 0.03f, "all of it, bit by bit");
    const glm::vec4 stern = tear_squeezes(0.2f, 335) * glm::vec4(3, 4, 335, 1), bow = tear_squeezes(0.2f, 335) * glm::vec4(0, 0, -365, 1);
    expect(glm::distance(glm::vec3(stern), {3, 4, 335}) < 1e-3f && std::abs(bow.z - (335 - 140)) < 1e-2f, "its stern stays in the tear, its bow is as far out as there is ship");
}

// A Harrier has three mounts, and one of them is fixed; when the first was. Philipp, 2026-12-30: "The lasers of the mission at night ship don't pivot at all [...] the guns stay still while
// the lasers goes into the angles".
void lasers_of_a_harrier()
{
    Ship ship;
    ship.kind = ShipKind::Harrier, ship.arms = arms_built(ship.kind);
    const float t = std::tan(glm::radians(kAimCone));
    const glm::vec3 fixed = {0, 0, -1};
    for (const glm::vec2 turns : {glm::vec2(1, 0), glm::vec2(-1, 0), glm::vec2(0, 1), glm::vec2(0, -1), glm::vec2(0.7f, 0.7f), glm::vec2(-0.7f, -0.7f)}) {
        const glm::vec3 aim = glm::normalize(glm::vec3(t * turns, -1));
        ship.guns[1].aim = fixed, ship.guns[0].aim = ship.guns[2].aim = aim;
        expect(mounts_aim(ship) == aim, "the mount that turns says where");
        const Mounts out = mounts_of(ship.kind, 0, 1, mounts_aim(ship), 0, ship.arms), stowed = mounts_of(ship.kind, 0, 0, aim, 0, ship.arms);
        int lasers = 0;
        for (int i = 0; i < out.count; ++i) {
            const auto looks = [&](const Mounts& m) { return glm::normalize(glm::vec3(m.parts[static_cast<size_t>(i)].at * glm::vec4(0, 0, -1, 0))); };
            const std::string mesh = out.parts[static_cast<size_t>(i)].mesh;
            if (mesh == "arm_beam") ++lasers, expect(glm::distance(looks(out), aim) < 1e-5f && glm::distance(looks(stowed), fixed) < 0.02f, "a laser looks along its beam, and ahead in its bay");
            if (mesh == "fighter_gun") expect(glm::distance(looks(out), fixed) < 1e-5f, "the fixed gun looks where the nose does");
        }
        expect(lasers == 2 && out.lasers[0].y > stowed.lasers[0].y + 0.7f, "two of them, up out of the shoulders");
    }
    // Its drums: with the stick at rest both lie alike; pulled up both turn the same way, rolled or yawed against each other, and neither ever leaves its fork.
    const auto blows = [](bool left, const glm::vec3& pulls) { return glm::normalize(glm::vec3(drum_of(left, pulls) * glm::vec4(0, 1, 0, 0))); };
    for (const bool left : {false, true}) {
        expect(blows(left, {}).y > 0.96f && std::abs(blows(left, {}).z) < 1e-5f, "at rest its mouths look up and down");
        expect(blows(left, {1, 0, 0}).z > 0.8f && blows(left, {-1, 0, 0}).z < -0.8f, "it turns with the bow");
        for (const glm::vec3 pulls : {glm::vec3(1, 1, 1), glm::vec3(-1, 1, -1), glm::vec3(0, -1, 1)}) expect(glm::distance(glm::vec3(drum_of(left, pulls)[3]), glm::vec3(drum_of(left, {})[3])) < 1e-5f, "it stays in its fork");
    }
    expect(blows(false, {0, 1, 0}).z * blows(true, {0, 1, 0}).z < -0.1f && blows(false, {0, 0, 1}).z * blows(true, {0, 0, 1}).z < -0.1f, "left and right against each other");
    // And a fighter whose laser is fixed while its gun turns.
    ship = {};
    ship.arms.guns[0].fixed = true, ship.guns[0].aim = fixed, ship.guns[1].aim = glm::normalize(glm::vec3(0.2f, 0, -1));
    expect(mounts_aim(ship) == ship.guns[1].aim, "the gun turns although the laser does not");
}

// Whoever flies a Lancer himself opens its bow with the trigger, and shoots when it is open; any other ship shoots at once.
void a_trigger_opens_first()
{
    Ship me;
    me.kind = ShipKind::Lancer, me.armed = 1;
    const auto asks = [&](bool first) { ShipInput in; in.first = first, opens_first(me, in); return in; };
    expect(asks(true).glows && !asks(true).first, "the bow of a Lancer opens first");
    me.glow = static_cast<float>(kLancerShows) + 0.01f;
    expect(asks(true).glows && asks(true).first, "then it shoots");
    expect(!asks(false).glows && !asks(false).first, "let go, it falls shut");
    me.armed = 0;
    expect(!asks(true).glows, "nothing opens while its weapons are in");
    me = {}, me.kind = ShipKind::Harrier, me.armed = 1;
    expect(asks(true).first && !asks(true).glows, "a Harrier shoots at once");
}

// The bow of a Lancer: shut, a finger wide, open; both rams hold on to both of their ends, nothing jumps, and what it shoots comes out between the blades and never through them.
void bow_of_a_lancer()
{
    ModelData model;
    expect(model_load(VKPLAY_SOURCE_ASSETS "/models/space/lancer.gltf", model), "the Lancer opens");
    std::vector<glm::vec3> blade;
    for (const NodeData& n : model.nodes) {
        if (n.name != "lancer_blade_right") continue;
        const MeshRange& mesh = model.meshes[n.mesh];
        for (uint32_t k = 0; k < mesh.primitive_count; ++k) {
            const Primitive& p = model.primitives[mesh.first_primitive + k];
            for (uint32_t i = 0; i < p.index_count; ++i) blade.push_back(model.vertices[p.first_vertex + model.indices[p.first_index + i]].position);
        }
    }
    expect(blade.size() > 3000, "a blade with all that is on it");
    // How far the blade at the right is from the middle of the ship, ahead of the mouths.
    const auto gap = [&](const Mounts& m) {
        float least = 9;
        for (const glm::vec3& p : blade) if (const glm::vec3 q = glm::vec3(m.parts[0].at * glm::vec4(p, 1)); q.z < -8.4f) least = std::min(least, q.x);
        return least;
    };
    const Mounts shut = mounts_of(ShipKind::Lancer, 1, 0, {0, 0, -1}), armed = mounts_of(ShipKind::Lancer, 1, 1, {0, 0, -1}), open = mounts_of(ShipKind::Lancer, 1, 1, {0, 0, -1}, 0, {}, nullptr, 1);
    std::printf("the bow of a Lancer: %.0f cm beside the middle while it is shut, %.0f with its weapons out, %.0f when it shoots\n", static_cast<double>(100 * gap(shut)), static_cast<double>(100 * gap(armed)), static_cast<double>(100 * gap(open)));
    expect(gap(shut) >= -0.001f && gap(shut) < 0.05f && gap(armed) > 0.08f && gap(armed) < 0.25f && gap(open) > 1.2f, "shut, a finger wide, open");
    expect(open.count == 10 && open.barrels == 2 && open.lasers[0].x == 0 && open.lasers[0].y > open.lasers[1].y + 1, "two mouths above each other, in the middle");
    Mounts before = shut;
    float worst = 0, least = 9, most = 0;
    for (int i = 0; i <= 60; ++i) {
        const Mounts now = mounts_of(ShipKind::Lancer, 1, 1, {0, 0, -1}, 0, {}, nullptr, static_cast<float>(i) / 60);
        expect(std::string(now.parts[0].mesh) == "lancer_blade_right" && std::string(now.parts[5].mesh) == "lancer_blade_left", "one at each side");
        for (const int s : {0, 5}) for (const int k : {1, 3}) {
            const glm::mat4 &stands = now.parts[static_cast<size_t>(s + k)].at, &pushes = now.parts[static_cast<size_t>(s + k + 1)].at;
            const float size = glm::length(glm::vec3(stands[2])), apart = glm::distance(glm::vec3(stands[3]), glm::vec3(pushes[3])) / size;
            least = std::min(least, apart), most = std::max(most, apart);
            expect(glm::dot(glm::normalize(glm::vec3(stands[2])), glm::normalize(glm::vec3(pushes[2]))) < -0.9999f, "cylinder and rod look at each other");
        }
        if (i > 0) worst = std::max(worst, std::abs(gap(now) - gap(before)));
        before = now;
    }
    expect(least > 0.86f && most < 0.86f + 0.84f - 0.03f, "the rams are long enough, and not too long");
    expect(worst < 0.06f, "nothing jumps");
}

// All ships that are built this way keep their weapons in holes below two doors. Every weapon that fits there, in every position between in and out and with every aim: nothing goes through a door, nothing through the wall of its hole,
// and shut, all of it lies below the skin. Philipp, 2026-12-31: "Where would it retract to? Hardpoints have to make sense."
void holes_clear(ShipKind kind)
{
    const std::string name = kind == ShipKind::Shrike ? "shrike" : kind == ShipKind::Buzzard ? "buzzard" : kind == ShipKind::Harrier ? "harrier" : "gyrfalcon", folder = VKPLAY_SOURCE_ASSETS "/models/space/";
    std::map<std::string, std::vector<glm::vec3>> points;
    std::map<std::string, std::pair<glm::vec3, glm::vec3>> boxes;
    std::vector<std::array<glm::vec3, 3>> hull;
    std::vector<std::string> files = {name + ".gltf", "arms.gltf", "fighter/fighter.gltf"};
    if (kind != ShipKind::Gyrfalcon) files.push_back("gyrfalcon.gltf");           // whose file has the laser of all of them
    for (const std::string& file : files) {
        ModelData model;
        expect(model_load(folder + file, model), "the file opens");
        for (const NodeData& n : model.nodes) {
            auto [low, high] = std::pair{glm::vec3(1e9f), glm::vec3(-1e9f)};
            std::set<std::tuple<int, int, int>> have;
            const MeshRange& mesh = model.meshes[n.mesh];
            for (uint32_t k = 0; k < mesh.primitive_count; ++k) {
                const Primitive& prim = model.primitives[mesh.first_primitive + k];
                for (uint32_t i = 0; i < prim.index_count; ++i) {
                    const glm::vec3 q = model.vertices[prim.first_vertex + model.indices[prim.first_index + i]].position;
                    low = glm::min(low, q), high = glm::max(high, q);
                    if (have.insert({static_cast<int>(std::floor(q.x / 0.04f)), static_cast<int>(std::floor(q.y / 0.04f)), static_cast<int>(std::floor(q.z / 0.04f))}).second) points[n.name].push_back(q);
                }
            }
            boxes[n.name] = {low, high};
            if (n.name != name) continue;
            for (uint32_t k = 0; k < mesh.primitive_count; ++k) {
                const Primitive& prim = model.primitives[mesh.first_primitive + k];
                for (uint32_t i = 0; i + 2 < prim.index_count; i += 3) {
                    std::array<glm::vec3, 3> t;
                    for (uint32_t c = 0; c < 3; ++c) t[c] = model.vertices[prim.first_vertex + model.indices[prim.first_index + i + c]].position;
                    hull.push_back(t);
                }
            }
        }
    }
    const auto is_door = [](const std::string& mesh) { return mesh.find("_door_") != std::string::npos; };
    const auto weapon = [](const std::string& mesh) { return mesh.starts_with("arm_") || mesh.starts_with("fighter_"); };
    struct Hole { glm::mat4 in; float wide, long_, floor = 0; };           // from the ship into its frame
    std::vector<Hole> holes;
    const Mounts shut = mounts_of(kind, 0, 0, {0, 0, -1}, 0, arms_built(kind));
    for (int i = 0; i < shut.count; ++i) {
        const MountPart& part = shut.parts[static_cast<size_t>(i)];
        const std::string mesh = part.mesh;
        if (!is_door(mesh) || !mesh.ends_with("right")) continue;
        const float wide = -2 * boxes[mesh].first.x, deep = 2 * boxes[mesh].second.z;
        holes.push_back({glm::inverse(glm::translate(part.at, glm::vec3(-wide / 2, 0, 0))), wide, deep});
    }
    expect(holes.size() == (kind == ShipKind::Shrike ? 4u : 5u), "a hole for each weapon");
    // book-begin: open-holes
    // Nothing of the hull lies over its floor: from outside one looks into each, in the middle and beside it.
    float shallow = 9;
    for (Hole& h : holes)
        for (const glm::vec2 beside : {glm::vec2(0.07f, 0.13f), glm::vec2(-0.3f, 0.6f), glm::vec2(0.3f, -0.7f)}) {
            float skin = -9;
            for (const std::array<glm::vec3, 3>& tri : hull) {
                std::array<glm::vec3, 3> p;
                for (size_t c = 0; c < 3; ++c) p[c] = glm::vec3(h.in * glm::vec4(tri[c], 1));
                const auto turn = [&](const glm::vec3& a, const glm::vec3& b) { return (a.x - beside.x) * (b.z - beside.y) - (a.z - beside.y) * (b.x - beside.x); };
                const float a = turn(p[1], p[2]), b = turn(p[2], p[0]), c = turn(p[0], p[1]), all = a + b + c;
                if (std::abs(all) < 1e-9f || a / all < 0 || b / all < 0 || c / all < 0) continue;
                if (const float y = (a * p[0].y + b * p[1].y + c * p[2].y) / all; y < 0.6f) skin = std::max(skin, y);
            }
            shallow = std::min(shallow, -skin);
            h.floor = std::min(h.floor, skin);
        }
    std::printf("%s: its holes are open to %.0f cm at least\n", name.c_str(), static_cast<double>(100 * shallow));
    expect(shallow > 0.7f, "its holes are open");
    // book-end: open-holes
    const float t = std::tan(glm::radians(kAimCone));
    float worst_door = 0, worst_wall = 0, highest = -9, worst_floor = 0, worst_joint = 0, least_rod = 9;
    int jacks = 0;
    std::string which, wall;
    for (uint8_t made = 0; made < kArmsOfEach; ++made)
        for (const bool fixed : {false, true})
            for (const glm::vec2 turns : {glm::vec2(0), glm::vec2(1, 0), glm::vec2(-1, 0), glm::vec2(0, 1), glm::vec2(0, -1), glm::vec2(0.7f, 0.7f), glm::vec2(-0.7f, 0.7f), glm::vec2(0.7f, -0.7f), glm::vec2(-0.7f, -0.7f)})
                for (int step = 0; step <= 44; ++step) {
                    if ((step < 34 || fixed) && turns != glm::vec2(0)) continue;                 // before that they all look ahead
                    Arms arms = arms_built(kind);
                    for (size_t slot = 0; slot < 3; ++slot) arm_put(arms, slot, made);
                    if (!built_in(arms, 1)) arms.guns[1].fixed = fixed, arms_pair(arms);
                    const Mounts m = mounts_of(kind, 0, static_cast<float>(step) / 44, glm::normalize(glm::vec3(t * turns, -1)), 0, arms);
                    // book-begin: held
                    // Each weapon is held by something that stands on the floor of its hole: from there up, whatever is joined in the model meets in one place.
                    const auto at = [&](int i, const glm::vec3& p) { return glm::vec3(m.parts[static_cast<size_t>(i)].at * glm::vec4(p, 1)); };
                    const auto is = [&](int i, const char* mesh) { return i < m.count && std::string_view(m.parts[static_cast<size_t>(i)].mesh) == mesh; };
                    const auto joined = [&](const glm::vec3& a, const glm::vec3& b) { worst_joint = std::max(worst_joint, glm::distance(a, b)); };
                    int held = 0, weapons = 0;
                    for (int i = 0; i < m.count; ++i) {
                        const std::string_view mesh = m.parts[static_cast<size_t>(i)].mesh;
                        weapons += weapon(std::string(mesh)) && !mesh.starts_with("arm_jack") && !mesh.ends_with("barrel");
                        if (mesh != "arm_jack_base") continue;
                        const bool forked = is(i + 7, "arm_jack_table"), hung = is(i + 7, "arm_jack_rack");
                        expect(is(i + 1, "arm_jack_lower") && is(i + 2, "arm_jack_upper") && is(i + 3, "arm_jack_lower") && is(i + 4, "arm_jack_upper") && is(i + 5, "arm_jack_cylinder") && is(i + 6, "arm_jack_rod") && (forked || hung), "a whole jack");
                        constexpr glm::vec3 kElbow = {0, 0, -0.72f};
                        for (const int k : {0, 1}) {
                            joined(at(i + 1 + 2 * k, {}), at(i, {0, 0, k ? 0.10f : -0.10f})), joined(at(i + 1 + 2 * k, kElbow), at(i + 2 + 2 * k, kElbow));
                            joined(at(i + 2 + 2 * k, {}), at(i + 7, {0, forked ? -0.415f : -0.455f, k ? 0.10f : -0.10f})), joined(at(i + 1 + 2 * k, kElbow), at(k ? i + 5 : i + 6, {}));
                        }
                        const float size = glm::length(glm::vec3(m.parts[static_cast<size_t>(i)].at[2])), apart = glm::distance(at(i + 5, {}), at(i + 6, {})) / size;
                        least_rod = std::min({least_rod, 0.86f + 0.84f - apart, apart - 0.86f});            // so much of the rod is in the cylinder, and so much room is left before its end
                        const int carried = i + (forked ? 9 : 8);
                        expect(!forked || is(i + 8, "arm_jack_swivel"), "a fork on its table");
                        joined(at(i + 7, {}), at(carried, {}));
                        held += weapon(m.parts[static_cast<size_t>(carried)].mesh);
                    }
                    jacks = std::max(jacks, held);
                    expect(held == weapons, "nothing floats");
                    // book-end: held
                    for (int i = 0; i < m.count; ++i) {
                        const MountPart& w = m.parts[static_cast<size_t>(i)];
                        if (!weapon(w.mesh)) continue;
                        const glm::vec3 middle = glm::vec3(w.at[3]);
                        for (int k = 0; k < m.count; ++k) {
                            const MountPart& d = m.parts[static_cast<size_t>(k)];
                            if (!is_door(d.mesh) || glm::distance(glm::vec3(d.at[3]), middle) > 4) continue;
                            const glm::mat4 into = glm::inverse(d.at) * w.at;
                            const auto& [low, high] = boxes[d.mesh];
                            for (const glm::vec3& q : points[w.mesh]) {
                                const glm::vec3 p = glm::vec3(into * glm::vec4(q, 1)), in = glm::min(p - low, high - p);
                                if (const float deep = std::min({in.x, in.y, in.z}); deep > worst_door) worst_door = deep, which = std::format("{} in {} at {:.2f}, aim {:.1f} {:.1f}", w.mesh, d.mesh, static_cast<float>(step) / 44, turns.x, turns.y);
                            }
                        }
                        // Its own hole is the one whose middle it is closest to.
                        const auto hole = std::ranges::min_element(holes, {}, [&](const Hole& h) { return glm::length(glm::vec3(h.in * glm::vec4(middle, 1))); });
                        for (const glm::vec3& q : points[w.mesh]) {
                            const glm::vec3 p = glm::vec3(hole->in * w.at * glm::vec4(q, 1));
                            if (step == 0) highest = std::max(highest, p.y);
                            if (const float under = hole->floor - p.y; under > worst_floor) worst_floor = under, which = std::format("{} in the floor at {:.2f}", w.mesh, static_cast<float>(step) / 44);
                            if (p.y < -0.03f) if (const float out = std::max(std::abs(p.x) - hole->wide / 2, std::abs(p.z) - hole->long_ / 2 - 0.02f); out > worst_wall) worst_wall = out, wall = std::format("{} in the wall at {:.2f}, aim {:.1f} {:.1f}", w.mesh, static_cast<float>(step) / 44, turns.x, turns.y);
                        }
                    }
                }
    std::printf("%s: %.1f cm into a door, %.1f cm into a wall; shut, all of it lies %.0f cm below the skin; %s; %s\n", name.c_str(), static_cast<double>(100 * worst_door), static_cast<double>(100 * worst_wall), static_cast<double>(-100 * highest), which.c_str(), wall.c_str());
    std::printf("%s: %d jacks, joints %.1f mm apart at most, %.0f cm of each rod in reserve, %.1f cm into a floor\n", name.c_str(), jacks, static_cast<double>(1000 * worst_joint), static_cast<double>(100 * least_rod), static_cast<double>(100 * worst_floor));
    expect(worst_joint < 0.002f && jacks == (kind == ShipKind::Shrike ? 4 : 5), "every joint holds");
    expect(least_rod > 0.03f, "the ram is long enough, and not too long");
    expect(worst_floor < 0.012f, "nothing goes through a floor");
    expect(worst_door < 0.012f, "nothing goes through a door");
    expect(worst_wall < 0.012f, "nothing goes through a wall");
    expect(highest < -0.09f, "it lies below its doors");
    Hulls hulls;                                       // the rules shoot from where one sees the mouths
    expect(hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", hulls).empty(), "shapes and parts");
    const Mounts out = mounts_of(kind, 0, 1, {0, 0, -1}, 0, arms_built(kind));
    const std::vector<GunMount>& mounts = hulls.guns[static_cast<size_t>(kind)];
    const auto close = [&](size_t i, const glm::vec3& mouth) {
        if (glm::distance(mounts[i].place, mouth) >= 0.1f) std::printf("%s: mount %zu is said to be at %.2f %.2f %.2f and is at %.2f %.2f %.2f\n", name.c_str(), i, static_cast<double>(mounts[i].place.x), static_cast<double>(mounts[i].place.y), static_cast<double>(mounts[i].place.z), static_cast<double>(mouth.x), static_cast<double>(mouth.y), static_cast<double>(mouth.z));
        return glm::distance(mounts[i].place, mouth) < 0.1f;
    };
    expect(close(0, out.lasers[1]) && close(2, out.lasers[0]) && close(1, out.guns[1]) && (kind != ShipKind::Gyrfalcon || close(3, out.guns[0])), "mounts and mouths agree");
    if (kind != ShipKind::Shrike) return;
    // Its plates shut before the gun and never through it: beside the barrel each has a round notch.
    float through = 0;
    for (int step = 0; step <= 60; ++step) {
        const Mounts m = mounts_of(kind, 0, 1, {0, 0, -1}, 0, arms_built(kind), nullptr, static_cast<float>(step) / 60);
        const MountPart *gun = nullptr, *plates[2] = {};
        for (int i = 0; i < m.count; ++i) {
            const MountPart& part = m.parts[static_cast<size_t>(i)];
            if (std::string(part.mesh) == "shrike_gun") gun = &part;
            if (std::string(part.mesh) == "shrike_plate_right") plates[0] = &part;
            if (std::string(part.mesh) == "shrike_plate_left") plates[1] = &part;
        }
        for (const MountPart* plate : plates)
            for (const glm::vec3& q : points["shrike_gun"]) {
                const glm::vec3 p = glm::vec3(glm::inverse(plate->at) * gun->at * glm::vec4(q, 1));
                const auto& [low, high] = boxes[plate->mesh];
                const float in = std::min({p.x - low.x, high.x - p.x, p.z - low.z, high.z - p.z, p.y - low.y, high.y - p.y});
                if (in > 0 && glm::distance(glm::vec2(p.z, p.y), glm::vec2(1.90f, -0.66f)) > 0.41f) through = std::max(through, in);
            }
    }
    expect(through < 0.012f, "the bow shuts around the barrel");
}

// The parts of our fighter's weapons as they are in its file, in every position and with every aim: nothing goes through a lid or through the hull. Philipp saw it in a film (2026-12-29): "When the gun
// pivots it clips through the opened hatch".
void nothing_clips(const std::filesystem::path& file)
{
    constexpr ShipKind kind = ShipKind::Fighter;
    ModelData ship;
    expect(model_load(file, ship), "the fighter opens");
    ModelData arms;                                   // and what the workshop puts into its hatches
    expect(model_load(VKPLAY_SOURCE_ASSETS "/models/space/arms.gltf", arms), "the weapons open");
    // Points all over each part, in its own frame, no farther apart than 6 cm.
    std::map<std::string, std::vector<glm::vec3>> points;
    std::vector<std::array<glm::vec3, 3>> hull;
    for (const ModelData* const from : {&ship, &arms}) for (const NodeData& n : from->nodes) {
        std::set<std::tuple<int, int, int>> have;
        const MeshRange& mesh = from->meshes[n.mesh];
        for (uint32_t k = 0; k < mesh.primitive_count; ++k) {
            const Primitive& p = from->primitives[mesh.first_primitive + k];
            for (uint32_t i = 0; i + 2 < p.index_count; i += 3) {
                std::array<glm::vec3, 3> t;
                for (uint32_t c = 0; c < 3; ++c) t[c] = from->vertices[p.first_vertex + from->indices[p.first_index + i + c]].position;
                if (n.name == "fighter") { hull.push_back(t); continue; }
                const float longest = std::max({glm::distance(t[0], t[1]), glm::distance(t[1], t[2]), glm::distance(t[2], t[0])});
                const int many = std::max(1, static_cast<int>(std::ceil(longest / 0.06f)));
                for (int a = 0; a <= many; ++a)
                    for (int b = 0; a + b <= many; ++b) {
                        const glm::vec3 q = t[0] + (static_cast<float>(a) * (t[1] - t[0]) + static_cast<float>(b) * (t[2] - t[0])) / static_cast<float>(many);
                        if (have.insert({static_cast<int>(std::floor(q.x / 0.02f)), static_cast<int>(std::floor(q.y / 0.02f)), static_cast<int>(std::floor(q.z / 0.02f))}).second) points[n.name].push_back(q);
                    }
            }
        }
    }
    // How far down and how far up the hull reaches at each place. A bay is open, so there one sees its end.
    constexpr float kCell = 0.025f;
    constexpr float left = 4, front = 9;
    constexpr int kWide = 320, kLong = 520;           // x from -4 to 4, z from -9 to 4; so only the inner half of a pod
    std::vector<float> low(static_cast<size_t>(kWide * kLong), 1e9f), high(static_cast<size_t>(kWide * kLong), -1e9f);
    for (const auto& t : hull) {
        const glm::vec3 a = glm::min(t[0], glm::min(t[1], t[2])), b = glm::max(t[0], glm::max(t[1], t[2]));
        const glm::vec2 u = {t[1].x - t[0].x, t[1].z - t[0].z}, w = {t[2].x - t[0].x, t[2].z - t[0].z};
        const float det = u.x * w.y - u.y * w.x;
        if (std::abs(det) < 1e-9f) continue;
        for (int i = std::max(0, static_cast<int>((a.x + left) / kCell)); i <= std::min(kWide - 1, static_cast<int>((b.x + left) / kCell)); ++i)
            for (int k = std::max(0, static_cast<int>((a.z + front) / kCell)); k <= std::min(kLong - 1, static_cast<int>((b.z + front) / kCell)); ++k) {
                const glm::vec2 q = {(static_cast<float>(i) + 0.5f) * kCell - left - t[0].x, (static_cast<float>(k) + 0.5f) * kCell - front - t[0].z};
                const float s = (q.x * w.y - q.y * w.x) / det, r = (u.x * q.y - u.y * q.x) / det;
                if (s < 0 || r < 0 || s + r > 1) continue;
                const float y = t[0].y + s * (t[1].y - t[0].y) + r * (t[2].y - t[0].y);
                float &l = low[static_cast<size_t>(i * kLong + k)], &h = high[static_cast<size_t>(i * kLong + k)];
                l = std::min(l, y), h = std::max(h, y);
            }
    }
    std::map<std::string, std::pair<glm::vec3, glm::vec3>> boxes;
    for (const auto& [name, all] : points) {
        glm::vec3 a(1e9f), b(-1e9f);
        for (const glm::vec3& c : all) a = glm::min(a, c), b = glm::max(b, c);
        boxes[name] = {a, b};
    }
    struct Worst { float deep = 0, armed = 0; glm::vec2 turns = {}; glm::vec3 at = {}; };
    using Found = std::map<std::string, Worst>;       // the worst of each pair, in metres
    // Each set of weapons on a thread of its own: they only read what stands above.
    const auto with_all = [](uint8_t made) {
        Arms arms;
        for (size_t slot = 0; slot < 3; ++slot) arm_put(arms, slot, made);
        return arms;
    };
    const auto look = [&](uint8_t made) {
    Found into;
    Worst now;
    const auto touches = [&](const std::string& what, float deep, const glm::vec3& at) { if (Worst& w = into[what]; deep > (what.find(" and the hull") != std::string::npos && (what.find("lid") != std::string::npos || what.find("hatch") != std::string::npos) ? 0.05f : 0.03f) && deep > w.deep) w = now, w.deep = deep, w.at = at; };
    for (int step = 0; step <= 40; ++step) {
        const float armed = static_cast<float>(step) / 40;
        for (const glm::vec2 turns : {glm::vec2(0), glm::vec2(1, 0), glm::vec2(-1, 0), glm::vec2(0, 1), glm::vec2(0, -1), glm::vec2(0.7f, 0.7f), glm::vec2(-0.7f, -0.7f)}) {
            if (armed < 0.8f && turns != glm::vec2(0)) continue;
            const float t = std::tan(glm::radians(kAimCone));
            now = {0, armed, turns, {}};
            const Mounts m = mounts_of(kind, 0, armed, glm::normalize(glm::vec3(t * turns, -1)), 0, with_all(made));
            for (int i = 0; i < m.count; ++i) {
                const MountPart& part = m.parts[static_cast<size_t>(i)];
                if (std::string(part.mesh).ends_with("_posts")) continue;                // they go into the hull
                const bool below = part.at[3].y < -0.3f;
                const bool hangs = std::string(part.mesh).starts_with("arm_") && std::abs(part.at[3].x) > 3 && std::string(part.mesh) != "arm_pod_door";       // a pod and its rack: they reach into the wing, but not out of it above
                for (const glm::vec3& own : points.at(part.mesh)) {
                    const glm::vec3 q = glm::vec3(part.at * glm::vec4(own, 1));
                    const int x = static_cast<int>((q.x + left) / kCell), z = static_cast<int>((q.z + front) / kCell);
                    if (hangs && x > 0 && z > 0 && x < kWide && z < kLong) {
                        if (high[static_cast<size_t>(x * kLong + z)] > -1e8f) touches(std::string(part.mesh) + " and the wing above it", 0.031f + q.y - high[static_cast<size_t>(x * kLong + z)], q);
                    } else if (x > 0 && z > 0 && x + 1 < kWide && z + 1 < kLong) {
                        float free = below ? -1e9f : 1e9f;                // of the places around it the one with the most room
                        for (int a = -1; a <= 1; ++a)
                            for (int b = -1; b <= 1; ++b) {
                                const auto at = static_cast<size_t>((x + a) * kLong + z + b);
                                free = below ? std::max(free, low[at]) : std::min(free, high[at]);
                            }
                        if (std::abs(free) < 1e8f) touches(std::string(part.mesh) + " and the hull", below ? q.y - free : free - q.y, q);
                    }
                    for (int k = 0; k < m.count; ++k) {
                        const MountPart& lid = m.parts[static_cast<size_t>(k)];
                        const std::string name = lid.mesh;
                        if (k == i || (name.find("lid") == std::string::npos && name.find("hatch") == std::string::npos && name.find("door") == std::string::npos)) continue;
                        if (std::string(part.mesh).find("lid") != std::string::npos || std::string(part.mesh).find("hatch") != std::string::npos || std::string(part.mesh).find("door") != std::string::npos || std::string(part.mesh) == "arm_pod") continue;
                        const auto& [a, b] = boxes.at(name);
                        const glm::vec3 c = glm::vec3(glm::inverse(lid.at) * glm::vec4(q, 1)), in = glm::min(c - a, b - c);
                        touches(std::string(part.mesh) + " and " + name, std::min({in.x, in.y, in.z}), q);
                    }
                }
            }
        }
    }
    std::erase_if(into, [](const auto& w) { return w.second.deep <= 0; });
    return into;
    };
    std::vector<std::future<Found>> looks;
    for (uint8_t made = 0; made < kArmsOfEach; ++made) looks.push_back(std::async(std::launch::async, look, made));
    Found into;
    for (std::future<Found>& f : looks) for (const auto& [what, w] : f.get()) if (Worst& worst = into[what]; w.deep > worst.deep) worst = w;
    for (const auto& [what, w] : into)
        std::printf("  %s: %.0f cm, %.2f out, aim %.1f %.1f, at %.2f %.2f %.2f\n", what.c_str(), 100.0 * static_cast<double>(w.deep), static_cast<double>(w.armed), static_cast<double>(w.turns.x), static_cast<double>(w.turns.y), static_cast<double>(w.at.x), static_cast<double>(w.at.y), static_cast<double>(w.at.z));
    expect(into.empty(), "nothing of a weapon goes through a lid or the hull");
    expect(points.size() == 12u + 11, "all parts are there");
}

// Ships from above, out of their measured shapes: closed lines, as wide and as long as the ship, wings included, and every part lies inside.
void outlines()
{
    Hulls hulls;
    expect(hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", hulls).empty(), "shapes and parts");
    for (size_t k = 0; k < kShipKinds; ++k) expect(stands_upright(hulls.parts[k]) == (k == static_cast<size_t>(ShipKind::Lancer)), "one of them stands upright");
    for (const auto& [kind, wide, high] : {std::tuple{ShipKind::Fighter, 14.3f, 18.1f}, {ShipKind::Light, 13.7f, 18.0f}, {ShipKind::Heavy, 22.2f, 34.8f}, {ShipKind::Lancer, 7.3f, 18.6f}}) {
        const auto k = static_cast<size_t>(kind);
        const ShipOutline o = outline_of(*hulls.of[k], stands_upright(hulls.parts[k]));
        expect(std::abs(o.high.x - o.low.x - wide) < 1.3f && std::abs(o.high.y - o.low.y - high) < 1.6f, "as large as the ship");
        std::map<std::pair<int, int>, int> ends;
        for (const glm::vec4& l : o.lines) for (const glm::vec2 p : {glm::vec2(l.x, l.y), glm::vec2(l.z, l.w)}) ++ends[{static_cast<int>(std::lround(p.x * 500)), static_cast<int>(std::lround(p.y * 500))}];
        int loose = 0;
        for (const auto& [at, many] : ends) loose += many % 2;
        expect(loose <= 4, "the lines close");             // rounding may tear one apart
        // From inside, a line to the left crosses the outline an odd number of times.
        for (size_t i = 0; i < hulls.parts[k].size(); ++i) {
            const glm::vec2 p = o.seen(hulls.parts[k][i].place);
            int crossed = 0;
            for (const glm::vec4& l : o.lines) if ((l.y < p.y) != (l.w < p.y) && l.x + (p.y - l.y) / (l.w - l.y) * (l.z - l.x) < p.x) ++crossed;
            expect(crossed % 2 == 1, part_name(hulls.parts[k], i).c_str());
        }
    }
    const ShipParts& f = hulls.parts[0];
    expect(part_name(f, 0) == "left engine" && part_name(f, 1) == "right engine" && part_name(f, 4) == "gun" && part_name(hulls.parts[1], 2) == "middle engine", "names");
    const ShipParts& upright = hulls.parts[static_cast<size_t>(ShipKind::Lancer)];
    expect(part_name(upright, 0) == "upper engine" && part_name(upright, 1) == "lower engine", "above each other");
}

void following()
{
    ChaseCamera c;
    const glm::dvec3 ship = {1e9, 5, -3};
    chase_begin(c, ship, {1, 0, 0, 0}, false);
    expect(glm::distance(c.place, ship + glm::dvec3(0, 8.5, 34)) < 1e-3, "behind and above");
    const glm::dquat turned = glm::angleAxis(1.0, glm::dvec3(0, 1, 0));
    chase_step(c, ship, turned, false, false, 0.05f);
    const double after_a_moment = glm::angle(glm::inverse(c.facing) * turned);
    expect(after_a_moment > 0.4 && after_a_moment < 0.95, "it turns after the ship, late");
    for (int i = 0; i < 100; ++i) chase_step(c, ship, turned, false, false, 0.02f);
    expect(glm::angle(glm::inverse(c.facing) * turned) < 1e-3, "and gets there");
    // Alike at any number of pictures a second.
    ChaseCamera slow = c, fast = c;
    for (int i = 0; i < 6; ++i) chase_step(slow, ship, {1, 0, 0, 0}, true, false, 1 / 30.0f);
    for (int i = 0; i < 36; ++i) chase_step(fast, ship, {1, 0, 0, 0}, true, false, 1 / 180.0f);
    expect(glm::angle(glm::inverse(slow.facing) * fast.facing) < 1e-5 && std::abs(slow.fov_y - fast.fov_y) < 1e-3f && slow.fov_y > 62, "whatever the frame rate");
}

// Looking around: the ship's own camera stays as it is, the other one turns, and lets go it comes back.
void looking()
{
    const glm::dvec3 ship = {4000, 5, -3};
    const glm::dquat facing = glm::angleAxis(0.7, glm::normalize(glm::dvec3(0.2, 1, 0.1)));
    for (const bool inside : {true, false}) {
        ChaseCamera c;
        chase_begin(c, ship, facing, inside);
        LookAround look;
        const ChaseCamera ahead = looked_around(c, look, ship, inside);
        expect(ahead.place == c.place && ahead.facing == c.facing, "without a look nothing changes");
        Controls held;
        held.buttons[2] = true, held.looked = {-0.2f, 0.05f};
        for (int i = 0; i < 4; ++i) look_step(look, held, inside, 0.02f);
        const ChaseCamera seen = looked_around(c, look, ship, inside);
        const glm::dvec3 way = glm::inverse(facing) * (seen.facing * glm::dvec3(0, 0, -1));
        expect(way.x < -0.8 && way.y > 0.2, "to the left and up");
        const double moved = glm::distance(seen.place, c.place);
        if (inside) expect(moved > 0.05 && moved < 0.25, "the eyes go along with the head, and stay in the cockpit");
        else expect(std::abs(glm::distance(seen.place, ship) - glm::distance(c.place, ship)) < 1e-6 && glm::dot(glm::normalize(ship - seen.place), seen.facing * glm::dvec3(0, 0, -1)) > 0.9, "around the ship, which stays in the picture");
        held.looked = {-30, 30};
        look_step(look, held, inside, 0.02f);
        const ChaseCamera far = looked_around(c, look, ship, inside);
        expect(std::isfinite(far.place.x) && look.turned.y < 1.5, "no farther than over the top");
        double before = glm::length(look.turned);
        for (int i = 0; i < 100; ++i) {
            look_step(look, Controls{}, inside, 0.02f);
            expect(glm::length(look.turned) <= before, "back without swinging past it"), before = glm::length(look.turned);
        }
        expect(look.turned == glm::dvec2(0), "to the front");
    }
    // The head is heavy: pushed into the seat it goes back a little, and never far.
    ChaseCamera c;
    chase_begin(c, ship, facing, true);
    const glm::dvec3 rests = glm::inverse(facing) * (c.place - ship);
    expect(glm::distance(rests, kEyes) < 1e-6, "where the pilot's eyes are");
    c.felt = {0, 0, -60};
    for (int i = 0; i < 60; ++i) chase_step(c, ship, facing, false, true, 0.016f);
    const glm::dvec3 pushed = glm::inverse(facing) * (c.place - ship) - rests;
    expect(pushed.z > 0.02 && glm::length(pushed) < 0.09, "back into the seat");
}

// The triangles of a file's node, and the first of them that a ray meets.
struct Corner { glm::vec3 a, b, c; std::string stuff; };
std::vector<Corner> corners_of(const ModelData& model, const std::string& name)
{
    std::vector<Corner> all;
    for (const NodeData& node : model.nodes) {
        if (node.name != name) continue;
        const MeshRange& mesh = model.meshes[node.mesh];
        for (uint32_t k = 0; k < mesh.primitive_count; ++k) {
            const Primitive& p = model.primitives[mesh.first_primitive + k];
            const auto at = [&](uint32_t c) { return model.vertices[p.first_vertex + model.indices[p.first_index + c]].position; };
            for (uint32_t c = 0; c + 2 < p.index_count; c += 3) all.push_back({at(c), at(c + 1), at(c + 2), model.materials[p.material].name});
        }
    }
    return all;
}
std::pair<float, std::string> first_met(const std::vector<Corner>& all, glm::vec3 from, glm::vec3 way)       // how far, and what
{
    std::pair<float, std::string> out = {1e9f, ""};
    for (const Corner& t : all) {
        const glm::vec3 u = t.b - t.a, v = t.c - t.a, h = glm::cross(way, v), s = from - t.a, q = glm::cross(s, u);
        const float det = glm::dot(u, h);
        if (std::abs(det) < 1e-12f) continue;
        const float x = glm::dot(s, h) / det, y = glm::dot(way, q) / det, far = glm::dot(v, q) / det;
        if (x >= 0 && y >= 0 && x + y <= 1 && far > 1e-3f && far < out.first) out = {far, t.stuff};
    }
    return out;
}

// The model and the program say the same about where the screens are: on each there is dark glass, right under what is drawn there, and nothing of the cockpit stands between it and the eyes.
// book-begin: cockpit-test
void cockpit(ShipKind kind)
{
    const Seat& seat = seat_of(kind);
    const std::string whose = std::string(seat.room) + ": ";
    ModelData model;
    expect(model_load(std::string(VKPLAY_SOURCE_ASSETS "/models/space/") + seat.room + ".gltf", model), (whose + "opens").c_str());
    const std::vector<Corner> all = corners_of(model, seat.room);
    expect(all.size() > 40000, (whose + "with all its switches").c_str());
    const glm::vec3 eyes = glm::vec3(seat.eyes);
    for (int s = 0; s < static_cast<int>(Screen::kCount); ++s) {
        const Glass g = screen_glass(seat, static_cast<Screen>(s));
        for (const glm::vec2 p : {glm::vec2(0.013f, 0.021f), {-0.96f, -0.94f}, {0.96f, -0.94f}, {0.96f, 0.94f}, {-0.96f, 0.94f}}) {
            const glm::vec3 to = g.at(p) - eyes;
            const auto [far, stuff] = first_met(all, eyes, glm::normalize(to));
            const bool grip = s != 0 && stuff == "cockpit pad";     // the hood may cover a corner
            expect((stuff == "cockpit screen" && std::abs(far - glm::length(to)) < 0.004f) || grip, (whose + "screen " + std::to_string(s) + " at " + std::to_string(p.x) + " " + std::to_string(p.y) + ": " + stuff + ", " + std::to_string(far - glm::length(to)) + " m off").c_str());
        }
    }
    // What lies ahead can be seen: nothing within 17 degrees to the sides, 8 down and 16 up; nor does the ship itself stand there.
    std::vector<Corner> hull;
    ModelData ship;
    if (seat.own) {
        const std::string name = ship_mesh(kind, 0);
        expect(model_load(std::string(VKPLAY_SOURCE_ASSETS "/models/space/") + name + ".gltf", ship), (whose + "its ship opens").c_str());
        hull = corners_of(ship, name);
    }
    for (float x = -0.30f; x <= 0.30f; x += 0.1f) for (float y = -0.14f; y <= 0.29f; y += 0.07f) {
        const glm::vec3 way = glm::normalize(glm::vec3(x, y, -1));
        expect(first_met(all, eyes, way).first > 1e8f && first_met(hull, eyes, way).first > 1e8f, (whose + "a free view at " + std::to_string(x) + " " + std::to_string(y)).c_str());
    }
    if (!seat.own) return;
    // Whoever turns his head sees his own ship through the glass, at both sides; and no weapon that is stowed, for there is a hull around it.
    // Philipp, 2026-12-31: "the retracted weapon hardpoints are visible through the meshes from the cockpit and the rest of the ship isn't really visible."
    for (const float side : {-1.0f, 1.0f}) {
        int looks = 0, sees = 0;
        for (float yaw = 25; yaw <= 135; yaw += 5) for (float pitch = -34; pitch <= 4; pitch += 2) {
            const float a = glm::radians(yaw), e = glm::radians(pitch);
            const glm::vec3 way = {side * std::sin(a) * std::cos(e), std::sin(e), -std::cos(a) * std::cos(e)};
            ++looks, sees += first_met(hull, eyes, way).first < first_met(all, eyes, way).first;
        }
        std::printf("%s%d of %d looks aside meet the ship itself\n", whose.c_str(), sees, looks);
        expect(sees > looks / 10 && sees < looks * 2 / 3, (whose + "his own ship is around him, and does not wall him in").c_str());
    }
    const Mounts stowed = mounts_of(kind, 0, 0, {0, 0, -1});
    int weapons = 0;
    for (int i = 0; i < stowed.count; ++i) {
        const MountPart& part = stowed.parts[static_cast<size_t>(i)];
        const glm::vec3 at = glm::vec3(part.at[3]), way = at - eyes;
        if (std::string(part.mesh).find("door") != std::string::npos || std::string(part.mesh).find("shutter") != std::string::npos || std::string(part.mesh).find("plate") != std::string::npos) continue;
        ++weapons;
        const float far = std::min(first_met(hull, eyes, glm::normalize(way)).first, first_met(all, eyes, glm::normalize(way)).first);
        expect(far < glm::length(way), (whose + part.mesh + " is stowed and still to be seen").c_str());
    }
    expect(weapons >= 4, (whose + "it has weapons").c_str());
}
// book-end: cockpit-test

void what_hands_hold()
{
    const Seat& seat = seat_of(ShipKind::Fighter);
    // The hands' things move, and stay in their place.
    CockpitState state;
    const glm::vec3 rests = glm::vec3(hands(seat, state).stick * glm::vec4(0, 0.2f, 0, 1));
    state.turn = {1, 0, 0};
    const glm::vec3 pulled = glm::vec3(hands(seat, state).stick * glm::vec4(0, 0.2f, 0, 1));
    expect(pulled.z > rests.z + 0.03f && glm::distance(pulled, rests) < 0.08f, "nose up: the stick comes to the pilot");
    state.throttle = 0;
    const float back = (hands(seat, state).throttle * glm::vec4(0, 0.13f, 0, 1)).z;
    state.throttle = 1;
    expect((hands(seat, state).throttle * glm::vec4(0, 0.13f, 0, 1)).z < back - 0.08f, "full speed: the throttle goes ahead");
    expect(cockpit_lamps(seat, state).size() == 4, "screens and a lamp");
    // Philipp's cockpit was red for days, since "he can still breathe" was read as "his air runs out".
    expect(alarm_of(1, kAir, kAir) == 0 && alarm_of(1, kAir - 1, kAir) == 1 && alarm_of(0.5f, kAir, kAir) == 0.5f && alarm_of(0.2f, kAir, kAir) == 1, "no alarm while all is well");
    state.power = 0;
    expect(cockpit_lamps(seat, state).empty(), "without power it is dark");
    state.alarm = 1, state.clock = 0.23;
    const std::vector<FreeLamp> red = cockpit_lamps(seat, state);
    expect(red.size() == 1 && red[0].light.r > 5 * red[0].light.g && red[0].light.r > 0.5f, "and red when things stand badly");
    for (const FreeLamp& l : red) expect(free_lamp_problem(l).empty(), free_lamp_problem(l).c_str());
    for (const ShipKind kind : {ShipKind::Shrike, ShipKind::Gyrfalcon, ShipKind::Buzzard, ShipKind::Harrier}) for (const FreeLamp& l : cockpit_lamps(seat_of(kind), {.alarm = 1})) expect(free_lamp_problem(l).empty(), free_lamp_problem(l).c_str());
}

// One's own lasers from the pilot's seat, wherever he aims and however near it is: what he sees of a beam begins at the edge of the picture, or at its barrel, and never in the middle of nothing.
// Philipp had to say it twice, since at first this was only tried straight ahead.
void lasers_from_the_seat(ShipKind kind)
{
    const Seat& seat = seat_of(kind);
    const glm::vec3 eyes = glm::vec3(seat.eyes);
    int aims = 0, bent = 0, cut = 0;
    for (float yaw = -kAimCone; yaw <= kAimCone; yaw += 2) for (float pitch = -kAimCone; pitch <= kAimCone; pitch += 2) for (const float far : {25.0f, 150.0f, 1500.0f}) {
        const glm::vec3 aim = within_cone({std::tan(glm::radians(yaw)), std::tan(glm::radians(pitch)), -1}, kAimCone), end = far * aim;
        const Mounts mounts = mounts_of(kind, 0, 1, aim);
        for (const glm::vec3& barrel : mounts.lasers) {
            const glm::vec3 turns = beam_turns_at(seat, barrel, end);
            bent += std::abs(std::abs(turns.x - eyes.x) - 1.6f) < 1e-5f, ++aims;
            for (const float look : {0.0f, 0.5f, -0.5f, 1.2f, -1.2f}) {
                const glm::mat3 back = glm::transpose(glm::mat3_cast(glm::angleAxis(look, glm::vec3(0, 1, 0))));
                const auto in_picture = [&](glm::vec3 p) { const glm::vec3 q = back * p; return q.z < -0.15f && std::abs(q.x / q.z) < 1.24f && std::abs(q.y / q.z) < 0.70f; };        // 70 degrees high, 16 to 9
                const LineSeen straight = line_before_eye(barrel - eyes, end - eyes, glm::transpose(back) * glm::vec3(0, 0, -1));
                cut += glm::distance(straight.from, barrel - eyes) > 1e-3f && in_picture(straight.from);
                for (const auto& [from, to] : {std::pair{barrel, turns}, {turns, end}}) {
                    const glm::vec3 ahead = glm::transpose(back) * glm::vec3(0, 0, -1), a = from - eyes, b = to - eyes, way = b - a;
                    const float t = glm::clamp(-glm::dot(a, way) / glm::dot(way, way), 0.0f, 1.0f);
                    expect(glm::length(a + t * way) > 1.0f, "a beam through the pilot");
                    const LineSeen seen = line_before_eye(a, b, ahead);
                    const bool whole = glm::distance(seen.from, a) < 1e-3f;
                    expect(whole || !in_picture(seen.from), ("a beam out of thin air: aim " + std::to_string(yaw) + " " + std::to_string(pitch) + ", look " + std::to_string(look)).c_str());
                }
            }
        }
    }
    std::printf("lasers from the seat (%s): %d aims, %d of them pass at the side; in a straight line %d looks would see one begin in the open\n", seat.room, aims, bent, cut);
    if (kind == ShipKind::Fighter) expect(aims > 3000 && bent < aims / 2 && cut > 100, "most go straight, and this would notice if they all did");
}

void station()
{
    // Whatever belongs to the station is seen in the place where the rules feel it, however it has turned.
    const Station plain = station_at({}, {0, 0, 1});
    Station there = station_at({2000, 350, 4300}, kStationLooks);
    there.turned = station_turned(700);
    const glm::dvec3 origin = {1500, 300, 4000};
    const glm::mat4 shown = station_matrix(there, origin, there.turned);
    uint64_t chance = 5;
    double worst = 0, unturned = 0;
    for (int i = 0; i < 2000; ++i) {
        const glm::dvec3 own = chance_ball(chance) * 650.0;
        const glm::dvec3 at = origin + glm::dvec3(shown * glm::vec4(glm::vec3(own), 1));
        worst = std::max(worst, std::abs(station_distance(there, at) - station_distance(plain, own)));
        Station still = there;
        still.turned = {1, 0};
        unturned = std::max(unturned, std::abs(station_distance(still, at) - station_distance(plain, own)));
    }
    expect(worst < 1e-2, "seen where it is felt");
    expect(unturned > 5, "and that notices if one of them does not turn");

    // A ship in front of a wall: the camera stays before it, and goes back to its place later.
    RockGrid walls;
    walls.station = plain;
    ChaseCamera c;
    const glm::dvec3 ship = {0, 0, 146};                     // in the hall, its floor ten metres behind it
    const glm::dquat out_of_it = glm::angleAxis(glm::pi<double>(), glm::dvec3(0, 1, 0));
    chase_begin(c, ship, out_of_it, false);
    chase_step(c, ship, out_of_it, false, false, 0.02f, &walls);
    expect(station_distance(plain, c.place) > 1, "no camera in a wall");
    expect(glm::distance(c.place, ship) < 15, "it comes closer");
    const glm::dvec3 free = ship + glm::dvec3(0, 0, 300);
    chase_step(c, free, out_of_it, false, false, 0.02f, &walls);
    expect(glm::distance(c.place, free) < 20, "it does not jump back");
    for (int i = 0; i < 300; ++i) chase_step(c, free, out_of_it, false, false, 0.02f, &walls);
    expect(glm::distance(c.place, free) > 34, "but gets there");
}

void mine()
{
    System system;
    expect(system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", system).empty() && system.places[1].shape, "the mine's shape");
    if (!system.places[1].shape) return;
    const Station plain = station_at({}, {0, 0, 1}, system.places[1].shape);
    // The numbers in mine_shown.h meet what the file has: gas burns on top of its stacks, lamps sit on the thing.
    for (const glm::vec3& p : kGasBurns) expect(std::abs(station_distance(plain, p)) < 6, "a stack");
    for (const glm::vec3& p : kMineBlinks) expect(std::abs(station_distance(plain, p)) < 8, "a red lamp");
    expect(std::abs(station_distance(plain, glm::vec3(0, 0, kPitFloor))) < 25 && station_distance(plain, glm::vec3(0, 0, kPitFloor - 40)) < -10, "the ground of the pit");
    // Barges are 42 metres long and 17 wide. None touches the mine or another one, none jumps, and all fly forwards but for the time in which they turn round.
    const auto lowest = [](const glm::mat4& m) { return glm::vec3(m[3]); };
    float closest = 1e9f, together = 1e9f, fastest = 0;
    for (int i = 0; i < kHaulers; ++i)
        for (int k = 0; k < 3000; ++k) {
            const float part = static_cast<float>(k) / 3000;
            const glm::mat4 now = hauler_at(i, part), next = hauler_at(i, part + 1.0f / 3000);
            for (const glm::vec3 corner : {glm::vec3(8.4f, 3, 21), {-8.4f, 3, 21}, {8.4f, -3, -20}, {-8.4f, -3, -20}, {0, 0, 0}}) closest = std::min(closest, static_cast<float>(station_distance(plain, now * glm::vec4(corner, 1))));
            const glm::vec3 way = lowest(next) - lowest(now);
            fastest = std::max(fastest, glm::length(way) / (150.0f / 3000));
            if ((part < 0.40f || part > 0.60f) && glm::length(way) > 1e-3f) expect(glm::dot(glm::normalize(way), -glm::normalize(glm::vec3(now[2]))) > 0.97f, "a barge flies sideways");
            for (int other = i + 1; other < kHaulers; ++other)
                together = std::min(together, glm::distance(lowest(now), lowest(hauler_at(other, glm::fract(part + static_cast<float>(other - i) / kHaulers)))));
        }
    std::printf("barges: %.1f m from the mine, %.0f m from each other, at most %.0f m/s\n", static_cast<double>(closest), static_cast<double>(together), static_cast<double>(fastest));
    expect(closest > 4 && together > 60 && fastest < 250, "the barges' ways");

    // The ships that cut: always a wall before their light and nothing else, room around them, and no barge comes through.
    float room = 1e9f, apart = 1e9f, least = 1e9f, most = 0;
    for (int i = 0; i < kMineTeams; ++i)
        for (int k = 0; k < 4000; ++k) {
            const double seconds = 0.5 * k;
            const MineTeam t = mine_team(i, seconds);
            const glm::vec3 to = glm::normalize(t.aims - t.lamp);
            const auto away = static_cast<float>(ray_to_station(plain, t.lamp, to, 250, 0));
            least = std::min(least, away), most = std::max(most, away);
            room = std::min({room, static_cast<float>(station_distance(plain, t.miner[3])) - 13, static_cast<float>(station_distance(plain, t.catcher[3])) - 16});
            for (int h = 0; h < kHaulers; ++h) {
                const glm::vec3 barge = lowest(hauler_at(h, static_cast<float>(glm::fract(seconds / 150 + static_cast<double>(h) / kHaulers))));
                apart = std::min({apart, glm::distance(barge, lowest(t.miner)), glm::distance(barge, lowest(t.catcher))});
            }
        }
    std::printf("teams: %.1f m of room around them, light goes %.0f to %.0f m, barges pass %.0f m away\n", static_cast<double>(room), static_cast<double>(least), static_cast<double>(most), static_cast<double>(apart));
    expect(room > 3 && least > 20 && most < 200 && apart > 36, "the ships that cut");
}

void yard()
{
    System system;
    expect(system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", system).empty() && system.places[2].shape && system.places[2].file == "shipyard", "the shipyard's shape");
    if (!system.places[2].shape) return;
    const Station plain = station_at({}, {0, 0, 1}, system.places[2].shape);
    const auto away = [&](const glm::vec3& p) { return static_cast<float>(station_distance(plain, p)); };
    for (const glm::vec3& p : kYardHands) expect(std::abs(away(p)) < 7, "the hand of a robot is at the hull");
    for (int i = 0; i < 7; ++i)
        for (const size_t k : {size_t{0}, size_t{1}}) expect(std::abs(away(kYardBlinks[k] + glm::vec3(0, 0, 160 * i))) < 8, "a red lamp at the end of an arch");
    expect(std::abs(away(kYardBlinks[2])) < 14, "the lamp on the mast");
    // The cruiser is solid in front and hollow behind: a ship 34 metres wide flies in through its stern as far as the wall, and no farther.
    for (float z = 620; z > 0; z -= 5) expect(away({0, 0, z}) > 20, "there is no way through the ribs");
    expect(away({0, 40, -230}) < 0 && away({62, 0, -43}) < 3 && away({0, 0, -141}) < 3, "what is done is solid, and closed towards what is not");

    // Tugs are 12 metres wide and 20 long, what they carry is 24 x 15. None touches the yard or another one, none jumps, and each flies the way it looks.
    float room = 1e9f, loaded = 1e9f, together = 1e9f, fastest = 0, bend = 0;
    constexpr int kSteps = 9000;                    // 60 pictures a second for a whole round
    for (int k = 0; k < kSteps; ++k) {
        const float part = static_cast<float>(k) / kSteps;
        const Tug now = tug_at(part), next = tug_at(part + 1.0f / kSteps);
        const auto on_it = [&](const glm::vec3& p) { return glm::vec3(now.at * glm::vec4(p, 1)); };
        for (const glm::vec3 corner : {glm::vec3(5.8f, 0, 10), {-5.8f, 0, 10}, {0, 4, 0}, {5, 3.6f, -8}, {-5, -3.6f, -8}}) room = std::min(room, away(on_it(corner)));
        if (now.carries > 0.5f)
            for (const glm::vec3 corner : {glm::vec3(12, 7.5f, -10.5f), {-12, 7.5f, -10.5f}, {12, -7.5f, -10.5f}, {-12, -7.5f, -10.5f}}) loaded = std::min(loaded, away(on_it(corner)));
        const glm::vec3 way = glm::vec3(next.at[3]) - glm::vec3(now.at[3]);
        fastest = std::max(fastest, glm::length(way) / (kTugRound / kSteps));
        expect(glm::dot(glm::normalize(way), -glm::vec3(now.at[2])) > 0.97f, "a tug flies sideways");
        bend = std::max(bend, glm::degrees(std::acos(std::min(1.0f, glm::dot(glm::vec3(now.at[2]), glm::vec3(next.at[2]))))) * 60);
        for (int other = 1; other < kTugs; ++other) together = std::min(together, glm::distance(glm::vec3(now.at[3]), glm::vec3(tug_at(part + static_cast<float>(other) / kTugs).at[3])));
    }
    std::printf("tugs: %.1f m of room, %.1f with a panel, %.0f m from each other, at most %.0f m/s and %.0f degrees a second\n", static_cast<double>(room), static_cast<double>(loaded), static_cast<double>(together), static_cast<double>(fastest), static_cast<double>(bend));
    expect(room > 2 && loaded > 1 && together > 26 && fastest < 80 && bend < 60, "the tugs' ways");
    expect(tug_at(0).carries < 0.05f && tug_at(0.12f).carries == 1 && tug_at(0.6f).carries == 0, "they fetch, and come back with nothing");
}

// The nest: every cave is open from end to end for a ship, lamps hang before walls and not in them, decks are under those who stand there, and stores can be reached.
void nest()
{
    System system;
    expect(system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", system).empty() && system.places[3].shape && system.places[3].raiders, "the nest's shape");
    if (!system.places[3].shape) return;
    const Station plain = station_at({}, {0, 0, 1}, system.places[3].shape);
    const auto away = [&](const glm::dvec3& p) { return static_cast<float>(station_distance(plain, p)); };
    expect(system.places[3].den != nullptr, "and where everything is in it");
    if (!system.places[3].den) return;
    const Den& den = *system.places[3].den;
    for (const glm::dvec3& p : den.lamps) expect(away(p) > -4 && away(p) < 40, "a lamp before the wall, or in a crease of it");
    for (const glm::dvec3& p : den.glows) expect(away(p) > 8, "a cave with crystals");
    for (const Den::Park& p : den.parks) expect(away(p.at) > 0.5f && away(p.at - glm::dvec3(0, 3, 0)) < 4.5f && away(p.at + glm::dvec3(0, 12, 0)) > 7, "a deck, and room above it");
    expect(away(den.stores) < kNestTakes && away(den.stores) > 8, "room before the stores");
    for (const Den::Spot& t : den.turrets) {
        expect(away(t.at) > -1 && away(t.at) < 9, "a turret stands on a wall");
        expect(away(t.at + 14.0 * t.out) > 7, "and looks at something");
    }
    for (const Den::Spot& d : den.dishes) {
        expect(away(d.at) < 5 && away(d.at + 40.0 * d.out) > 8, "a dish stands on the rock");
        expect(ray_to_station(plain, d.at + 24.0 * d.out, d.out, 4000, 2) >= 4000, "and is seen from outside");
    }
    for (const glm::dvec3& c : den.cores) expect(away(c) > 9 && away(c) < 60, "room for a reactor");
    for (const Den::Walk& w : den.goes)
        for (double t = 0; t <= 1; t += 0.05) expect(away(glm::mix(w.from, w.to, t)) > -1.1f, "nobody floats through a wall");
    for (const Den::Walk& w : den.cargo)
        for (double t = 0; t <= 1; t += 0.05) expect(away(glm::mix(w.from, w.to, t)) > 4, "nor does a boat");
    // The sun reaches the hall, and in the bow of the freighter one would see it.
    expect(ray_to_station(plain, den.sun * 160.0, den.sun, 3000, 5) >= 3000, "the shaft is open to the sun");
    // The light goes out with the reactor, in jerks, and stays out.
    Nest n;
    expect(nest_power(n) == 1, "it runs");
    n.dark_for = 2;
    expect(nest_power(n) == 0, "it does not");
}

// A sentence that nobody understands: as long as its words, always the same from the same mouth, another one from another; a question goes up, and whoever is cut off ends in noise.
void voices()
{
    const std::vector<float> a = voice_gibberish("Who turned off the lights?", {.which = 3}), b = voice_gibberish("Who turned off the lights?", {.which = 4}), c = voice_gibberish("Who turned off the lights? The freezer! Think of the freezer!", {.which = 3});
    expect(a == voice_gibberish("Who turned off the lights?", {.which = 3}) && a != b && c.size() > 1.8 * a.size(), "a voice is somebody's");
    for (uint32_t which = 0; which < 40; ++which)
        for (const char* words : {"Hm.", "Did he say where the key is?", "", "Is it hot in here or is it j--", "\xff\xfe?!"}) {
            const std::vector<float> v = voice_gibberish(words, {.which = which * 2654435761u, .cut = which % 2 == 0});
            double sum = 0;
            bool good = v.size() > kVoiceRate / 5 && v.size() < 10 * kVoiceRate;
            for (const float x : v) good &= std::isfinite(x) && std::abs(x) <= 1, sum += static_cast<double>(x) * x;
            expect(good && std::sqrt(sum / static_cast<double>(v.size())) < 0.6, "it can be played");
        }
    const std::vector<float> loud = voice_envelope(a, 30);
    expect(std::abs(static_cast<double>(loud.size()) / 30 - static_cast<double>(a.size()) / kVoiceRate) < 0.1 && std::ranges::max(loud) <= 1.0f && std::ranges::min(loud) < 0.4f, "and drawn");
}

void advice()
{
    // From the start to the goal: whoever does what it says gets there.
    HudFacts f;
    f.under_way = true, f.nose = {0, 0, -1};
    HudFacts::Goal g = {.name = "Pellworm", .what = "mine at Pell", .towards = {-1, 0, 0}, .metres = 6e7, .seconds = 49, .chosen = true};
    const auto says = [&](const char* words) { expect(goal_advice(f, g).find(words) != std::string::npos, words); };
    says("turn towards");
    g.towards = {0, 0, -1}, f.beside = "Kestrel", f.clear_in = 512;
    says("get clear of Kestrel first: 520 m");
    f.clear_in = 0;
    says("hold J");
    g.in_the_way = true;
    says("in the way");
    g.in_the_way = false, f.loads = 0.5f;
    says("loads");
    f.loads = 0, f.fast = true;
    expect(goal_advice(f, g).empty(), "on its way");
    f.cruise = true;
    says("hold J: full drive");
    f.cruise = false;
    g.towards = glm::normalize(glm::vec3(0.2f, 0, -1));
    says("steer towards");
    f.fast = false, g.towards = {0, 0, -1}, g.metres = 4e4;
    says("tap J");
    g.metres = 3000;
    expect(goal_advice(f, g).empty(), "there");
}

void marks()
{
    const glm::vec2 size = {1920, 1080};
    for (const float roll : {0.0f, 180.0f, 90.0f}) {
        const glm::mat4 rolled = glm::rotate(glm::mat4(1), glm::radians(-roll), glm::vec3(0, 0, 1));
        const glm::mat4 vp = camera_projection(60, 16 / 9.0f) * rolled;
        const auto on_screen = [&](glm::vec2 d) {       // what is there in the world, as one sees it after the roll; y down
            const glm::vec4 v = rolled * glm::vec4(d, 0, 0);
            return glm::normalize(glm::vec2(v.x, -v.y));
        };
        const EdgeMark ahead = edge_mark(vp, {0, 0, -100}, size), up = edge_mark(vp, {0, 10, -100}, size);
        expect(ahead.inside && glm::distance(ahead.at, size * 0.5f) < 0.01f, "straight ahead: the middle");
        expect(up.inside && glm::dot(glm::normalize(up.at - size * 0.5f), on_screen({0, 1})) > 0.999f, "a little above: a little above");
        for (const glm::vec3 place : {glm::vec3(100, 0, -5), glm::vec3(100, 0, 60), glm::vec3(3, 0, 60), glm::vec3(0, -50, 20)}) {
            const EdgeMark m = edge_mark(vp, place, size);
            expect(!m.inside && glm::dot(m.towards, on_screen(glm::vec2(place))) > 0.999f, "beside and behind: the way one has to turn");
            const glm::vec2 off = glm::abs(m.at - size * 0.5f), edge = size * 0.5f - 0.06f * size.y;
            expect(off.x < edge.x + 0.1f && off.y < edge.y + 0.1f && (off.x > edge.x - 0.1f || off.y > edge.y - 0.1f), "on the edge");
        }
        const EdgeMark behind = edge_mark(vp, {0, 0, 50}, size);
        expect(!behind.inside && std::isfinite(behind.at.x) && std::isfinite(behind.at.y), "exactly behind: somewhere on the edge");
    }
}

void helping()
{
    Tuning tuning;
    tuning.gun.speed = 900, tuning.gun.left = 2, tuning.laser.range = 1500, tuning.hand.helps_all = 3, tuning.hand.helps_none = 6.5f;
    World world;
    const Ship me = {.id = 1, .side = 0};
    Ship enemy = {.id = 2, .side = 1, .place = {0, 0, -600}, .speed = {120, 0, 0}};
    world.ships = {me, enemy, {.id = 3, .side = 0, .place = {60, 0, -500}}};
    ChaseCamera camera;
    chase_begin(camera, me.place, me.facing, false);
    const auto pointer_at = [&](const glm::dvec3& place, float beside) {       // degrees to the right of it, as the eye sees it
        const glm::dvec3 d = glm::angleAxis(glm::radians(-static_cast<double>(beside)), glm::dvec3(0, 1, 0)) * glm::normalize(place - camera.place);
        return glm::vec2(d.x / -d.z, d.y / -d.z) / std::tan(glm::radians(30.0f));
    };
    const auto misses = [&](glm::vec3 aim, const glm::dvec3& place) { return glm::degrees(std::acos(std::min(glm::dot(glm::dvec3(aim), glm::normalize(place - me.place)), 1.0))); };
    Aimed a = aim_from_pointer(world, me, camera, pointer_at(enemy.place, 2.5f), 2, false, tuning);
    expect(a.at == 2 && misses(a.aim, enemy.place) < 0.05, "close beside an enemy: the laser is on him");
    const glm::dvec3 meets = {80, 0, -600};         // two thirds of a second later
    a = aim_from_pointer(world, me, camera, pointer_at(enemy.place, 1), 2, true, tuning);
    expect(a.at == 2 && misses(a.aim, meets) < 0.6, "the gun aims at where he will be");
    a = aim_from_pointer(world, me, camera, pointer_at(meets, 1), 2, true, tuning);
    expect(a.at == 2 && misses(a.aim, meets) < 0.6, "also if the pointer lies on the mark for that");
    a = aim_from_pointer(world, me, camera, pointer_at(enemy.place, 8), 2, false, tuning);
    expect(a.at == 0 && misses(a.aim, enemy.place) > 5, "far beside him: the pointer alone decides");
    double before = 0;
    for (float beside = 0; beside < 9; beside += 0.25f) {
        const double off = misses(aim_from_pointer(world, me, camera, pointer_at(enemy.place, beside), 2, false, tuning).aim, enemy.place);
        expect(off >= before - 1e-3 && off < before + 1.5, "it lets go little by little");
        before = off;
    }
    world.ships.erase(world.ships.begin() + 1);
    expect(aim_from_pointer(world, me, camera, pointer_at({60, 0, -500}, 0.5f), 0, false, tuning).at == 0, "nobody is drawn onto a friend");
    world.ships.push_back(enemy);
    tuning.hand = {};
    expect(aim_from_pointer(world, me, camera, pointer_at(enemy.place, 0.5f), 2, false, tuning).at == 0, "and it can be switched off");
}

// The largest ship burst without any light, and its lamp's place stayed dark for others (2026-12-28: 0.15 * 70 m is more than a lamp may have).
void explosions()
{
    for (const float length : {2.0f, 18.0f, 35.0f, 100.0f}) expect(free_lamp_problem(explosion_lamp({}, 2 * length)).empty(), "every ship that bursts gives light");      // 2 to 100 m is what tuning.txt may say
    expect(explosion_lamp({}, 36).radius > 5 && explosion_lamp({}, 36).radius < 6, "and a fighter as before");
}

// Where a shield is hit it glows on its own surface: every corner of that net lies on it, neighbours stay neighbours, and it runs around the edge of a wing.
void spots()
{
    Hulls hulls;
    expect(hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", hulls).empty(), "the ships' shapes");
    uint64_t chance = 3;
    int corners = 0, off = 0, far_apart = 0, around = 0;
    for (int i = 0; i < 600; ++i) {
        const HullShape& shape = *hulls.of[static_cast<size_t>(i % 3)];
        const glm::dvec3 from = glm::normalize(chance_ball(chance)) * 60.0, way = chance_ball(chance) * 5.0 - from;
        const double t = way_to_hull(shape, from, way * 2.0, kShieldAbove);
        if (t > 1) continue;
        const glm::vec3 at = from + way * 2.0 * t;
        const EffectPatch spot = shield_spot(shape, at, 5);
        const float step = 5.0f / static_cast<float>(kPatchSide / 2);
        glm::vec3 least(1);
        for (uint32_t k = 0; k < spot.corners.size(); ++k) {
            const EffectPatch::Corner& c = spot.corners[k];
            ++corners, off += std::abs(hull_distance(shape, c.place) - kShieldAbove) > 0.15;
            if (k % kPatchSide) far_apart += glm::distance(c.place, spot.corners[k - 1].place) > 2 * step;
            least = glm::min(least, glm::vec3(glm::dot(c.normal, spot.corners[spot.corners.size() / 2].normal)));
        }
        around += least.x < -0.5f;
    }
    std::printf("%d corners, %.2f %% off the shield, %.2f %% far from their neighbour; %d nets run around an edge\n", corners, 100.0 * off / corners, 100.0 * far_apart / corners, around);
    expect(corners > 50000 && off < corners / 50 && far_apart < corners / 50 && around > 50, "a net lies on the shield");
}

// The pointer on the screen of a station: every page, every row that is shown and every button can be hit, on wide and narrow pictures, and nothing beside them.
void desk_pointer()
{
    for (const glm::vec2 size : {glm::vec2(2560, 1440), glm::vec2(1280, 720), glm::vec2(1024, 768), glm::vec2(3440, 1440)}) {
        HudFacts::Desk d;
        d.on = true, d.home = true, d.cards.resize(5);
        const auto hits = [&] {
            std::set<int> cards, rows, buttons;
            bool back = false;
            for (float y = 0; y < size.y; y += 6) for (float x = 0; x < size.x; x += 6) {
                const DeskAt at = desk_at(d, size, {x, y});
                cards.insert(at.card), rows.insert(at.row), buttons.insert(at.button), back |= at.back;
                expect((at.card >= 0) + (at.row >= 0) + (at.button != 0) + at.back <= 1, "one thing at a time");
            }
            expect(back != d.home, "a way back from everywhere but the cards");
            return std::tuple(cards, rows, buttons);
        };
        using Ints = std::set<int>;
        expect(hits() == std::tuple(Ints{-1, 0, 1, 2, 3, 4}, Ints{-1}, Ints{0}), "five cards, and nothing else");
        d.home = false;
        expect(hits() == std::tuple(Ints{-1}, Ints{-1}, Ints{0}), "an empty list");
        d.rows.resize(3), d.rows[1].more = "Buy", d.rows[2].more = "Buy", d.rows[2].less = "Sell";
        expect(std::get<1>(hits()) == Ints{-1, 0, 1, 2} && std::get<2>(hits()) == Ints{0}, "three rows, and the first has no button");
        d.row = 1;
        expect(std::get<2>(hits()) == Ints{0, 1}, "one button");
        d.row = 2;
        expect(std::get<2>(hits()) == Ints{-1, 0, 1}, "two buttons");
        d.rows.resize(12);
        for (d.row = 0; d.row < 12; ++d.row) {
            const Ints rows = std::get<1>(hits());
            expect(rows.size() == 7 && rows.contains(d.row) && (d.row == 11 || rows.contains(d.row + 1)), "a long list shows the chosen row and the next one");
        }
        expect(desk_at(d, size, {-5, 1e6f}).row == -1 && desk_at({}, size, size * 0.5f).row == -1, "nothing there");
    }
}

// The same in the hall below the pad: every card, part, offer, way to aim and button can be hit, one at a time, on wide and narrow pictures.
void shop_pointer()
{
    using Ints = std::set<int>;
    for (const glm::vec2 size : {glm::vec2(2560, 1440), glm::vec2(1024, 768), glm::vec2(3440, 1440)}) {
        HudFacts::Shop d;
        d.on = d.ready = true, d.bay = kBays;
        Ints cards, bays, offers;
        int back = 0, takes = 0, turns = 0;
        const auto looks = [&] {
            cards.clear(), bays.clear(), offers.clear(), back = takes = turns = 0;
            for (float y = 0; y < size.y; y += 6) for (float x = 0; x < size.x; x += 6) {
                const ShopAt at = shop_at(d, size, {x, y});
                cards.insert(at.card), bays.insert(at.bay), offers.insert(at.offer), back += at.back, takes += at.takes, turns += at.turns;
                expect((at.card >= 0) + (at.bay >= 0) + (at.offer >= 0) + at.back + at.takes + at.turns <= 1, "one thing at a time");
            }
        };
        d.seen.cards.resize(3), looks();
        expect(cards == Ints{-1, 0, 1, 2} && bays == Ints{-1} && offers == Ints{-1} && back > 0, "three rooms and the way back");
        d.seen.cards.clear(), d.seen.places.resize(std::size(kFitted)), d.seen.offers.resize(3), d.seen.aims = true, d.seen.button = "Buy", d.bay = 0;
        for (size_t i = 0; i < std::size(kFitted); ++i) d.seen.places[i].bay = static_cast<int>(kFitted[i]);
        d.seen.places[0].group = d.seen.places[3].group = d.seen.places[8].group = "A", looks();
        expect(bays == Ints{-1, 0, 1, 2, 3, 4, 5, 6, 7, static_cast<int>(Bay::Triggers)} && offers == Ints{-1, 0, 1, 2} && turns > 0 && takes > 0 && back > 0, "all parts, all offers, the other way to aim, the button");
        d.seen.places.clear(), d.seen.offers.resize(9), d.seen.aims = false, d.seen.button.clear(), looks();
        expect(bays == Ints{-1} && offers.size() == 10 && turns == 0 && takes == 0, "nine fights, and no button");
    }
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc == 2) return nothing_clips(argv[1]), g_failures ? 1 : 0;       // test_space <fighter.gltf>: a draft
    steering();
    mounts();
    outlines();
    arrivals();
    lasers_of_a_harrier();
    bow_of_a_lancer();
    a_trigger_opens_first();
    holes_clear(ShipKind::Shrike), holes_clear(ShipKind::Gyrfalcon), holes_clear(ShipKind::Buzzard), holes_clear(ShipKind::Harrier);
    nothing_clips(VKPLAY_SOURCE_ASSETS "/models/space/fighter/fighter.gltf");
    helping();
    following(), looking(), what_hands_hold();
    for (const ShipKind kind : {ShipKind::Fighter, ShipKind::Shrike, ShipKind::Gyrfalcon, ShipKind::Buzzard, ShipKind::Harrier}) lasers_from_the_seat(kind);
    for (const ShipKind kind : {ShipKind::Sparrow, ShipKind::Shrike, ShipKind::Gyrfalcon, ShipKind::Buzzard, ShipKind::Harrier}) cockpit(kind);
    station();
    mine();
    yard();
    nest();
    voices();
    marks();
    advice();
    explosions();
    spots();
    desk_pointer(), shop_pointer();
    if (g_failures == 0) std::printf("hands, eyes and marks agree\n");
    return g_failures ? 1 : 0;
}
