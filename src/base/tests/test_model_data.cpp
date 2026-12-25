// Unit tests for the glTF loader, on the generated test scene and on small
// broken files written here. No GPU.
#include "base/model_data.h"

#include <chrono>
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
    CHECK(m.primitives.size() == 16);
    CHECK(m.instances.size() == 17);
    CHECK(m.materials.size() == 14);   // 13 + the default
    CHECK(m.textures.size() == 6);
    if (m.instances.size() != 17 || m.materials.size() != 14 || m.textures.size() != 6 || m.primitives.size() != 16) return;

    // Nested nodes: parent moves up by 0.5, child left by 3.
    CHECK(close_to(m.instances[0].world[3], {-3, 0.5f, 0}));
    // A parent turned by 90 degrees about Y takes the child's +Z to +X.
    bool found_turned = false, found_mirrored = false;
    for (const Instance& i : m.instances) {
        if (close_to(i.world[3], {1.8f, 0.5f, 0})) {
            found_turned = true;
            CHECK(close_to(i.world * glm::vec4(0, 0, 1, 0), {1, 0, 0}));
            CHECK(m.primitives[i.primitive].material == 13);   // no material: the default one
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
    CHECK(m.materials[13].metallic == 1.0f && m.materials[13].roughness == 1.0f);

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
    // The square that brings its own tangents, mirrored: kept as given.
    CHECK(m.vertices[m.primitives[12].first_vertex].tangent == glm::vec4(1, 0, 0, -1));
    CHECK(m.materials[8].tex_occlusion >= 0 && m.materials[9].tex_emissive >= 0 && m.materials[10].normal_scale == 0.0f);
    // The square without normals: flat ones, facing +Z.
    CHECK(close_to(m.vertices[m.primitives[6].first_vertex].normal, {0, 0, 1}));
}

static fs::path g_out;   // where the small files go

static fs::path write_file(const fs::path& name, const std::string& bytes)
{
    std::ofstream(g_out / name, std::ios::binary) << bytes;
    return g_out / name;
}

static std::string replaced(std::string text, const std::string& what, const std::string& with)
{
    const size_t at = text.find(what);
    if (at == std::string::npos) {
        std::printf("FAIL the test file does not contain '%s'\n", what.c_str());
        ++g_failures;
        return text;
    }
    return text.replace(at, what.size(), with);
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

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::printf("usage: test_model_data <folder for temporary files>\n");
        return 2;
    }
    g_out = argv[1];
    fs::create_directories(g_out);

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

    // What rain does to a material: "extras" may hold anything, and only numbers from 0 to 1 come out.
    const auto material = [&](const std::string& inside) {
        ModelData one;
        CHECK(model_load(write_file("extras.gltf", replaced(triangle("AAABAAIA", "\"materials\":[{" + inside + "}],"), "\"indices\":1", "\"indices\":1,\"material\":0")), one));
        return one.materials.empty() ? MaterialData{} : one.materials[0];
    };
    CHECK(material(R"("extras":{"porosity":0.25,"grain": 0.008})").porosity == 0.25f && material(R"("extras":{"porosity":0.25,"grain": 0.008})").grain == 0.008f);
    CHECK(material(R"("pbrMetallicRoughness":{"metallicFactor":0,"roughnessFactor":1})").porosity == 1 && material(R"("pbrMetallicRoughness":{"roughnessFactor":1})").porosity == 0);
    for (const char* odd : {"1e999", "-1e999", "nan", "\"0.5\"", "null", "[1]", "{}", "-3", "7", "true", "1e-999"}) {
        const MaterialData m1 = material(std::string("\"extras\":{\"porosity\":") + odd + ",\"grain\":" + odd + "}");
        const bool fine = m1.porosity >= 0 && m1.porosity <= 1 && m1.grain >= 0 && m1.grain <= 1;
        if (!fine) std::printf("FAIL extras %s: porosity %g, grain %g\n", odd, m1.porosity, m1.grain), ++g_failures;
    }
    CHECK(material(R"("extras":{"sheltered":1})").sheltered && !material(R"("extras":{"sheltered":0})").sheltered && !material(R"("extras":{"porosity":1})").sheltered);
    for (const char* cut : {"\"porosity\"", "7", "\"grain\":", "[]", "{\"porosity\":{\"grain\":0.5}}"}) {
        const MaterialData m1 = material(std::string("\"extras\":") + (cut[0] == '{' || cut[0] == '[' || cut[0] == '7' ? cut : std::string("{") + cut + (cut[std::strlen(cut) - 1] == ':' ? "0" : ":0") + "}"));
        CHECK(m1.porosity >= 0 && m1.porosity <= 1 && m1.grain >= 0 && m1.grain <= 1);
    }
    // How used it looks, and which marks a mesh leaves on a wall.
    CHECK(material(R"("extras":{"age":0.5,"pale":0.25,"rust":1})").age == 0.5f && material(R"("extras":{"age":0.5,"pale":0.25,"rust":1})").pale == 0.25f && material(R"("extras":{"age":0.5,"pale":0.25,"rust":1})").rust == 1);
    CHECK(material(R"("extras":{"porosity":1})").age == 0 && material(R"("extras":{"porosity":1})").pale == 0 && material(R"("extras":{"porosity":1})").rust == 0);
    for (const char* odd : {"1e999", "nan", "[1]", "-3", "7", "true"}) {
        const MaterialData m1 = material(std::string("\"extras\":{\"age\":") + odd + ",\"pale\":" + odd + ",\"rust\":" + odd + "}");
        for (const float share : {m1.age, m1.pale, m1.rust}) CHECK(share >= 0 && share <= 1);
    }
    const auto marks = [&](const std::string& list) {
        ModelData one;
        CHECK(model_load(write_file("marks.gltf", replaced(triangle("AAABAAIA"), "\"meshes\":[{", "\"meshes\":[{\"extras\":{\"marks\":" + list + "},")), one));
        CHECK(one.meshes.at(0).first_mark == 0 && one.meshes.at(0).mark_count == one.marks.size());
        return one.marks;
    };
    const std::vector<MeshMark> two = marks("[0, 1.5, -2, 0.4, 1.2, 0, 1, 2, 3, 0.02, 0.5, 1]");
    CHECK(two.size() == 2 && two[0].at == glm::vec3(0, 1.5f, -2) && two[0].half_wide == 0.4f && two[0].length == 1.2f && two[0].rust == 0 && two[1].at == glm::vec3(1, 2, 3) && two[1].rust == 1);
    // Numbers that are missing, sizes that are none, words, and more of them than anybody needs.
    CHECK(marks("[0, 1, 2, 0.4, 1.2]").empty() && marks("[]").empty() && marks("7").empty() && marks("{}").empty() && marks("[\"a\", 1]").empty());
    CHECK(marks("[0, 0, 0, -1, 1, 0]").empty() && marks("[0, 0, 0, 1, 0, 0]").empty() && marks("[0, 0, 0, 1, 1e9, 0]").empty() && marks("[1e999, 0, 0, 1, 1, 0]").empty() && marks("[0, 0, 0, 1, 1, 9]").at(0).rust == 1);
    std::string many = "[";
    for (int i = 0; i < 100; ++i) many += std::string(i ? "," : "") + "0,0,0,1,1,0";
    CHECK(marks(many + "]").size() == kMostMeshMarks);

    // The guess, from factors that are no numbers.
    for (const char* odd : {"1e999", "-1e999"}) {
        for (const char* name : {"metallicFactor", "roughnessFactor"}) {
            ModelData one;
            if (!model_load(write_file("factors.gltf", replaced(triangle("AAABAAIA", std::string("\"materials\":[{\"pbrMetallicRoughness\":{\"") + name + "\":" + odd + "}}],"), "\"indices\":1", "\"indices\":1,\"material\":0")), one)) continue;
            const float porosity = one.materials[0].porosity;
            if (!(porosity >= 0 && porosity <= 1)) std::printf("FAIL %s %s: porosity %g\n", name, odd, porosity), ++g_failures;
        }
    }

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

    // Numbers chosen to overflow a careless range check.
    const std::string ok = triangle("AAABAAIA");
    const std::string view = R"({"buffer":0,"byteLength":36})", position = R"({"bufferView":0,"componentType":5126,"count":3)";
    CHECK(!model_load(write_file("huge_stride.gltf", replaced(replaced(ok, view, R"({"buffer":0,"byteLength":36,"byteStride":4611686018427387904})"),
                                                              position, R"({"bufferView":0,"componentType":5126,"count":5)")), m));
    for (const char* count : {"5000000000", "1000000000000000000"}) {
        const std::string n = count;
        CHECK(!model_load(write_file("huge_count.gltf", replaced(ok, position, R"({"componentType":5126,"count":)" + n)), m));
        CHECK(!model_load(write_file("huge_index_count.gltf",
                                     replaced(ok, R"({"bufferView":1,"componentType":5123,"count":3)", R"({"componentType":5123,"count":)" + n)), m));
    }
    CHECK(!model_load(write_file("view_outside.gltf", replaced(ok, view, R"({"buffer":0,"byteOffset":18446744073709551600,"byteLength":36})")), m));
    CHECK(!model_load(write_file("no_data.gltf", replaced(ok, R"("byteLength":36,"uri":"data:application/octet-stream;base64,AAAAAAAAAAAAAAAAAACAPwAAAAAAAAAAAAAAAAAAgD8AAAAA")", R"("byteLength":36)")), m));
    CHECK(!model_load(write_file("two_indices.gltf", replaced(ok, R"("componentType":5123,"count":3)", R"("componentType":5123,"count":2)")), m));

    // Sparse: all zero except vertex 1 = (0, 1, 0), taken from the last
    // position in the buffer; its index is the 16-bit 1 in the index buffer.
    const std::string sparse = R"("sparse":{"count":1,"indices":{"bufferView":1,"byteOffset":2,"componentType":5123},"values":{"bufferView":0,"byteOffset":24}},)";
    CHECK(model_load(write_file("sparse.gltf", replaced(ok, position, "{" + sparse + R"("componentType":5126,"count":3)")), m));
    CHECK(m.vertices.size() == 3);
    if (m.vertices.size() == 3) CHECK(close_to(m.vertices[1].position, {0, 1, 0}));
    CHECK(!model_load(write_file("sparse_indices.gltf", replaced(ok, R"({"bufferView":1,"componentType":5123)",
          R"({"sparse":{"count":1,"indices":{"bufferView":1,"byteOffset":2,"componentType":5123},"values":{"bufferView":1}},"bufferView":1,"componentType":5123)")), m));

    // Sparse values are packed even when the base data is not. The base
    // reads the 36 bytes as two positions 24 apart; vertex 1 is replaced.
    const std::string wide = R"({"buffer":0,"byteLength":36,"byteStride":24})";
    const std::string sparse_wide = R"({"bufferView":0,"componentType":5126,"count":3,"type":"VEC3")";
    const std::string packed = R"({"bufferView":2,"sparse":{"count":2,"indices":{"bufferView":1,"byteOffset":2,"componentType":5123},"values":{"bufferView":0,"byteOffset":12}},"componentType":5126,"count":3,"type":"VEC3")";
    std::string interleaved = replaced(ok, sparse_wide, packed);
    interleaved = replaced(interleaved, R"({"buffer":1,"byteLength":6}])", R"({"buffer":1,"byteLength":6},{"buffer":2,"byteLength":72,"byteStride":24}])");
    interleaved = replaced(interleaved, R"("bufferViews")", R"("_":0,"bufferViews")");
    interleaved = replaced(interleaved, R"(AAABAAIA"}])", R"(AAABAAIA"},{"byteLength":72,"uri":"data:application/octet-stream;base64,)" + std::string(96, 'A') + R"("}])");
    CHECK(model_load(write_file("sparse_interleaved.gltf", interleaved), m));
    if (m.vertices.size() == 3) {
        CHECK(close_to(m.vertices[1].position, {1, 0, 0}) && close_to(m.vertices[2].position, {0, 1, 0}));
    }

    // Too much of everything: refused quickly.
    CHECK(!model_load(write_file("zeros.gltf", replaced(ok, position, R"({"componentType":5126,"count":67108864)")), m));
    CHECK(!model_load(write_file("brackets.gltf", replaced(ok, R"("scene":0)", R"("extras":)" + std::string(200000, '[') + std::string(200000, ']') + R"(,"scene":0)")), m));
    {
        // Each of these took between 13 and 42 seconds. Now they are refused at once.
        const auto start = std::chrono::steady_clock::now();
        // Brackets behind a quote that begins no string: it is the end of a word.
        for (const char* before : {"[1\",", "[1:\",", "[\"a\",1\",", "[1\"[\"]x\",", "[\"\\\"\",x\" "}) {
            CHECK(!model_load(write_file("quote.gltf", replaced(ok, R"("scene":0)", std::string(R"("extras":)") + before + std::string(160000, '[') + std::string(160000, ']') + R"(],"scene":0)")), m));
        }
        // One object that the scene names 20 000 times, with 20 000 below it.
        std::string again, below;
        for (int i = 0; i < 20000; ++i) again += i ? ",0" : "0", below += (i ? "," : "") + std::to_string(i + 1);
        std::string family = "[{\"children\":[" + below + "]}";
        for (int i = 0; i < 20000; ++i) family += i == 0 ? ",{\"mesh\":0}" : ",{}";
        CHECK(!model_load(write_file("again.gltf", replaced(replaced(ok, R"([{"mesh":0}])", family + "]"), R"("nodes":[0])", "\"nodes\":[" + again + "]")), m));
        // Three times is odd, but no fault: it is there three times.
        CHECK(model_load(write_file("three.gltf", replaced(ok, R"("nodes":[0])", R"("nodes":[0,0,0])")), m) && m.instances.size() == 3);
        // Objects inside each other. A real model has a few dozen levels.
        const auto chain = [&](int levels) {
            std::string nodes = "[";
            for (int i = 0; i < levels; ++i) nodes += "{\"mesh\":0" + (i + 1 < levels ? ",\"children\":[" + std::to_string(i + 1) + "]}," : std::string("}]"));
            return model_load(write_file("chain.gltf", replaced(ok, R"([{"mesh":0}])", nodes)), m);
        };
        CHECK(chain(1024) && m.instances.size() == 1024);
        CHECK(!chain(1025));
        CHECK(!chain(100000));
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::printf("files that want to keep us busy: %.2f s for all of them\n", seconds);
        CHECK(seconds < 10);

        // 3 million objects.
        std::string nodes = "[", roots, prims;
        for (int i = 0; i < 3000; ++i) {
            nodes += (i ? "," : "") + std::string("{\"mesh\":0}");
            roots += (i ? "," : "") + std::to_string(i);
        }
        const std::string prim = R"({"attributes":{"POSITION":0},"indices":1})";
        for (int i = 0; i < 1000; ++i) prims += (i ? "," : "") + prim;
        std::string many = replaced(ok, R"([{"mesh":0}])", nodes + "]");
        many = replaced(many, R"("nodes":[0])", "\"nodes\":[" + roots + "]");
        CHECK(!model_load(write_file("many.gltf", replaced(many, prim, prims)), m));
    }

    // Numbers no scene can have: infinity in a vertex (the third one's y),
    // in a transform, and a distance of 1e30.
    CHECK(!model_load(write_file("inf_vertex.gltf", replaced(ok, "gD8AAAAA", "gH8AAAAA")), m));
    CHECK(!model_load(write_file("inf_node.gltf", replaced(ok, R"("nodes":[{)", R"("nodes":[{"translation":[1e999,0,0],)")), m));
    CHECK(!model_load(write_file("far_node.gltf", replaced(ok, R"("nodes":[{)", R"("nodes":[{"translation":[1e30,0,0],)")), m));

    // Image names: any language, written as they are, percent-encoded, or as
    // JSON escapes; and one that is not a name at all.
    const auto with_image = [&](const std::string& uri) {
        return replaced(replaced(ok, R"("indices":1})", R"("indices":1,"material":0})"), R"("buffers")",
                        R"("materials":[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}],"textures":[{"source":0}],"images":[{"uri":")" +
                            uri + R"("}],"buffers")");
    };
    const fs::path japanese(u8"\u65e5\u672c.png");
    fs::copy_file(fs::path(VKPLAY_SOURCE_ASSETS) / "textures" / "uv_grid.png", g_out / japanese, fs::copy_options::overwrite_existing);
    CHECK(model_load(write_file("name_utf8.gltf", with_image("\xE6\x97\xA5\xE6\x9C\xAC.png")), m));
    CHECK(model_load(write_file("name_percent.gltf", with_image("%E6%97%A5%E6%9C%AC.png")), m));
    CHECK(model_load(write_file("name_json.gltf", with_image("\\u65e5\\u672c.png")), m));
    // A model must not make us open files elsewhere, least of all over the
    // network.
    CHECK(!model_load(write_file("name_absolute.gltf", with_image("//127.0.0.1/share/x.png")), m));
    CHECK(!model_load(write_file("name_drive.gltf", with_image("C:/x.png")), m));
    CHECK(!model_load(write_file("name_invalid.gltf", with_image("%FF%FE.png")), m));
    CHECK(model_load(write_file(fs::path(u8"\u65e5\u672c.gltf"), ok), m));

    if (g_failures == 0) std::printf("all model loader tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
