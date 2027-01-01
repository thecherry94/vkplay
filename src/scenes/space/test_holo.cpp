// Holograms without a card: of everything that the game knows there is a picture, drawn beforehand, and it is whole; and of a ship only what belongs to it is drawn.
#include "base/image_io.h"
#include "base/model_data.h"
#include "base/platform.h"
#include "game/life/purse.h"
#include "game/sim/hull.h"
#include "game/sim/system.h"
#include "scenes/space/fight_shown.h"
#include "scenes/space/holo_shown.h"
#include "scenes/space/holo_squares.h"

#include <algorithm>
#include <cstdio>
#include <format>
#include <initializer_list>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace {

int g_failures = 0;
void expect(bool ok, const std::string& what)
{
    if (ok) return;
    std::printf("FAIL %s\n", what.c_str());
    ++g_failures;
}

void names_and_places()
{
    HoloSquares s;
    expect(holo_squares_read("# words\nsize 32\nship Sparrow 0 0\nweapon rail_gun 2 1   # the last one\n", 96, 64, s).empty() && s.size == 32 && s.all.size() == 2, "a good file is read");
    const HoloSquare* const gun = s.find(HoloThing::Weapon, "Rail gun");
    expect(gun && gun->column == 2 && gun->row == 1, "found as the game writes it");
    expect(s.find(HoloThing::Ship, "SPARROW") && !s.find(HoloThing::Ware, "sparrow") && !s.find(HoloThing::Weapon, "rail"), "and nothing else is");
    for (const char* bad : {"", "size 32", "ship a 0 0", "size 32\nship a 3 0", "size 32\nship a 0 2", "size 32\nship a -1 0", "size 32\nship a 0.5 0", "size 32\nship a 0", "size 32\nship a 0 0 0", "size 32\nboat a 0 0", "size 32\nship a 0 0\nship A 1 0",
                            "size 33\nship a 0 0", "size 31\nship a 0 0", "size 0\nship a 0 0", "size nan\nship a 0 0", "size 64\nship a 0 0", "size 32\nsize 32\nship a 0 0", "size 32\nship a 9999999999 0"}) {
        HoloSquares out = s;
        expect(!holo_squares_read(bad, 96, 64, out).empty() && out.all.size() == 2, std::string("refused, and nothing is changed: ") + bad);
    }
}

void half_keeps_lines()
{
    std::vector<uint8_t> flat(64 * 64, 77), line(64 * 64, 0);
    for (size_t y = 0; y < 64; ++y) line[y * 64 + 21] = 240;
    const std::vector<uint8_t> a = holo_half(flat, 64, 64), b = holo_half(line, 64, 64);
    expect(a.size() == 32 * 32 && std::ranges::all_of(a, [](uint8_t v) { return v == 77; }), "a face is as bright at half the size");
    expect(b[5 * 32 + 10] >= 150 && b[5 * 32 + 9] == 0 && b[5 * 32 + 11] == 0, "a line stays a line there: the mean alone would leave 120 of 240");
}

// Of everything that the game has, one picture, which shows something, is not cut off, and is no other one's.
void everything_is_there()
{
    const std::filesystem::path folder = VKPLAY_SOURCE_ASSETS "/ui";
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> rgba, text;
    System system;
    HoloSquares squares;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", system); !problem.empty()) return expect(false, problem);
    if (!read_image(folder / "holo.png", width, height, rgba) || !read_file(folder / "holo.txt", text)) return expect(false, "the pictures can be read");
    const std::string problem = holo_squares_read({reinterpret_cast<const char*>(text.data()), text.size()}, width, height, squares);
    expect(problem.empty(), "holo.txt: " + problem);
    const auto wanted = holo_wanted(system);
    for (const auto thing : {HoloThing::Ship, HoloThing::Weapon, HoloThing::Ware, HoloThing::Place}) expect(std::ranges::count(wanted, thing, &std::pair<HoloThing, std::string>::first) >= 6, "the game names some of each");
    std::set<std::vector<uint8_t>> seen;
    for (const auto& [thing, name] : wanted) {
        const HoloSquare* const s = squares.find(thing, name);
        expect(s, "no picture of '" + name + "': tools/space/holo_pictures.py");
        if (!s) continue;
        std::vector<uint8_t> light;
        int lit = 0, bright = 0, rim = 0;
        for (uint32_t y = 0; y < squares.size; ++y)
            for (uint32_t x = 0; x < squares.size; ++x) {
                const uint8_t v = rgba[4 * (size_t{s->row * squares.size + y} * width + s->column * squares.size + x)];
                light.push_back(v), lit += v > 0, bright += v > 130;
                rim += v > 0 && (std::min(x, y) < 3 || std::max(x, y) + 3 >= squares.size);
            }
        const double all = static_cast<double>(light.size());
        expect(lit > 0.05 * all && lit < 0.75 * all && bright > 0.008 * all && bright < 0.35 * all, std::format("'{}' is a thing of lines: {:.1f} % of its square, {:.1f} % bright", name, 100 * lit / all, 100 * bright / all));
        expect(rim == 0, "'" + name + "' is not cut off");
        expect(seen.insert(std::move(light)).second, "'" + name + "' has a picture of its own");
    }
}

void what_belongs_to_a_ship()
{
    std::set<std::string> loaded;
    for (const ThingsScript::Run& run : fight_runs()) loaded.insert(run.meshes.begin(), run.meshes.end());
    for (size_t k = 0; k < kShipKinds; ++k) {
        const auto kind = static_cast<ShipKind>(k);
        const std::vector<HoloPart> parts = holo_parts(kind);
        const std::string who = parts.empty() ? "nothing" : parts.front().mesh;
        expect(!parts.empty(), "every kind has a hull");
        for (const HoloPart& p : parts) {
            const bool glass = p.mesh.ends_with("_glass"), wreck = p.mesh.starts_with("wreck_");
            expect(glass || giant(kind) || loaded.contains(p.mesh), who + ": there is a mesh '" + p.mesh + "'");
            const auto with = [&](std::string_view word) { return p.mesh.find(word) != std::string::npos; };
            const bool weapon = !with("_door") && std::ranges::any_of(std::initializer_list<const char*>{"_gun", "_laser", "_lance", "barrel", "jack", "cradle", "sled", "_arms", "arm_seekers", "arm_swarm", "arm_torpedo", "arm_pulse", "arm_beam", "arm_scatter", "arm_rail"}, with);
            expect(!weapon && !wreck, who + ": '" + p.mesh + "' does not belong to it");
        }
        const auto has = [&](const char* mesh) { return std::ranges::count(parts, mesh, &HoloPart::mesh); };
        if (kind == ShipKind::Harrier) expect(has("harrier_glass") == 1 && has("harrier_turner") == 2 && has("harrier_gun_door_left") == 1, "a Harrier with its glass, both drums, and its doors");
        if (kind == ShipKind::Sparrow) expect(has("sparrow_lid_left_outer") == 1 && has("sparrow_hatch_right") == 1, "a Sparrow with its lids");
        if (kind == ShipKind::Bulwark) expect(has("bulwark_glass") == 1 && has("bulwark_gun_door_left") == 2, "a Bulwark with its glass and its doors");
        if (is_gnat(kind)) expect(has("gnat_glass") == 1 && parts.size() == 6, "a Gnat with its glass and four doors, whoever flies it");
    }
}

// Whichever way a ship turns, all of it is in its square, and it is not smaller there than it has to be.
void ships_fill_their_squares()
{
    Hulls hulls;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", hulls); !problem.empty()) return expect(false, problem);
    struct Known { glm::vec3 low = glm::vec3(1e9f), high = glm::vec3(-1e9f); std::vector<glm::vec3> corners; };
    std::map<std::string, Known> meshes;
    for (const char* file : {"fighter/fighter", "kin", "skua/skua", "marabou/marabou", "harrier", "shrike", "gyrfalcon", "buzzard", "lancer", "bulwark", "gnat", "corvettes", "arms", "craft"}) {
        ModelData model;
        expect(model_load(std::string(VKPLAY_SOURCE_ASSETS "/models/space/") + file + ".gltf", model), std::string(file) + " opens");
        for (const NodeData& n : model.nodes) {
            if (n.name.starts_with("wreck_")) continue;
            Known& known = meshes[n.name];
            const MeshRange& mesh = model.meshes[n.mesh];
            for (uint32_t k = 0; k < mesh.primitive_count; ++k) {
                const Primitive& part = model.primitives[mesh.first_primitive + k];
                known.low = glm::min(known.low, part.min), known.high = glm::max(known.high, part.max);
                for (uint32_t i = 0; i < part.vertex_count; ++i) known.corners.push_back(model.vertices[part.first_vertex + i].position);
            }
        }
    }
    int seen = 0;
    for (size_t k = 0; k < kShipKinds; ++k) {
        const auto kind = static_cast<ShipKind>(k);
        const std::vector<HoloPart> parts = holo_parts(kind);
        const auto hull = meshes.find(parts.front().mesh);
        if (hull == meshes.end()) continue;                 // of a place, or a giant
        const glm::vec3 middle = 0.5f * (hull->second.low + hull->second.high);
        float farthest = 0;
        for (const HoloPart& part : parts)
            if (const auto it = meshes.find(part.mesh); it != meshes.end()) for (const glm::vec3& c : it->second.corners) farthest = std::max(farthest, glm::distance(glm::vec3(part.at * glm::vec4(c, 1)), middle));
        const float reach = holo_reach(k < hulls.of.size() ? hulls.of[k].get() : nullptr, hull->second.low, hull->second.high);
        expect(farthest * kHoloFit < 0.995f * reach, std::format("{} sticks out of its square: {:.2f} m of {:.2f}", hull->first, farthest, reach));
        expect(farthest > 0.88f * reach, std::format("{} is smaller than it may be: {:.2f} m of {:.2f}", hull->first, farthest, reach));
        ++seen;
    }
    expect(seen >= 20, std::format("only {} ships have been looked at", seen));
}

void nobody_there()
{
    Holograms none;                     // without a card, and without displays
    expect(!none.ship(ShipKind::Sparrow, 0, glm::mat3(1)) && !none.picture(HoloThing::Ware, "ore"), "without a card there are no pictures, and nobody falls over that");
}

}   // namespace

int main()
{
    names_and_places();
    half_keeps_lines();
    everything_is_there();
    what_belongs_to_a_ship();
    ships_fill_their_squares();
    nobody_there();
    std::printf(g_failures ? "%d failures\n" : "ok\n", g_failures);
    return g_failures ? 1 : 0;
}
