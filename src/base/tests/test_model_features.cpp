// Unit tests for what the glTF loader computes and for what it says it
// cannot do: tangents, texture transforms, vertex colours, material
// extensions, warnings. On small files written here, honest and hostile.
#include "base/load_warnings.h"
#include "base/log.h"
#include "base/mesh.h"
#include "base/tangents.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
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

static fs::path g_out;        // where the small files go
static std::string g_log;     // what the last load said

static bool close_to(glm::vec3 a, glm::vec3 b)
{
    return glm::length(a - b) < 1e-4f;
}

static size_t count_of(const std::string& text, const std::string& what)
{
    size_t n = 0;
    for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size())) ++n;
    return n;
}

static bool says(const std::string& what)
{
    return g_log.find(what) != std::string::npos;
}

// A file with one mesh, put together from parts.
struct File {
    std::string bin, views, accessors, attributes, primitives;
    std::string materials = "{}";
    std::string images = R"({"uri":"ldr_grid.png"})";
    std::string textures = R"({"source":0})";
    std::string top;      // more members of the whole
    int count = 0;

    int data(const void* bytes, size_t size, size_t n, const std::string& type, int component, bool normalized = false)
    {
        while (bin.size() % 4 != 0) bin += '\0';
        views += std::format("{}{{\"buffer\":0,\"byteOffset\":{},\"byteLength\":{}}}", count ? "," : "", bin.size(), size);
        accessors += std::format("{}{{\"bufferView\":{},\"componentType\":{},\"count\":{},\"type\":\"{}\"{}{}}}", count ? "," : "",
                                 count, component, n, type, normalized ? ",\"normalized\":true" : "",
                                 n < 1000 && type == "VEC3" ? ",\"min\":[-2,-2,-2],\"max\":[2,2,2]" : "");
        bin.append(static_cast<const char*>(bytes), size);
        return count++;
    }
    int floats(const std::vector<float>& v, int per_vertex)
    {
        const char* types[] = {"", "SCALAR", "VEC2", "VEC3", "VEC4"};
        return data(v.data(), v.size() * 4, v.size() / static_cast<size_t>(per_vertex), types[per_vertex], 5126);
    }
    File& attribute(const std::string& name, int accessor)
    {
        attributes += std::format("{}\"{}\":{}", attributes.empty() ? "" : ",", name, accessor);
        return *this;
    }
    // Ends a primitive with the attributes so far.
    File& primitive(const std::vector<uint32_t>& indices, int material = 0)
    {
        const int i = data(indices.data(), indices.size() * 4, indices.size(), "SCALAR", 5125);
        primitives += std::format("{}{{\"attributes\":{{{}}},\"indices\":{},\"material\":{}}}", primitives.empty() ? "" : ",",
                                  attributes, i, material);
        attributes.clear();
        return *this;
    }
    bool load(ModelData& m) const
    {
        std::ofstream(g_out / "ldr_file.bin", std::ios::binary) << bin;
        std::ofstream(g_out / "ldr_file.gltf", std::ios::binary)
            << "{\"asset\":{\"version\":\"2.0\"}," << top << "\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],"
            << "\"meshes\":[{\"name\":\"thing\",\"primitives\":[" << primitives << "]}],\"materials\":[" << materials << "],\"textures\":["
            << textures << "],\"images\":[" << images << "],\"buffers\":[{\"uri\":\"ldr_file.bin\",\"byteLength\":" << bin.size()
            << "}],\"bufferViews\":[" << views << "],\"accessors\":[" << accessors << "]}";
        log_open(g_out / "ldr_log.txt");
        const bool ok = model_load(g_out / "ldr_file.gltf", m);
        std::ifstream in(g_out / "ldr_log.txt", std::ios::binary);
        std::stringstream text;
        text << in.rdbuf();
        g_log = text.str();
        return ok;
    }
};

// A 1 m square facing +Z, lower left corner first, counter-clockwise.
static const std::vector<float> kSquare = {0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0};
static const std::vector<float> kUp = {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};
static const std::vector<float> kSquareUv = {0, 1, 1, 1, 1, 0, 0, 0};
static const std::vector<uint32_t> kSquareIndices = {0, 1, 2, 0, 2, 3};

static File square(const std::string& material)
{
    File f;
    f.materials = material;
    f.attribute("POSITION", f.floats(kSquare, 3)).attribute("NORMAL", f.floats(kUp, 3)).attribute("TEXCOORD_0", f.floats(kSquareUv, 2));
    f.primitive(kSquareIndices);
    return f;
}

static bool tangents_ok(const ModelData& m)
{
    for (const ModelVertex& v : m.vertices) {
        const glm::vec3 t(v.tangent);
        // Written so that NaN fails.
        if (!(std::abs(glm::length(t) - 1) < 1e-3f && std::abs(glm::dot(t, v.normal)) < 1e-3f && std::abs(v.tangent.w) == 1.0f)) return false;
    }
    return true;
}

static ModelVertex vertex(glm::vec3 p, float u, float v)
{
    return {.position = p, .u = u, .normal = {0, 0, 1}, .v = v, .tangent = {}};
}

static double seconds_since(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

static void test_tangents()
{
    uint64_t budget = kTangentBudget;
    {
        // A square: nothing to split, and both ways agree.
        std::vector<ModelVertex> v = {vertex({0, 0, 0}, 0, 1), vertex({1, 0, 0}, 1, 1), vertex({1, 1, 0}, 1, 0), vertex({0, 1, 0}, 0, 0)};
        std::vector<uint32_t> i = kSquareIndices;
        CHECK(tangents_mikktspace(v, i, budget) == TangentResult::Done);
        CHECK(v.size() == 4 && i == kSquareIndices);
        for (const ModelVertex& x : v) CHECK(close_to(x.tangent, {1, 0, 0}) && x.tangent.w == 1.0f);
        tangents_average(v, i);
        for (const ModelVertex& x : v) CHECK(close_to(x.tangent, {1, 0, 0}) && x.tangent.w == 1.0f);
    }
    {
        // Two squares side by side, the texture mirrored along the middle
        // edge: its two vertices need both tangents.
        std::vector<ModelVertex> v = {vertex({0, 0, 0}, 0, 1), vertex({1, 0, 0}, 1, 1), vertex({2, 0, 0}, 0, 1),
                                      vertex({0, 1, 0}, 0, 0), vertex({1, 1, 0}, 1, 0), vertex({2, 1, 0}, 0, 0)};
        const std::vector<ModelVertex> before = v;
        const std::vector<uint32_t> old = {0, 1, 4, 0, 4, 3, 1, 2, 5, 1, 5, 4};
        std::vector<uint32_t> i = old;
        CHECK(tangents_mikktspace(v, i, budget) == TangentResult::Done);
        CHECK(v.size() == 8 && i.size() == old.size());
        for (size_t k = 0; k < i.size() && v.size() == 8; ++k) {
            const ModelVertex &now = v[i[k]], &then = before[old[k]];
            CHECK(now.position == then.position && now.u == then.u && now.v == then.v);
            const float side = k < 6 ? 1.0f : -1.0f;
            CHECK(close_to(now.tangent, {side, 0, 0}) && now.tangent.w == side);
        }
    }
    {
        // Two triangles at the origin with angles of 90 and 45 degrees and u
        // running along (1, 0) and (1, -1). MikkTSpace weighs by angle.
        std::vector<ModelVertex> v = {vertex({0, 0, 0}, 0, 0), vertex({1, 0, 0}, 1, 0), vertex({0, 1, 0}, 0, -1), vertex({-1, 1, 0}, -1, 0)};
        std::vector<uint32_t> i = {0, 1, 2, 0, 2, 3};
        CHECK(tangents_mikktspace(v, i, budget) == TangentResult::Done);
        const float s = std::sqrt(0.5f);
        CHECK(v.size() == 4 && close_to(v[0].tangent, glm::normalize(glm::vec3(90 + 45 * s, -45 * s, 0))));
    }
    {
        // A sphere with zero-area triangles at its poles and a texture seam.
        const MeshData mesh = mesh_sphere(0.5f, 48, 24);
        std::vector<ModelVertex> v;
        for (const Vertex& x : mesh.vertices) v.push_back({.position = x.position, .u = x.uv.x, .normal = x.normal, .v = x.uv.y, .tangent = {}});
        std::vector<uint32_t> i(mesh.indices.begin(), mesh.indices.end());
        const size_t before = v.size();
        CHECK(tangents_mikktspace(v, i, budget) == TangentResult::Done);
        CHECK(v.size() == before);
    }
    {
        // Nothing to go by.
        std::vector<ModelVertex> v = {vertex({0, 0, 0}, 0, 0), vertex({1, 0, 0}, 0, 0), vertex({0, 1, 0}, 0, 0)};
        std::vector<uint32_t> i = {0, 1, 2};
        CHECK(tangents_mikktspace(v, i, budget) == TangentResult::NoTextureCoordinates);
        i = {0, 0, 1, 2, 2, 2};
        CHECK(tangents_mikktspace(v, i, budget) == TangentResult::NoTextureCoordinates);
        i.clear();
        CHECK(tangents_mikktspace(v, i, budget) == TangentResult::NoTextureCoordinates);
        // A vertex without a triangle still gets a tangent.
        v = {vertex({0, 0, 0}, 0, 0), vertex({1, 0, 0}, 1, 0), vertex({0, 1, 0}, 0, 1), vertex({5, 5, 5}, 0, 0)};
        i = {0, 1, 2};
        CHECK(tangents_mikktspace(v, i, budget) == TangentResult::Done);
        CHECK(std::abs(glm::length(glm::vec3(v[3].tangent)) - 1) < 1e-3f);
    }

    // Files made to keep it busy: refused, quickly, nothing changed.
    const auto refused = [](std::vector<ModelVertex> v, std::vector<uint32_t> i) {
        const auto start = std::chrono::steady_clock::now();
        const size_t vertices = v.size();
        const std::vector<uint32_t> before = i;
        uint64_t own_budget = kTangentBudget;
        CHECK(tangents_mikktspace(v, i, own_budget) == TangentResult::TooExpensive);
        CHECK(v.size() == vertices && i == before && own_budget == kTangentBudget);
        CHECK(seconds_since(start) < 10);
    };
    {
        // The same triangle 300 000 times.
        std::vector<uint32_t> i;
        for (int k = 0; k < 300000; ++k) i.insert(i.end(), {0, 1, 2});
        refused({vertex({0, 0, 0}, 0, 0), vertex({1, 0, 0}, 1, 0), vertex({0, 1, 0}, 0, 1)}, i);
    }
    {
        // A fan of 100 000 triangles round one point: deep recursion.
        std::vector<ModelVertex> v = {vertex({0, 0, 0}, 0, 0)};
        std::vector<uint32_t> i;
        for (uint32_t k = 0; k <= 100000; ++k) {
            const float a = static_cast<float>(k) * 6e-5f;
            v.push_back(vertex({std::cos(a), std::sin(a), 0}, std::cos(a), std::sin(a)));
            if (k > 0) i.insert(i.end(), {0, k, k + 1});
        }
        refused(v, i);
    }
    {
        // 200 000 different points that all lie within one step of a float
        // in x: it cannot halve them and compares each with each.
        std::vector<ModelVertex> v;
        std::vector<uint32_t> i;
        for (uint32_t k = 0; k < 199998; ++k) {
            v.push_back(vertex({k % 2 ? 1e6f : 1000000.0625f, static_cast<float>(k) * 1e-7f, 0}, static_cast<float>(k % 7), static_cast<float>(k % 3)));
            i.push_back(k);
        }
        refused(v, i);
    }
    {
        // The budget is used up by honest work, too.
        std::vector<ModelVertex> v = {vertex({0, 0, 0}, 0, 0), vertex({1, 0, 0}, 1, 0), vertex({0, 1, 0}, 0, 1)};
        std::vector<uint32_t> i = {0, 1, 2};
        uint64_t small = 5;   // one triangle costs 3
        CHECK(tangents_mikktspace(v, i, small) == TangentResult::Done && small == 2);
        CHECK(tangents_mikktspace(v, i, small) == TangentResult::TooExpensive && small == 2);
    }
    // Directions that are none.
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    for (const glm::vec3 t : {glm::vec3(0), glm::vec3(0, 0, 3), glm::vec3(inf, 0, 0), glm::vec3(nan, 1, 0), glm::vec3(1e-30f, 0, 0), glm::vec3(3e38f, 3e38f, 0)}) {
        const glm::vec3 u = usable_tangent({0, 0, 1}, t);
        CHECK(std::abs(glm::length(u) - 1) < 1e-5f && std::abs(u.z) < 1e-5f);
    }
}

static const std::string kNormalMap = R"({"name":"bumpy","normalTexture":{"index":0}})";

static void test_tangents_in_files()
{
    ModelData m;
    // The mirrored pair of squares as a file. Without a normal map the
    // vertices stay as they are.
    for (const bool normal_map : {true, false}) {
        File f;
        f.materials = normal_map ? kNormalMap : "{}";
        f.attribute("POSITION", f.floats({0, 0, 0, 1, 0, 0, 2, 0, 0, 0, 1, 0, 1, 1, 0, 2, 1, 0}, 3));
        f.attribute("NORMAL", f.floats({0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1}, 3));
        f.attribute("TEXCOORD_0", f.floats({0, 1, 1, 1, 0, 1, 0, 0, 1, 0, 0, 0}, 2));
        f.primitive({0, 1, 4, 0, 4, 3, 1, 2, 5, 1, 5, 4});
        CHECK(f.load(m) && tangents_ok(m));
        CHECK(m.vertices.size() == (normal_map ? 8u : 6u));
        if (!m.primitives.empty()) CHECK(m.primitives[0].vertex_count == m.vertices.size());
        CHECK(!says("[warn]"));
    }
    // A normal map but no texture coordinates.
    File bare;
    bare.materials = kNormalMap;
    bare.attribute("POSITION", bare.floats(kSquare, 3)).primitive(kSquareIndices);
    CHECK(bare.load(m) && tangents_ok(m));
    CHECK(says("lacks the texture coordinates") && says("'thing'"));
    // Only triangles without an area; and coordinates as large as we allow.
    File flat;
    flat.materials = kNormalMap;
    flat.attribute("POSITION", flat.floats(kSquare, 3)).attribute("TEXCOORD_0", flat.floats(kSquareUv, 2)).primitive({0, 0, 1, 2, 2, 2});
    CHECK(flat.load(m) && tangents_ok(m) && m.zero_area_triangles == 2);
    File large;
    large.materials = kNormalMap;
    large.attribute("POSITION", large.floats({-1e9f, -1e9f, 0, 1e9f, -1e9f, 0, 1e9f, 1e9f, 0, -1e9f, 1e9f, 0}, 3));
    large.attribute("NORMAL", large.floats(kUp, 3)).attribute("TEXCOORD_0", large.floats({-1e9f, 1e9f, 1e9f, 1e9f, 1e9f, -1e9f, -1e9f, -1e9f}, 2));
    large.primitive(kSquareIndices);
    CHECK(large.load(m) && tangents_ok(m));
    // Too crowded: a warning, and tangents all the same.
    File crowd;
    crowd.materials = kNormalMap;
    crowd.attribute("POSITION", crowd.floats(kSquare, 3)).attribute("NORMAL", crowd.floats(kUp, 3)).attribute("TEXCOORD_0", crowd.floats(kSquareUv, 2));
    std::vector<uint32_t> many;
    for (int k = 0; k < 5000; ++k) many.insert(many.end(), kSquareIndices.begin(), kSquareIndices.end());
    crowd.primitive(many);
    CHECK(crowd.load(m) && tangents_ok(m) && says("too many triangles meet"));
    if (!m.vertices.empty()) CHECK(close_to(m.vertices[0].tangent, {1, 0, 0}));
}

static bool has_uv(const ModelData& m, size_t i, float u, float v)
{
    return i < m.vertices.size() && std::abs(m.vertices[i].u - u) < 1e-5f && std::abs(m.vertices[i].v - v) < 1e-5f;
}

static std::string textured(const std::string& transform, const std::string& more = "")
{
    return R"({"name":"moved","pbrMetallicRoughness":{"baseColorTexture":{"index":0,"extensions":{"KHR_texture_transform":)" + transform +
           "}}" + more + "}}";
}

static void test_texture_coordinates()
{
    ModelData m;
    // The example of the extension's description: the lower left quarter of
    // the picture, turned.
    CHECK(square(textured(R"({"offset":[0,1],"rotation":1.57079632679,"scale":[0.5,0.5]})")).load(m));
    CHECK(has_uv(m, 0, 0.5f, 1.0f) && has_uv(m, 1, 0.5f, 0.5f) && has_uv(m, 2, 0, 0.5f) && has_uv(m, 3, 0, 1));
    CHECK(!says("[warn]"));
    // Turned by 30 degrees and stretched unevenly: scale comes first.
    CHECK(square(textured(R"({"offset":[0.1,0.2],"rotation":0.52359877559,"scale":[2,3]})")).load(m));
    const float c = std::cos(0.52359877559f), s = 0.5f;
    CHECK(has_uv(m, 3, 0.1f, 0.2f) && has_uv(m, 2, 0.1f + 2 * c, 0.2f - 2 * s) && has_uv(m, 0, 0.1f + 3 * s, 0.2f + 3 * c));

    // Tangents follow the moved coordinates.
    const std::string half_turn = R"("extensions":{"KHR_texture_transform":{"rotation":3.14159265359}})";
    CHECK(square(R"({"normalTexture":{"index":0,)" + half_turn + "}}").load(m));
    if (!m.vertices.empty()) CHECK(close_to(m.vertices[0].tangent, {-1, 0, 0}) && m.vertices[0].tangent.w == 1.0f);
    CHECK(m.materials[0].tex_normal >= 0);

    // The second set, chosen by the texture or by the transform.
    const auto second_set = [](const std::string& material) {
        File f;
        f.materials = material;
        f.attribute("POSITION", f.floats(kSquare, 3)).attribute("TEXCOORD_0", f.floats(kSquareUv, 2));
        f.attribute("NORMAL", f.floats(kUp, 3)).attribute("TEXCOORD_1", f.floats({5, 6, 7, 8, 9, 10, 11, 12}, 2));
        f.primitive(kSquareIndices);
        return f;
    };
    CHECK(second_set(R"({"pbrMetallicRoughness":{"baseColorTexture":{"index":0,"texCoord":1}}})").load(m) && has_uv(m, 0, 5, 6) && has_uv(m, 3, 11, 12));
    CHECK(!says("[warn]"));
    CHECK(second_set(textured(R"({"texCoord":1,"scale":[2,1]})")).load(m) && has_uv(m, 1, 14, 8));
    CHECK(second_set(R"({"pbrMetallicRoughness":{"baseColorTexture":{"index":0,"texCoord":1,"extensions":{"KHR_texture_transform":{"texCoord":0}}}}})").load(m) && has_uv(m, 0, 0, 1));

    // The same mapping for all: nothing lost.
    const std::string moved = R"("extensions":{"KHR_texture_transform":{"scale":[2,2]}})";
    CHECK(square(textured(R"({"scale":[2,2]})", R"(,"metallicRoughnessTexture":{"index":0,)" + moved + "}")).load(m));
    CHECK(m.materials[0].tex_base_color >= 0 && m.materials[0].tex_metal_rough >= 0 && !says("[warn]"));

    // Different ones: the first texture wins, the others go, and we say so.
    const std::string mixed = R"({"name":"mixed","emissiveFactor":[1,1,1],"pbrMetallicRoughness":{"baseColorTexture":{"index":0},
"metallicRoughnessTexture":{"index":0,)" + moved + R"(}},"normalTexture":{"index":0,"scale":0.5,)" + moved + R"(},"emissiveTexture":{"index":0,"texCoord":1},
"occlusionTexture":{"index":0,"strength":0.5,"texCoord":1}})";
    CHECK(second_set(mixed).load(m) && has_uv(m, 0, 0, 1));
    const MaterialData& left = m.materials[0];
    CHECK(left.tex_base_color >= 0 && left.tex_metal_rough < 0 && left.tex_normal < 0 && left.tex_emissive < 0 && left.tex_occlusion < 0);
    CHECK(left.metallic == 0.0f && left.emissive == glm::vec3(0) && left.normal_scale == 1.0f && left.occlusion_strength == 1.0f);
    CHECK(count_of(g_log, "left out (mixed)") == 0 && count_of(g_log, "left out ('mixed')") == 4 && m.textures.size() == 1);
    // If the file insists, it is refused; if it could be shown, not.
    File insists = second_set(mixed);
    insists.top = R"("extensionsRequired":["KHR_texture_transform"],"extensionsUsed":["KHR_texture_transform"],)";
    CHECK(!insists.load(m) && says("KHR_texture_transform in a way"));
    insists.materials = textured(R"({"scale":[2,2]})");
    CHECK(insists.load(m));

    // Hostile: sets that are not there, numbers that are none.
    for (const char* set : {"7", "-1", "2147483647", "99999999999999"}) {
        CHECK(square(std::string(R"({"pbrMetallicRoughness":{"baseColorTexture":{"index":0,"texCoord":)") + set + "}}}").load(m));
        CHECK(says("lacks the texture coordinates") && has_uv(m, 0, 0, 0));
    }
    CHECK(!square(textured(R"({"offset":[1e999,0]})")).load(m));
    CHECK(!square(textured(R"({"scale":[1e30,1]})")).load(m));
    CHECK(!square(textured(R"({"rotation":1e999})")).load(m) && says("moved impossibly far"));
    CHECK(square(textured(R"({"rotation":1e30})")).load(m) && square(textured(R"({"scale":[0,0]})")).load(m) && tangents_ok(m));
    CHECK(square(R"({"normalTexture":{"index":0,"extensions":{"KHR_texture_transform":{"scale":[0,0]}}}})").load(m) && tangents_ok(m));
}

static void test_vertex_colours()
{
    ModelData m;
    const auto coloured = [](const std::string& material, const auto& add_colour) {
        File f;
        f.materials = material;
        f.attribute("POSITION", f.floats(kSquare, 3)).attribute("NORMAL", f.floats(kUp, 3));
        f.attribute("COLOR_0", add_colour(f)).primitive(kSquareIndices);
        return f;
    };
    const auto floats = [](std::vector<float> v, int n) { return [=](File& f) { return f.floats(v, n); }; };
    const std::string grey = R"({"name":"grey","pbrMetallicRoughness":{"baseColorFactor":[0.5,0.5,0.5,0.8]}})";

    // The same everywhere: in the material. The file's own stays as it was.
    CHECK(coloured(grey, floats({1, 0.5f, 0, 1, 0.5f, 0, 1, 0.5f, 0, 1, 0.5f, 0}, 3)).load(m) && !says("[warn]"));
    CHECK(m.materials.size() == 3 && m.primitives[0].material == 2);
    if (m.materials.size() == 3) {
        CHECK(glm::length(m.materials[2].base_color - glm::vec4(0.5f, 0.25f, 0, 0.8f)) < 1e-5f);
        CHECK(m.materials[0].base_color == glm::vec4(0.5f, 0.5f, 0.5f, 0.8f));
    }
    // Bytes with an alpha.
    const uint8_t bytes[16] = {51, 102, 255, 51, 51, 102, 255, 51, 51, 102, 255, 51, 51, 102, 255, 51};
    CHECK(coloured("{}", [&](File& f) { return f.data(bytes, 16, 4, "VEC4", 5121, true); }).load(m) && m.materials.size() == 3);
    if (m.materials.size() == 3) CHECK(glm::length(m.materials[2].base_color - glm::vec4(0.2f, 0.4f, 1, 0.2f)) < 1e-5f);
    // White changes nothing. Out of range is brought back into it.
    CHECK(coloured(grey, floats(std::vector<float>(12, 1.0f), 3)).load(m) && m.materials.size() == 2 && m.primitives[0].material == 0);
    CHECK(coloured(grey, floats(std::vector<float>(12, 1e8f), 3)).load(m) && m.materials.size() == 2);
    // An unlit material carries its colour elsewhere.
    CHECK(coloured(R"({"extensions":{"KHR_materials_unlit":{}}})", floats({1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0}, 3)).load(m) && m.materials.size() == 3);
    if (m.materials.size() == 3) CHECK(m.materials[2].emissive == glm::vec3(1, 0, 0) && glm::vec3(m.materials[2].base_color) == glm::vec3(0));

    // Three parts, two of one colour: one copy of the material for these.
    File parts;
    parts.materials = grey;
    for (const float red : {0.25f, 0.75f, 0.25f}) {
        parts.attribute("POSITION", parts.floats(kSquare, 3)).attribute("COLOR_0", parts.floats({red, 0, 0, red, 0, 0, red, 0, 0, red, 0, 0}, 3));
        parts.primitive(kSquareIndices);
    }
    CHECK(parts.load(m) && m.materials.size() == 4 && m.primitives[0].material == m.primitives[2].material && m.primitives[1].material == 3);

    // Different within the part, in the last vertex only: ignored, and said.
    CHECK(coloured(grey, floats({1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0.5f}, 3)).load(m) && m.materials.size() == 2 && m.primitives[0].material == 0);
    CHECK(says("vertex colours that differ") && says("'thing'"));
    // Hostile.
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(!coloured(grey, floats(std::vector<float>(12, inf), 3)).load(m));
    CHECK(!coloured(grey, floats(std::vector<float>(12, nan), 3)).load(m));
    CHECK(!coloured(grey, floats({1, 1, 1, 1}, 1)).load(m));             // one number is no colour
    CHECK(!coloured(grey, floats({1, 1, 1, 1, 1, 1}, 3)).load(m));       // two colours for four vertices
}

static void test_material_extensions()
{
    ModelData m;
    const auto with = [](const std::string& extension, const std::string& values, bool required, const std::string& metallic = "0") {
        File f = square(R"({"name":"special","pbrMetallicRoughness":{"metallicFactor":)" + metallic + R"(},"extensions":{")" + extension + "\":" + values + "}}");
        f.top = R"("extensionsUsed":[")" + extension + R"("],)" + (required ? R"("extensionsRequired":[")" + extension + R"("],)" : "");
        return f;
    };
    struct Case {
        const char *extension, *neutral, *visible;
        bool on_metal;   // changes a metal, too
    };
    const Case cases[] = {
        {"KHR_materials_ior", R"({"ior":1.5})", R"({"ior":1.33})", false},
        {"KHR_materials_specular", R"({"specularFactor":1,"specularColorFactor":[1,1,1]})", R"({"specularFactor":0.5})", false},
        {"KHR_materials_specular", "{}", R"({"specularColorFactor":[1,0.5,1]})", false},
        {"KHR_materials_specular", "{}", R"({"specularTexture":{"index":0}})", false},
        {"KHR_materials_clearcoat", R"({"clearcoatRoughnessFactor":0.5})", R"({"clearcoatFactor":1})", true},
        {"KHR_materials_transmission", R"({"transmissionFactor":0})", R"({"transmissionFactor":0.9})", false},
        {"KHR_materials_diffuse_transmission", "{}", R"({"diffuseTransmissionFactor":0.5})", false},
        {"KHR_materials_volume", R"({"thicknessFactor":0})", R"({"thicknessFactor":1})", false},
        {"KHR_materials_sheen", "{}", R"({"sheenColorFactor":[0,0,1]})", true},
        {"KHR_materials_iridescence", "{}", R"({"iridescenceFactor":1})", true},
        {"KHR_materials_anisotropy", "{}", R"({"anisotropyStrength":0.7})", true},
        {"KHR_materials_dispersion", "{}", R"({"dispersion":0.1})", true},
    };
    for (const Case& c : cases) {
        const std::string warning = std::string(c.extension) + " is not supported";
        const bool quiet = with(c.extension, c.neutral, true).load(m) && !says("[warn]");
        const bool warned = with(c.extension, c.visible, false).load(m) && count_of(g_log, warning) == 1 && says("('special')");
        const bool refused = !with(c.extension, c.visible, true).load(m) && says("in a way that is not supported");
        const bool metal = with(c.extension, c.visible, false, "1").load(m) && says(warning) == c.on_metal;
        if (!(quiet && warned && refused && metal)) {
            std::printf("FAIL %s: neutral %d, warned %d, refused %d, metal %d\n", c.extension, quiet, warned, refused, metal);
            ++g_failures;
        }
    }
    // The old way to describe a surface: fine when the new one is there too.
    const std::string old_way = R"("extensions":{"KHR_materials_pbrSpecularGlossiness":{"glossinessFactor":0.5}}})";
    CHECK(square("{" + old_way).load(m) && says("pbrSpecularGlossiness is not supported"));
    CHECK(square(R"({"pbrMetallicRoughness":{},)" + old_way).load(m) && !says("[warn]"));

    CHECK(with("KHR_materials_emissive_strength", R"({"emissiveStrength":5},"KHR_materials_ior":{"ior":1.5})", true).load(m) && !says("[warn]"));
    CHECK(square(R"({"emissiveFactor":[1,0.5,0],"extensions":{"KHR_materials_emissive_strength":{"emissiveStrength":4}}})").load(m));
    CHECK(m.materials[0].emissive == glm::vec3(4, 2, 0));

    // Unlit: black, glowing in its own colour; holes stay holes.
    CHECK(square(R"({"name":"sign","alphaMode":"MASK","pbrMetallicRoughness":{"baseColorFactor":[0.2,0.4,0.6,0.9],"baseColorTexture":{"index":0},"metallicFactor":0},
"normalTexture":{"index":0},"emissiveFactor":[1,1,1],"extensions":{"KHR_materials_unlit":{}}})").load(m));
    const MaterialData& sign = m.materials[0];
    CHECK(close_to(sign.emissive, {0.2f, 0.4f, 0.6f}) && sign.base_color == glm::vec4(0, 0, 0, 0.9f) && sign.metallic == 1.0f);
    CHECK(sign.tex_emissive == sign.tex_base_color && sign.tex_emissive >= 0 && sign.tex_normal < 0 && sign.alpha_mask);
    CHECK(says("KHR_materials_unlit is drawn as") && says("'sign'"));

    // Hostile.
    CHECK(!square(R"({"emissiveFactor":[1,1,1],"extensions":{"KHR_materials_emissive_strength":{"emissiveStrength":1e999}}})").load(m) && says("impossible value"));
    CHECK(!square(R"({"pbrMetallicRoughness":{"baseColorFactor":[1e999,0,0,1]}})").load(m));
    CHECK(with("KHR_materials_ior", R"({"ior":1e999})", false).load(m) && says("KHR_materials_ior"));
    CHECK(!square(R"({"extensions":{"KHR_materials_clearcoat":{"clearcoatTexture":{"index":99}}}})").load(m));
    // Extensions we know nothing about.
    File unknown = square("{}");
    unknown.top = R"("extensionsUsed":["EXT_something"],"animations":[],)";
    CHECK(unknown.load(m) && says("extension is not supported and ignored ('EXT_something')"));
}

static void test_warnings()
{
    ModelData m;
    // Ten thousand odd materials: one line, with the number.
    std::string materials;
    for (int i = 0; i < 10000; ++i) materials += std::format("{}{{\"name\":\"glass {}\",\"alphaMode\":\"BLEND\"}}", i ? "," : "", i);
    CHECK(square(materials).load(m) && count_of(g_log, "[warn]") == 1);
    CHECK(says("(10000 times: 'glass 0', 'glass 1', 'glass 2', ...)"));
    // The next file starts from nothing.
    CHECK(square("{}").load(m) && !says("[warn]"));
    // Names that would break the log.
    CHECK(square("{\"name\":\"a\x1b[31m\x01" "b\",\"alphaMode\":\"BLEND\"}").load(m) && says("('a?[31m?b')"));
    CHECK(square("{\"name\":\"" + std::string(1000000, 'x') + "\",\"alphaMode\":\"BLEND\"}").load(m) && says("xxx...')") && g_log.size() < 2000);
    std::string accents;
    for (int i = 0; i < 100; ++i) accents += "\xE6\x97\xA5";
    CHECK(printable(accents.c_str()).size() == 78 + 3 && printable(nullptr).empty() && printable("ok") == "ok");
    // Many missing pictures: the first ones say enough.
    File missing = square("{}");
    missing.materials = missing.images = missing.textures = "";
    for (int i = 0; i < 500; ++i) {
        const char* comma = i ? "," : "";
        missing.images += std::format("{}{{\"uri\":\"ldr_missing_{}.png\"}}", comma, i);
        missing.textures += std::format("{}{{\"source\":{}}}", comma, i);
        missing.materials += std::format("{}{{\"normalTexture\":{{\"index\":{}}}}}", comma, i);
    }
    CHECK(!missing.load(m) && count_of(g_log, "[error]") >= 2 && count_of(g_log, "[error]") <= 33);
}

static void test_pictures_and_areas()
{
    ModelData m;
    // One picture as a colour and as data, and listed under two numbers.
    File f = square(R"({"pbrMetallicRoughness":{"baseColorTexture":{"index":0},"metallicRoughnessTexture":{"index":0}},"emissiveTexture":{"index":1}})");
    f.images = R"({"uri":"ldr_grid.png"},{"uri":"ldr_grid.png"})";
    f.textures = R"({"source":0},{"source":1})";
    CHECK(f.load(m) && m.textures.size() == 2);
    if (m.textures.size() == 2) {
        const TextureData &colour = m.textures[0], &plain = m.textures[1];
        CHECK(colour.srgb && !plain.srgb && colour.width > 0 && colour.width == plain.width && colour.height == plain.height);
        CHECK(colour.rgba == plain.rgba && colour.rgba.size() == size_t{colour.width} * colour.height * 4);
        CHECK(m.materials[0].tex_emissive == m.materials[0].tex_base_color);
    }

    // Two corners in one place, three on a line, and a thin but real one.
    File areas;
    areas.attribute("POSITION", areas.floats({0, 0, 0, 1, 0, 0, 0.3f, 0, 0, 1, 0, 0, 0.5f, 1e-4f, 0}, 3));
    areas.attribute("NORMAL", areas.floats({0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1}, 3));
    areas.primitive({0, 1, 3, 0, 1, 2, 0, 1, 1, 0, 1, 4});
    CHECK(areas.load(m) && m.zero_area_triangles == 3 && m.indices.size() == 12);
    CHECK(says("3 triangles have no area"));
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::printf("usage: test_model_features <folder for temporary files>\n");
        return 2;
    }
    g_out = argv[1];
    fs::create_directories(g_out);
    fs::copy_file(fs::path(VKPLAY_SOURCE_ASSETS) / "textures" / "uv_grid.png", g_out / "ldr_grid.png", fs::copy_options::overwrite_existing);
    test_tangents();
    test_tangents_in_files();
    test_texture_coordinates();
    test_vertex_colours();
    test_material_extensions();
    test_warnings();
    test_pictures_and_areas();
    if (g_failures == 0) std::printf("all model feature tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
