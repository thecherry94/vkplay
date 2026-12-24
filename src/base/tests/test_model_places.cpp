// Unit test for nodes that place their mesh many times (base/model_places.h).
#include "base/tests/gltf_file.h"

#include <cmath>
#include <cstdio>
#include <limits>

static int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

static bool close_to(glm::vec4 a, glm::vec3 b) { return glm::length(glm::vec3(a) - b) < 1e-5f; }

// The square, placed by lists.
struct Placed {
    File file = square("{}");
    std::string attributes;
    Placed& by(const char* name, const std::vector<float>& numbers, int each)
    {
        attributes += std::format("{}\"{}\":{}", attributes.empty() ? "" : ",", name, file.floats(numbers, each));
        return *this;
    }
    bool load(ModelData& m, const std::string& more = "", const std::string& required = "")
    {
        file.nodes = "{\"mesh\":0" + more + ",\"extensions\":{\"EXT_mesh_gpu_instancing\":{\"attributes\":{" + attributes + "}}}}";
        file.top = "\"extensionsUsed\":[\"EXT_mesh_gpu_instancing\"]," + required;
        m = {};
        return file.load(m);
    }
};

static void test_places()
{
    ModelData m;
    const float half = std::sqrt(0.5f);
    // Two places, the second turned a quarter to the left and twice as high, the whole node 10 m further along X.
    CHECK(Placed().by("TRANSLATION", {1, 2, 3, 4, 5, 6}, 3).by("ROTATION", {0, 0, 0, 1, 0, half, 0, half}, 4).by("SCALE", {1, 1, 1, 1, 2, 1}, 3)
              .load(m, ",\"translation\":[10,0,0]", "\"extensionsRequired\":[\"EXT_mesh_gpu_instancing\"],"));
    CHECK(m.nodes.size() == 2 && m.instances.size() == 2 && m.meshes.size() == 1);
    CHECK(close_to(m.instances[0].world * glm::vec4(1, 1, 0, 1), {12, 3, 3}));
    CHECK(close_to(m.instances[1].world * glm::vec4(1, 1, 0, 1), {14, 7, 5}));
    CHECK(m.nodes[1].world == m.instances[1].world && m.nodes[1].first_instance == 1);

    // Only the places are said; the rest stays as it is.
    CHECK(Placed().by("TRANSLATION", {0, 0, 0, 0, 0, 1, 0, 0, 2}, 3).load(m) && m.instances.size() == 3);
    CHECK(close_to(m.instances[2].world * glm::vec4(1, 1, 0, 1), {1, 1, 2}));
}

static void test_plants()
{
    // The ground rises by 0.5 towards +X: feet go up, what is upright stays so. The second leans by 0.25 towards +Z.
    ModelData m;
    CHECK(Placed().by("TRANSLATION", {0, 0, 0, 0, 0, 0}, 3).by("_SLOPE", {0.5f, 0, 0, 0}, 2).by("_LEAN", {0, 0, 0, 0.25f}, 2).load(m) && m.instances.size() == 2);
    const glm::mat4 &feet = m.instances[0].world, &leans = m.instances[1].world;
    CHECK(close_to(feet * glm::vec4(1, 0, 0, 1), {1, 0.5f, 0}) && close_to(feet * glm::vec4(1, 1, 0, 1), {1, 1.5f, 0}));
    CHECK(close_to(leans * glm::vec4(1, 0, 0, 1), {1, 0, 0}) && close_to(leans * glm::vec4(1, 1, 0, 1), {1, 1, 0.25f}));
}

static void test_damage()
{
    const float nothing = std::numeric_limits<float>::quiet_NaN();
    ModelData m;
    CHECK(!Placed().by("TRANSLATION", {0, 0, 0, 1, 1, 1}, 3).by("SCALE", {1, 1, 1}, 3).load(m) && says("contradictory contents"));
    CHECK(!Placed().by("TRANSLATION", {0, nothing, 0}, 3).load(m) && says("impossible numbers"));
    CHECK(!Placed().by("TRANSLATION", {0, 0}, 2).load(m) && says("TRANSLATION of the wrong kind"));
    CHECK(!Placed().by("ROTATION", {0, 0, 0, 0}, 4).load(m) && says("without a direction"));
    CHECK(!Placed().load(m) && says("contradictory contents"));
    // Too many: 2^20 objects are the limit of a scene.
    CHECK(!Placed().by("_LEAN", std::vector<float>(2 * ((1u << 20) + 1)), 2).load(m) && says("1048577 times"));
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::printf("usage: test_model_places <folder for temporary files>\n");
        return 2;
    }
    g_out = argv[1];
    fs::create_directories(g_out);
    fs::copy_file(fs::path(VKPLAY_SOURCE_ASSETS) / "textures" / "uv_grid.png", g_out / "ldr_grid.png", fs::copy_options::overwrite_existing);
    test_places();
    test_plants();
    test_damage();
    if (g_failures == 0) std::printf("all tests of places passed\n");
    return g_failures == 0 ? 0 : 1;
}
