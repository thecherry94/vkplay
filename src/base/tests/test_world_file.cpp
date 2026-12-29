// A world out of several files: what the text may say, and whether everything stands where it says, stored once.
#include "base/accel_plan.h"
#include "base/compact_triangles.h"
#include "base/model.h"
#include "base/vertex_pack.h"
#include "base/world_file.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <random>
#include <set>
#include <string>

namespace {

int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

const std::filesystem::path kModels = std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "models";

void check_lines()
{
    std::vector<WorldPlace> places;
    uint32_t line = 0;
    CHECK(parse_world("# a world\nplace town/town.gltf 0 0 0\n\nplace land.gltf 100, -2.5, 300 90  # turned\n", places, line));
    CHECK((places == std::vector<WorldPlace>{{"town/town.gltf", {0, 0, 0}, 0}, {"land.gltf", {100, -2.5f, 300}, 90}}));
    {
        std::vector<WorldPlace> some;
        CHECK(parse_world("place a.gltf 0 0 0\nplace mine.gltf 1 2 3 90 without=mine,barge\r\nplace b.gltf 0 0 0 without=x # but its pictures\n", some, line));
        CHECK((some[1] == WorldPlace{"mine.gltf", {1, 2, 3}, 90, {"mine", "barge"}}) && some[2].without == std::vector<std::string>{"x"} && some[0].without.empty());
        for (const char* bad : {"place a.gltf 0 0 0 without=a", "place a.gltf 0 0 0\nplace b.gltf 0 0 0 without=", "place a.gltf 0 0 0\nplace b.gltf 0 0 0 without=a,", "place a.gltf 0 0 0\nplace b.gltf 0 0 0 without=a b", "place a.gltf 0 0 0\nplace b.gltf 0 0 without=a"}) CHECK(!parse_world(bad, some, line));
    }
    const auto refused = [&](const std::string& text, uint32_t wrong) {
        std::vector<WorldPlace> before = places;
        line = 77;
        const bool taken = parse_world(text, places, line);
        if (taken || line != wrong) std::printf("  '%s' was %s, line %u\n", text.c_str(), taken ? "taken" : "refused", line);
        CHECK(!taken && line == wrong && places == before);
    };
    refused("", 0);
    refused("# nothing\n", 0);
    refused("put a.gltf 0 0 0", 1);
    refused("place", 1);
    refused("place a.gltf", 1);
    refused("place a.gltf 0 0", 1);
    refused("place a.gltf 0 0 zero", 1);
    refused("place a.gltf 0 0 0 0 0", 1);
    refused("place a.gltf 1 0 0", 1);                          // the home is the middle
    refused("place a.gltf 0 0 0 10", 1);
    refused("place a.gltf 0 0 0\nplace b.gltf 4097 0 0", 2);
    refused("place a.gltf 0 0 0\nplace b.gltf nan 0 0", 2);
    refused("place a.gltf 0 0 0\nplace b.gltf 0 0 0 361", 2);
    std::string many = "place a.gltf 0 0 0\n";
    for (size_t i = 1; i < kMostWorldPlaces; ++i) many += "place b.gltf 1 0 0\n";
    std::vector<WorldPlace> all;
    CHECK(parse_world(many, all, line) && all.size() == kMostWorldPlaces);
    refused(many + "place b.gltf 1 0 0\n", kMostWorldPlaces + 1);
    // Anything at all: refused or taken, but never more than that.
    std::mt19937 random(5);
    const std::string signs = "place .glt#0123456789-+eE,\n\t \"'\\\0\x80nan"; 
    for (int round = 0; round < 20000; ++round) {
        std::string text = "place a.gltf 0 0 0\nplace b.gltf 1 2 3 4\n";
        for (int k = 0; k < 4; ++k) text[random() % text.size()] = signs[random() % signs.size()];
        std::vector<WorldPlace> out;
        if (parse_world(text, out, line)) CHECK(!out.empty() && out[0].at == glm::vec3(0));
    }
}

// The corners of everything that is placed, in the world: as a set, because the order is another one.
std::multiset<std::string> seen(const ModelData& m, const glm::mat4& from = glm::mat4(1), bool only_what_stays = false)
{
    std::multiset<std::string> all;
    for (const NodeData& n : m.nodes) {
        if (only_what_stays && (n.skin != kNoSkin || n.travels)) continue;
        const MeshRange& mesh = m.meshes[n.mesh];
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
            const Primitive& p = m.primitives[mesh.first_primitive + i];
            const MaterialData& material = m.materials[p.material];
            double sum = 0;                 // of its corners, each with another weight
            for (uint32_t k = 0; k < p.index_count; ++k) {
                const ModelVertex& v = m.vertices[p.first_vertex + m.indices[p.first_index + k]];
                const glm::vec3 at = from * n.world * glm::vec4(v.position, 1);
                sum += (k % 97 + 1) * (at.x + 3 * at.y + 7 * at.z) + v.u + v.normal.y;
            }
            const TextureData* t = material.tex_base_color >= 0 ? &m.textures[static_cast<size_t>(material.tex_base_color)] : nullptr;
            char text[200];
            std::snprintf(text, sizeof text, "%u %.0f %.3f %.3f %u %d %.2f", p.index_count, sum / 10, material.roughness, material.base_color.r, t ? t->width : 0, static_cast<int>(mesh.windy), n.sways);
            all.insert(text);
        }
    }
    return all;
}

// What everybody relies on who reads a model: the order of its objects, and numbers that lead somewhere.
void check_sound(const char* what, const ModelData& m)
{
    PackedVertices packed;
    AccelPlan plan;
    CompactTriangles compact;
    CHECK(vertices_pack(m, packed) && vertices_problem(m, packed).empty());
    CHECK(accel_plan(m, plan));
    CHECK(compact_triangles(m, compact) && compact_triangles_problem(m, compact).empty());
    std::vector<uint32_t> numbers;
    for (size_t t = 0; t < m.textures.size(); ++t) numbers.push_back(static_cast<uint32_t>(t + 1));
    std::vector<GpuInstance> instances;
    const std::vector<uint32_t> flags = motion_flags(m);
    for (size_t i = 0; i < m.instances.size(); ++i) instances.push_back(gpu_instance(m, packed, m.instances[i], flags[i]));
    const std::string problem = scene_data_problem(m, packed, gpu_materials(m, numbers), instances, static_cast<uint32_t>(m.textures.size() + 1));
    if (!problem.empty()) std::printf("  %s: %s\n", what, problem.c_str());
    CHECK(problem.empty());
}

void check_join()
{
    ModelData test, moving, skins;
    CHECK(model_load(kModels / "test_scene.gltf", test) && model_load(kModels / "moving_scene.gltf", moving) && model_load(kModels / "skin_scene.gltf", skins));
    const glm::mat4 there = glm::rotate(glm::translate(glm::mat4(1), {40, 2, -30}), 0.7f, {0, 1, 0}), behind = glm::translate(glm::mat4(1), glm::vec3(-90, 0, 0));

    // Something else, twice.
    ModelData world = moving;
    const glm::mat4 places[] = {there, behind};
    CHECK(model_join(world, test, places).empty());
    check_sound("two files", world);
    std::multiset<std::string> want = seen(moving);
    want.merge(seen(test, there));
    want.merge(seen(test, behind));
    CHECK(seen(world) == want);
    // Stored once, however many places there are; less than both together, if a file has a mesh twice itself.
    ModelData single = moving;
    CHECK(model_join(single, test, {places, 1}).empty() && world.indices.size() == single.indices.size() && world.indices.size() <= moving.indices.size() + test.indices.size());
    CHECK(world.moving_instances == moving.moving_instances && world.travelling_instances == moving.travelling_instances);

    // The same file from two folders, as it were: nothing is stored again.
    ModelData twice = test;
    CHECK(model_join(twice, test, {places, 1}).empty());
    check_sound("one file twice", twice);
    CHECK(twice.indices.size() == test.indices.size() && twice.textures.size() == test.textures.size() && twice.materials.size() == test.materials.size());
    CHECK(twice.instances.size() == 2 * test.instances.size());
    // But a picture with a single other texel is another picture, and so all that wears it.
    ModelData other = test;
    CHECK(!other.textures.empty() && !other.textures[0].rgba.empty());
    other.textures[0].rgba[0] ^= 1;
    twice = test;
    CHECK(model_join(twice, other, {places, 1}).empty() && twice.textures.size() == test.textures.size() + 1 && twice.materials.size() > test.materials.size());
    check_sound("nearly the same file", twice);

    // Whoever walks stays at home, and what swings hangs still elsewhere.
    world = test;
    CHECK(model_join(world, skins, {places, 1}).empty() && world.skins.empty() && world.moving_instances == 0);
    CHECK(seen(world).size() == test.instances.size() + seen(skins, glm::mat4(1), true).size());
    check_sound("somebody who stays at home", world);
    world = skins;
    CHECK(model_join(world, moving, {places, 1}).empty() && world.skins.size() == skins.skins.size() && world.moving_instances == skins.moving_instances);
    CHECK(world.nodes.back().skin != kNoSkin);
    check_sound("somebody at home", world);

    // What the wind bends is bent there as well.
    ModelData windy = test;
    const auto blown = std::ranges::find_if(windy.nodes, [&](const NodeData& n) {        // none that lies flat somewhere
        return std::ranges::all_of(windy.nodes, [&](const NodeData& o) { return o.mesh != n.mesh || accel_usable(o.world); });
    });
    CHECK(blown != windy.nodes.end());
    const uint32_t grass = blown->mesh;
    windy.meshes[grass].windy = Windy::Grass;
    for (NodeData& n : windy.nodes) if (n.mesh == grass) n.sways = 1;
    model_moving_last(windy);
    world = moving;
    CHECK(windy.swaying_instances > 0 && model_join(world, windy, {places, 2}).empty() && world.swaying_instances == 2 * windy.swaying_instances);
    check_sound("in the wind", world);

    // Too much is refused with a sentence.
    const std::vector<glm::mat4> crowd(kMostWorldObjects / test.instances.size() + 1, there);
    world = moving;
    CHECK(model_join(world, test, crowd).find("objects") != std::string::npos);
    ModelData glass = test;
    glass.materials[glass.primitives[glass.instances[0].primitive].material].clear = 1.5f;
    world = moving;
    world.materials.resize(kMostClearMaterial + 1);
    CHECK(model_join(world, glass, {places, 1}).find("clear") != std::string::npos);
}

void check_files(const std::filesystem::path& folder)
{
    std::filesystem::create_directories(folder);
    const auto write = [&](const char* name, const std::string& text) { std::ofstream(folder / name, std::ios::binary) << text; return folder / name; };
    CHECK(is_world("a/world.txt") && !is_world("a/world.gltf") && !is_world(""));
    WorldFile world;
    CHECK(world_read(write("world.txt", "place models/moving_scene.gltf 0 0 0\nplace models/test_scene.gltf 20 0 0\nplace models/moving_scene.gltf 0 0 20 90\nplace models/test_scene.gltf 40 0 0\n"), VKPLAY_SOURCE_ASSETS, world));
    CHECK(world.models.size() == 2 && world.models[0].places.size() == 2 && world.models[1].places.size() == 2);
    ModelData all, moving, test;
    CHECK(world_load(world, all, {}) && model_load(world.models[0].file, moving) && model_load(world.models[1].file, test));
    check_sound("a world", all);
    CHECK(all.indices.size() <= moving.indices.size() + test.indices.size() && all.moving_instances == moving.moving_instances);
    CHECK(all.nodes.size() > moving.nodes.size() + 2 * test.nodes.size());
    CHECK(!world_read(write("missing.txt", "place models/nowhere.gltf 0 0 0\n"), VKPLAY_SOURCE_ASSETS, world));
    CHECK(!world_read(write("wrong.txt", "place models/test_scene.gltf 0 0\n"), VKPLAY_SOURCE_ASSETS, world));
    CHECK(!world_read(folder / "not_there.txt", VKPLAY_SOURCE_ASSETS, world));
    // One that is damaged spoils the world, with a sentence, and not the program.
    write("damaged.gltf", "{\"asset\": {\"version\": \"2.0\"}, \"meshes\": [{}");
    CHECK(world_read(write("damaged.txt", "place models/test_scene.gltf 0 0 0\nplace damaged.gltf 5 0 0\n"), VKPLAY_SOURCE_ASSETS, world));
    CHECK(!world_load(world, all, {}) && all.vertices.empty());
}

}   // namespace

int main(int argc, char** argv)
{
    check_lines();
    check_join();
    check_files(argc > 1 ? argv[1] : "world_file_test");
    std::printf(g_failures == 0 ? "a world out of several files is right\n" : "a world out of several files is WRONG\n");
    return g_failures == 0 ? 0 : 1;
}
