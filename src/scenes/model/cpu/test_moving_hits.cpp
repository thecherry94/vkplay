// Test: an object that moves, or of which there are several, keeps its triangles in
// one piece as the file has them, and the shader brings each hit to where the
// object is (compact_surface, shaders/compact.slang). That must give the same point,
// directions, light and colours as reading object, indices and vertices
// (surface_at), for any placement: turned, stretched, slanted, mirrored.
// Both are the renderer's own shaders, translated to C++.
// Of what bends nothing is kept in one piece. There both ways must be the very same.
//   test_moving_hits <model.gltf>
#include "scenes/model/cpu/cpu_scene.h"

#include <cstring>
#include <random>

extern "C" void cs_hits(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

// Must match moving_hits.slang.
struct Asked {
    glm::vec4 direction;
    glm::vec2 bary;
    uint32_t instance, triangle, front, unused[3];
};
struct Answer {
    glm::vec4 position, geometric_normal, normal, base_color, emission, home;
};
struct Push {
    VkDeviceAddress vertices, indices, instances, materials, triangles, first_triangles, asked, answers;
    uint32_t moves, cones;
};

struct Worst {
    double position = 0, geometric = 0, normal = 0, color = 0, density = 0, home = 0;
};
int g_bent = 0;             // hits on things that bend

Worst compare(Scene& scene, const std::vector<Asked>& asked, bool moves, bool cones = false)
{
    std::vector<Answer> answers(2 * asked.size());
    const Push push = {address(scene.vertices.words), address(scene.data.indices), address(scene.instances), address(scene.materials),
                       address(scene.compact.triangles), address(scene.compact.first), address(asked), address(answers), moves ? 1u : 0u, cones ? 1u : 0u};
    const CpuScene cpu_scene = {scene.nodes.data(), scene.triangles.data(), scene.textures.data()};
    const struct {
        const Push* push;
        const CpuScene* scene;
    } globals = {&push, &cpu_scene};
    CpuGroups groups = {{0, 0, 0}, {static_cast<uint32_t>(asked.size()), 1, 1}};
    cs_hits(&groups, nullptr, const_cast<void*>(static_cast<const void*>(&globals)));
    Worst worst;
    const auto apart = [](double& most, glm::vec4 a, glm::vec4 b) {
        const double d = glm::length(glm::vec3(a) - glm::vec3(b));
        most = std::isfinite(d) ? std::max(most, d) : 1e9;
    };
    for (size_t i = 0; i < asked.size(); ++i) {
        const Answer &a = answers[2 * i], &b = answers[2 * i + 1];
        if (scene.compact.first[asked[i].instance] == kNoEntries) {
            if (cones) continue;            // where there is a table, what bends does without
            CHECK(std::memcmp(&a, &b, sizeof(Answer)) == 0);
            ++g_bent;
            continue;
        }
        apart(worst.position, a.position, b.position);
        apart(worst.geometric, a.geometric_normal, b.geometric_normal);
        apart(worst.normal, a.normal, b.normal);
        apart(worst.color, a.base_color, b.base_color);
        apart(worst.color, glm::vec4(a.position.w, a.normal.w, 0, 0), glm::vec4(b.position.w, b.normal.w, 0, 0));
        apart(worst.color, a.emission, b.emission);
        apart(worst.home, a.home, b.home);
        if (std::isfinite(a.emission.w)) worst.density = std::max(worst.density, double(std::abs(a.emission.w - b.emission.w)));
    }
    return worst;
}

}   // namespace

int main(int argc, char** argv)
{
    static Scene scene;
    if (argc != 2 || !load(argv[1], scene)) return 2;
    ModelData& data = scene.data;
    // Nothing in it lies in the world any more: a town of copies would not either.
    CHECK(compact_triangles(data, scene.compact, ShareTriangles::Always) && scene.compact.placed);

    std::mt19937 random(11);
    std::uniform_real_distribution<float> unit(0, 1), both(-1, 1);
    Worst worst, unplaced, in_cones;
    int mirrored = 0;
    for (int round = 0; round < 200; ++round) {
        for (size_t n = 0; n < data.instances.size(); ++n) {
            Instance placed = data.instances[n];
            glm::mat4 world(1);
            do {
                for (int c = 0; c < 4; ++c) world[c] = glm::vec4(both(random), both(random), both(random), c == 3 ? 1.0f : 0.0f);
            } while (std::abs(glm::determinant(glm::mat3(world))) < 0.05f);
            placed.world = world;
            // Half of them move. Drops of rain travel with those, and only with those.
            scene.instances[n] = gpu_instance(data, scene.vertices, placed, random() % 2 ? kInstanceMoves : 0);
            mirrored += is_mirrored(world);
        }
        std::vector<Asked> asked;
        for (int i = 0; i < 500; ++i) {
            const auto n = static_cast<uint32_t>(random() % data.instances.size());
            const uint32_t triangles = data.primitives[data.instances[n].primitive].index_count / 3;
            float u = unit(random), v = unit(random);
            if (u + v > 1) u = 1 - u, v = 1 - v;
            const glm::vec3 d = glm::normalize(glm::vec3(both(random), both(random), both(random)) + glm::vec3(0, 0, 1e-3f));
            asked.push_back({glm::vec4(d, 1), {u, v}, n, static_cast<uint32_t>(random() % triangles),
                             static_cast<uint32_t>(random() % 2), {}});
        }
        const auto add = [](Worst& to, const Worst& w) {
            to = {std::max(to.position, w.position), std::max(to.geometric, w.geometric), std::max(to.normal, w.normal),
                  std::max(to.color, w.color), std::max(to.density, w.density), std::max(to.home, w.home)};
        };
        add(worst, compare(scene, asked, true));
        add(unplaced, compare(scene, asked, false));
        add(in_cones, compare(scene, asked, true, true));
    }
    std::printf("100000 hits on objects that move or are repeated (%d of %zu placements mirrored), both ways apart by at most: place %.2g m, triangle's normal %.2g, "
                "normal %.2g, colours %.2g, fineness of the texture %.2g, place of the drops %.2g m\n",
                mirrored, 200 * data.instances.size(), worst.position, worst.geometric, worst.normal, worst.color, worst.density, worst.home);
    CHECK(mirrored > 100);
    // The scene with skins has a floor with a picture. Its coordinates have 16 bits in the vertices, and whole floats in one piece: up to a
    // sixteenth of a texel apart (vertex_pack.h).
    CHECK(worst.position < 1e-5 && worst.geometric < 1e-2 && worst.normal < 1e-2 && worst.color < (scene.compact.bent ? 1e-2 : 1e-6) && worst.density < 1e-2 && worst.home < 1e-3);
    CHECK((g_bent > 10000) == scene.compact.bent);
    std::printf("with cones: colours apart by at most %.2g\n", in_cones.color);
    CHECK(in_cones.position < 1e-5 && in_cones.normal < 1e-2 && in_cones.color < 1e-2);
    CHECK(unplaced.position > 0.5 && unplaced.normal > 0.5 && unplaced.density > 0.5);     // left where they were: noticed
    std::printf("%d more hits were on things that bend\n", g_bent);
    std::printf(g_failures == 0 ? "hits on moving objects ok\n" : "hits on moving objects WRONG\n");
    return g_failures == 0 ? 0 : 1;
}
