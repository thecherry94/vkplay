// Packing the scene's data and reading it back: by the C++ code, and by the
// shaders' own code (translated to C++). And that damaged data is refused
// before a shader can follow a wrong number out of a buffer.
#include "base/compact_triangles.h"
#include "base/mesh_order.h"
#include "base/model.h"
#include "base/tests/test_accel_scenes.h"

#include <array>
#include <filesystem>
#include <map>
#include <random>

struct CpuGroups {
    uint32_t first[3], end[3];
};
extern "C" void read_scene(CpuGroups* groups, void* entry_parameters, void* globals);

namespace {

void expect(const char* what, const std::string& got, const char* want)
{
    if (got.find(want) != std::string::npos) return;
    std::printf("FAIL %s: expected '%s', got '%s'\n", what, want, got.c_str());
    ++g_failures;
}

double angle(glm::vec3 a, glm::vec3 b)   // degrees
{
    return glm::degrees(2 * std::asin(glm::length(glm::dvec3(glm::normalize(a)) - glm::dvec3(glm::normalize(b))) / 2));
}

// The G-buffer stores normals with the same number of bits, rounded less
// carefully: about 0.004 degrees off at worst. So the vertices may not be
// worse than that. Tangents have half the steps in one direction.
void normals()
{
    std::mt19937 random(1);
    std::normal_distribution<float> gauss;
    double normal = 0, tangent = 0;
    std::vector<glm::vec3> all = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    for (const glm::vec3& axis : all) CHECK(octahedral_decode(glm::vec2(octahedral_nearest(axis, glm::ivec2(32767))) / 32767.0f) == axis);
    for (int i = 0; i < 300'000; ++i) all.push_back(glm::normalize(glm::vec3(gauss(random), gauss(random), gauss(random))));
    for (const glm::vec3& n : all) {
        normal = std::max(normal, angle(n, octahedral_decode(glm::vec2(octahedral_nearest(n, {32767, 32767})) / 32767.0f)));
        tangent = std::max(tangent, angle(n, octahedral_decode(glm::vec2(octahedral_nearest(n, {32767, 16383})) / glm::vec2(32767, 16383))));
    }
    std::printf("largest error of a normal %.5f degrees, of a tangent %.5f degrees\n", normal, tangent);
    CHECK(normal < 0.003);
    CHECK(tangent < 0.006);
}

ModelData one_triangle(glm::vec2 a, glm::vec2 b, glm::vec2 c, uint32_t texture_size)
{
    ModelData m;
    for (glm::vec2 uv : {a, b, c}) {
        ModelVertex v = {};
        v.position = {uv.x, uv.y, 0};
        v.normal = {0, 0, 1};
        v.tangent = {1, 0, 0, -1};
        v.u = uv.x;
        v.v = uv.y;
        m.vertices.push_back(v);
    }
    m.indices = {0, 1, 2};
    m.textures.push_back({.width = texture_size, .height = texture_size});
    MaterialData material;
    material.tex_base_color = 0;
    m.materials.push_back(material);
    Primitive p = {};
    p.index_count = 3;
    p.vertex_count = 3;
    m.primitives.push_back(p);
    m.instances.push_back({0, glm::mat4(1.0f)});
    return m;
}

void texture_coordinates()
{
    const auto packed_uv = [](const ModelData& m, uint32_t i, PackedPart& part) {
        PackedVertices packed;
        CHECK(vertices_pack(m, packed));
        CHECK(vertices_problem(m, packed).empty());
        part = packed.parts[0];
        const ModelVertex v = vertex_unpack(packed, m.primitives[0], part, i);
        return glm::vec2(v.u, v.v);
    };
    PackedPart part;
    // Corners and halves of tiles come out exactly.
    const ModelData tile = one_triangle({0, 0}, {1, 0.5f}, {0.25f, 1}, 1024);
    CHECK(packed_uv(tile, 0, part) == glm::vec2(0, 0));
    CHECK(packed_uv(tile, 1, part) == glm::vec2(1, 0.5f));
    CHECK(packed_uv(tile, 2, part) == glm::vec2(0.25f, 1));
    CHECK(!part.wide_uv);
    // One value everywhere: a step of 0.
    CHECK(packed_uv(one_triangle({0.3f, -7}, {0.3f, -7}, {0.3f, -7}, 1024), 2, part) == glm::vec2(0.3f, -7));
    // Many repeats of a large texture: 16 bits are not enough, and it notices.
    const ModelData far_away = one_triangle({-40.123f, 3}, {60.7f, 5}, {1.0f / 3, 77}, 4096);
    CHECK(packed_uv(far_away, 0, part) == glm::vec2(-40.123f, 3));
    CHECK(part.wide_uv);
    // The same repeats of a small one are fine.
    const glm::vec2 near_enough = packed_uv(one_triangle({-40.123f, 3}, {60.7f, 5}, {1.0f / 3, 77}, 32), 2, part);
    CHECK(!part.wide_uv);
    CHECK(std::abs(near_enough.x - 1.0f / 3) * 32 <= kMaxUvError);
}

struct Read {
    glm::vec4 position_u, normal_v, tangent, uv_flags;
};
struct ReadMaterial {
    glm::vec4 base_color, emissive_metallic, params, textures, more;
};

// What the shaders make of it.
void shader_reads_the_same(const char* name, const ModelData& data)
{
    PackedVertices packed;
    CHECK(vertices_pack(data, packed));
    std::vector<uint32_t> numbers;
    for (size_t i = 0; i < data.textures.size(); ++i) numbers.push_back(static_cast<uint32_t>(i + 1));
    const std::vector<GpuMaterial> materials = gpu_materials(data, numbers);
    std::vector<GpuInstance> instances;
    for (const Instance& i : data.instances) instances.push_back(gpu_instance(data, packed, i));
    expect(name, scene_data_problem(data, packed, materials, instances, static_cast<uint32_t>(numbers.size() + 1)) + ".", ".");
    CHECK(scene_data_problem(data, packed, materials, instances, static_cast<uint32_t>(numbers.size() + 1)).empty());

    std::vector<uint32_t> corners;
    for (uint32_t i = 0; i < instances.size(); ++i) {
        for (uint32_t k = 0; k < data.primitives[data.instances[i].primitive].index_count; ++k) corners.insert(corners.end(), {i, k});
    }
    std::vector<Read> reads(corners.size() / 2);
    std::vector<ReadMaterial> read_materials(materials.size());
    std::vector<glm::vec4> normal_rows(instances.size() * 3);
    struct {
        const uint32_t* vertices;
        const uint32_t* indices;
        const GpuInstance* instances;
        const GpuMaterial* materials;
        const uint32_t* corners;
        Read* reads;
        ReadMaterial* read_materials;
        glm::vec4* normals;
        uint32_t corner_count, material_count, instance_count;
    } push = {packed.words.data(), data.indices.data(), instances.data(), materials.data(), corners.data(), reads.data(),
              read_materials.data(), normal_rows.data(), static_cast<uint32_t>(reads.size()),
              static_cast<uint32_t>(materials.size()), static_cast<uint32_t>(instances.size())};
    void* globals[] = {&push};
    CpuGroups groups = {{0, 0, 0}, {1, 1, 1}};
    read_scene(&groups, nullptr, globals);

    size_t wrong = 0;
    for (size_t i = 0; i < reads.size(); ++i) {
        const Instance& instance = data.instances[corners[2 * i]];
        const Primitive& p = data.primitives[instance.primitive];
        const uint32_t number = data.indices[p.first_index + corners[2 * i + 1]];
        const ModelVertex& was = data.vertices[p.first_vertex + number];
        const ModelVertex want = vertex_unpack(packed, p, packed.parts[instance.primitive], number);
        const Read& r = reads[i];
        const MaterialData& material = data.materials[p.material];
        const uint32_t flags = static_cast<uint32_t>(r.uv_flags.z);
        const bool same = glm::vec3(r.position_u) == was.position && r.position_u.w == want.u && r.normal_v.w == want.v &&
                          angle(r.normal_v, was.normal) < 0.003 && angle(r.tangent, was.tangent) < 0.006 &&
                          r.tangent.w == (was.tangent.w < 0 ? -1.0f : 1.0f) && r.uv_flags.x == want.u && r.uv_flags.y == want.v &&
                          ((flags & kInstanceMasked) != 0) == material.alpha_mask &&
                          ((flags & kInstanceDoubleSided) != 0) == material.double_sided;
        wrong += !same;
    }
    if (wrong > 0 || reads.empty()) {
        std::printf("FAIL %s: the shader reads %zu of %zu corners wrongly\n", name, wrong, reads.size());
        ++g_failures;
    }

    const auto close = [](float a, float b) { return std::abs(a - b) <= std::abs(b) / 1024 + 1e-6f; };   // half floats
    for (size_t i = 0; i < materials.size(); ++i) {
        const MaterialData& m = data.materials[i];
        const ReadMaterial& r = read_materials[i];
        for (int c = 0; c < 3; ++c) {
            CHECK(close(r.base_color[c], m.base_color[c]));
            CHECK(close(r.emissive_metallic[c], m.emissive[c]));
        }
        CHECK(close(r.emissive_metallic.w, m.metallic));
        CHECK(close(r.params.x, m.roughness));
        CHECK(close(r.params.y, m.normal_scale));
        CHECK(close(r.params.z, m.occlusion_strength));
        CHECK(close(r.params.w * m.base_color.a, m.alpha_mask ? m.alpha_cutoff : 0.0f));
        const int textures[] = {m.tex_base_color, m.tex_metal_rough, m.tex_normal, m.tex_occlusion};
        for (int t = 0; t < 4; ++t) CHECK(r.textures[t] == static_cast<float>(textures[t] + 1));
        CHECK(r.more.x == static_cast<float>(m.tex_emissive + 1));
        CHECK(r.more.y == static_cast<float>(pack_texture_sizes(data, m)));
    }

    // Normals stay upright on their surface under every transform: the turned
    // normal is at right angles to two turned directions within the surface.
    for (size_t i = 0; i < instances.size(); ++i) {
        const glm::mat3 world(data.instances[i].world);
        const glm::vec3 n = glm::normalize(glm::vec3(0.3f, -0.5f, 0.8f));
        const glm::vec3 a = glm::normalize(glm::cross(n, glm::vec3(1, 0, 0))), b = glm::cross(n, a);
        glm::vec3 turned;
        for (int k = 0; k < 3; ++k) turned[k] = glm::dot(glm::vec3(normal_rows[3 * i + k]), n);
        const float size = glm::length(turned);
        if (size < 1e-12f) continue;                         // flattened edge on
        turned /= size;
        for (const glm::vec3& along : {world * a, world * b}) CHECK(std::abs(glm::dot(turned, along)) < 1e-4f);
        // And they stay on the same side as the vector n itself is carried to.
        if (std::abs(glm::determinant(world)) > 1e-9f) CHECK(glm::dot(turned, world * n) > 0);
    }
}

void refuses_damage(const ModelData& good)
{
    PackedVertices packed;
    CHECK(vertices_pack(good, packed));
    const std::vector<uint32_t> numbers(good.textures.size(), 1);
    const std::vector<GpuMaterial> materials = gpu_materials(good, numbers);
    std::vector<GpuInstance> instances;
    for (const Instance& i : good.instances) instances.push_back(gpu_instance(good, packed, i));
    const auto broken = [&](const char* what, const char* want, const auto& damage) {
        ModelData d = good;
        PackedVertices p = packed;
        std::vector<GpuMaterial> m = materials;
        std::vector<GpuInstance> s = instances;
        damage(d, p, m, s);
        const std::string got = scene_data_problem(d, p, m, s, 2);
        if (got.empty()) std::printf("(nothing noticed) ");
        expect(what, got, want);
    };
    using D = ModelData;
    using P = PackedVertices;
    using M = std::vector<GpuMaterial>;
    using S = std::vector<GpuInstance>;
    const size_t last = good.primitives.size() - 1;
    CHECK(scene_data_problem(good, packed, materials, instances, 2).empty());
    broken("short buffer", "attributes outside", [](D&, P& p, M&, S&) { p.words.pop_back(); });
    broken("empty buffer", "positions outside", [](D&, P& p, M&, S&) { p.words.clear(); });
    broken("attributes among the positions", "overlap", [](D&, P& p, M&, S&) { p.parts[0].first_attribute = 0; });
    broken("attributes at the end of numbers", "attributes outside", [&](D&, P& p, M&, S&) { p.parts[last].first_attribute = UINT32_MAX; });
    broken("wrong width", "", [](D&, P& p, M&, S&) { p.parts[0].wide_uv = !p.parts[0].wide_uv; });
    broken("a part missing", "no vertices", [](D&, P& p, M&, S&) { p.parts.pop_back(); });
    broken("vertex number that wraps", "positions outside", [](D& d, P&, M&, S&) { d.primitives[0].first_vertex = UINT32_MAX; });
    broken("index range that wraps", "indices outside", [](D& d, P&, M&, S&) { d.primitives[0].first_index = UINT32_MAX - 1; });
    broken("index too large", "above the number", [](D& d, P&, M&, S&) { d.indices[d.primitives[0].first_index] = d.primitives[0].vertex_count; });
    broken("texture that is not there", "texture", [](D&, P&, M& m, S&) { m[0].tex_normal = 2; });
    broken("material missing", "materials", [](D&, P&, M& m, S&) { m.pop_back(); });
    broken("material number", "material", [](D&, P&, M& m, S& s) { s[0].material_flags |= static_cast<uint32_t>(m.size()) | 0xffff; });
    broken("other vertices", "another object", [](D&, P&, M&, S& s) { ++s[0].first_vertex; });
    broken("other indices", "another object", [](D&, P&, M&, S& s) { s[0].first_index += 3; });
    broken("other attributes", "another object", [](D&, P&, M&, S& s) { ++s[0].first_attribute; });
    broken("flag for the wrong width", "size", [](D&, P&, M&, S& s) { s[0].material_flags ^= kInstanceWideUv << 24; });
    broken("primitive number", "does not exist", [](D& d, P&, M&, S&) { d.instances[0].primitive = 1u << 30; });
    broken("object missing", "objects", [](D&, P&, M&, S& s) { s.pop_back(); });
}

// The new order draws the same triangles, turned the same way round.
void order_keeps_triangles(const ModelData& before)
{
    ModelData after = before;
    mesh_order_optimize(after);
    CHECK(after.primitives.size() == before.primitives.size() && after.indices.size() == before.indices.size());
    CHECK(after.vertices.size() <= before.vertices.size());
    using Triangle = std::array<float, 36>;
    const auto triangles = [](const ModelData& m, const Primitive& p) {
        std::map<Triangle, int> all;
        for (uint32_t i = 0; i < p.index_count; i += 3) {
            std::array<std::array<float, 12>, 3> corners;
            for (uint32_t k = 0; k < 3; ++k) {
                static_assert(sizeof(ModelVertex) == 48);
                std::memcpy(corners[k].data(), &m.vertices[p.first_vertex + m.indices[p.first_index + i + k]], 48);
            }
            std::rotate(corners.begin(), std::min_element(corners.begin(), corners.end()), corners.end());
            Triangle t;
            std::memcpy(t.data(), corners.data(), sizeof(t));
            ++all[t];
        }
        return all;
    };
    for (size_t i = 0; i < before.primitives.size(); ++i) {
        const Primitive &a = before.primitives[i], &b = after.primitives[i];
        CHECK(a.first_index == b.first_index && a.index_count == b.index_count && a.material == b.material);
        CHECK(triangles(before, a) == triangles(after, b));
    }
}

}   // namespace

int main()
{
    ModelData data;
    if (!model_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "models" / "test_scene.gltf", data)) return 1;
    const ModelData awkward = awkward_scene(data);
    normals();
    texture_coordinates();
    shader_reads_the_same("test scene", data);
    shader_reads_the_same("awkward scene", awkward);
    shader_reads_the_same("wide coordinates", one_triangle({-40.123f, 3}, {60.7f, 5}, {1.0f / 3, 77}, 4096));
    refuses_damage(awkward);
    order_keeps_triangles(data);
    order_keeps_triangles(awkward);
    if (g_failures == 0) std::printf("all packing tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
