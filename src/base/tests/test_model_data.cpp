// Unit tests for the glTF loader, on the generated test scene and on small
// broken files written here. No GPU.
#include "base/model_data.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

static int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

static bool close_to(glm::vec3 a, glm::vec3 b)
{
    return glm::length(a - b) < 1e-4f;
}

static void check_scene(const ModelData& m)
{
    CHECK(m.primitives.size() == 9);
    CHECK(m.instances.size() == 10);
    CHECK(m.materials.size() == 9);   // 8 + the default
    CHECK(m.textures.size() == 3);
    if (m.instances.size() != 10 || m.materials.size() != 9 || m.textures.size() != 3 || m.primitives.size() != 9) return;

    // Nested nodes: parent moves up by 0.5, child left by 3.
    CHECK(close_to(m.instances[0].world[3], {-3, 0.5f, 0}));
    // A parent turned by 90 degrees about Y takes the child's +Z to +X.
    bool found_turned = false, found_mirrored = false;
    for (const Instance& i : m.instances) {
        if (close_to(i.world[3], {1.8f, 0.5f, 0})) {
            found_turned = true;
            CHECK(close_to(i.world * glm::vec4(0, 0, 1, 0), {1, 0, 0}));
            CHECK(m.primitives[i.primitive].material == 8);   // no material: the default one
        }
        if (glm::determinant(glm::mat3(i.world)) < 0) found_mirrored = true;
    }
    CHECK(found_turned && found_mirrored);

    CHECK(close_to(m.materials[0].base_color, {1.0f, 0.77f, 0.34f}) && m.materials[0].metallic == 1.0f);
    CHECK(std::abs(m.materials[0].roughness - 0.15f) < 1e-6f && m.materials[0].tex_base_color == -1);
    CHECK(m.materials[1].tex_metal_rough >= 0 && m.materials[1].roughness == 1.0f);
    CHECK(m.materials[4].tex_normal >= 0);
    CHECK(m.materials[5].alpha_mask && m.materials[5].double_sided && m.materials[5].tex_base_color >= 0);
    CHECK(close_to(m.materials[6].emissive, {0, 1, 0}));
    CHECK(m.materials[8].metallic == 1.0f && m.materials[8].roughness == 1.0f);

    const TextureData& normal = m.textures[m.materials[4].tex_normal];
    const TextureData& holes = m.textures[m.materials[5].tex_base_color];
    CHECK(!normal.srgb && holes.srgb);
    CHECK(normal.width == 64 && normal.rgba.size() == 64 * 64 * 4 && normal.rgba[0] == 204);
    CHECK(normal.sampler.u == SamplerDesc::Wrap::Clamp);
    CHECK(m.textures[m.materials[1].tex_metal_rough].sampler.u == SamplerDesc::Wrap::Repeat);

    for (const Primitive& p : m.primitives) {
        CHECK(p.index_count % 3 == 0 && p.first_index + p.index_count <= m.indices.size());
        for (uint32_t i = 0; i < p.index_count; ++i) CHECK(m.indices[p.first_index + i] < p.vertex_count);
        for (uint32_t i = 0; i < p.vertex_count; ++i) {
            const ModelVertex& v = m.vertices[p.first_vertex + i];
            CHECK(std::abs(glm::length(v.normal) - 1) < 1e-3f);
            CHECK(std::abs(glm::length(glm::vec3(v.tangent)) - 1) < 1e-3f);
            CHECK(std::abs(glm::dot(v.normal, glm::vec3(v.tangent))) < 1e-3f);
            CHECK(std::abs(v.tangent.w) == 1.0f);
        }
    }
    // The square: u grows to the right, v downwards, so the bitangent
    // cross(n, t) * w must point up (glTF: towards smaller v in the image).
    const Primitive& square = m.primitives[5];
    const ModelVertex& corner = m.vertices[square.first_vertex];
    CHECK(close_to(corner.tangent, {1, 0, 0}));
    CHECK(close_to(glm::cross(corner.normal, glm::vec3(corner.tangent)) * corner.tangent.w, {0, 1, 0}));
    CHECK(close_to(square.min, {-0.5f, -0.5f, 0}) && close_to(square.max, {0.5f, 0.5f, 0}));
    // The square without normals: flat ones, facing +Z.
    CHECK(close_to(m.vertices[m.primitives[6].first_vertex].normal, {0, 0, 1}));
}

static fs::path write_file(const char* name, const std::string& bytes)
{
    std::ofstream(name, std::ios::binary) << bytes;
    return name;
}

// One triangle; three vertices (36 bytes) and three 16-bit indices, all
// zero except where given.
static std::string triangle(const std::string& index_base64, const std::string& extra = "")
{
    return R"({"asset":{"version":"2.0"},)" + extra + R"("scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],
"meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1}]}],
"buffers":[{"byteLength":36,"uri":"data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAA"},
{"byteLength":6,"uri":"data:application/octet-stream;base64,)" + index_base64 + R"("}],
"bufferViews":[{"buffer":0,"byteLength":36},{"buffer":1,"byteLength":6}],
"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},
{"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"}]})";
}

int main()
{
    const fs::path dir = fs::path(VKPLAY_SOURCE_ASSETS) / "models";
    ModelData gltf, glb;
    CHECK(model_load(dir / "test_scene.gltf", gltf));
    check_scene(gltf);
    CHECK(model_load(dir / "test_scene.glb", glb));
    check_scene(glb);
    CHECK(gltf.vertices.size() == glb.vertices.size() && !gltf.vertices.empty() &&
          std::memcmp(gltf.vertices.data(), glb.vertices.data(), glb.vertices.size() * sizeof(ModelVertex)) == 0);

    ModelData m;
    CHECK(model_load(write_file("ok.gltf", triangle("AAABAAIA")), m));   // indices 0 1 2
    CHECK(m.vertices.size() == 3 && m.instances.size() == 1);
    // No texture coordinates: the tangent is arbitrary but usable.
    if (!m.vertices.empty()) CHECK(std::abs(glm::length(glm::vec3(m.vertices[0].tangent)) - 1) < 1e-3f);

    // Broken files: refused, not crashed on.
    CHECK(!model_load("no-such-file.gltf", m));
    CHECK(!model_load(write_file("empty.gltf", ""), m));
    CHECK(!model_load(write_file("text.gltf", "hello"), m));
    CHECK(!model_load(write_file("bad_index.gltf", triangle("AAABAP//")), m));   // indices 0 1 65535
    CHECK(!model_load(write_file("bad_extension.gltf", triangle("AAABAAIA", R"("extensionsRequired":["KHR_draco_mesh_compression"],)")), m));
    std::ifstream in(dir / "test_scene.glb", std::ios::binary);
    std::stringstream whole;
    whole << in.rdbuf();
    const std::string bytes = whole.str();
    CHECK(bytes.size() > 1000);
    CHECK(!model_load(write_file("truncated.glb", bytes.substr(0, bytes.size() / 2)), m));
    CHECK(!model_load(write_file("header_only.glb", bytes.substr(0, 12)), m));

    if (g_failures == 0) std::printf("all model loader tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
