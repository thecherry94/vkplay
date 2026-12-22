// What makes rays faster (docs/superpowers/research/fast-rays.md), as far as
// it can be checked without a GPU: triangles in one piece, opacity maps, the
// shader binding table. The GPU follows what is written here without asking,
// so all of this must pass before one sees any of it.
#include "base/compact_triangles.h"
#include "base/model.h"
#include "base/opacity.h"
#include "base/pathtracer.h"
#include "base/ray_table.h"
#include "base/tests/test_accel_scenes.h"

#include <bit>
#include <functional>
#include <random>
#include <string>

namespace {

void expect(const char* what, const std::string& got, const char* want)
{
    const bool ok = want[0] ? got.find(want) != std::string::npos : got.empty();
    if (ok) return;
    std::printf("FAIL %s: got '%s', expected '%s'\n", what, got.c_str(), want);
    ++g_failures;
}

// ---- Triangles in one piece -------------------------------------------------

// As in shaders/compact.slang.
glm::dvec3 unfold(double x, double y)
{
    glm::dvec3 d(x, y, 1 - std::abs(x) - std::abs(y));
    const double below = std::max(-d.z, 0.0);
    d.x += d.x >= 0 ? -below : below;
    d.y += d.y >= 0 ? -below : below;
    return glm::normalize(d);
}
glm::dvec3 normal_of(uint32_t bits) { return unfold((int(bits & 0xffff) - 32768) / 32767.0, (int(bits >> 16) - 32768) / 32767.0); }
glm::dvec3 tangent_of(uint32_t bits) { return unfold((int(bits & 0xffff) - 32768) / 32767.0, (int(bits >> 16 & 0x7fff) - 16384) / 16383.0); }

void check_directions()
{
    std::mt19937 random(1);
    std::normal_distribution<float> any;
    double worst_normal = 0, worst_tangent = 0;
    const auto check = [&](glm::vec3 d) {
        const glm::dvec3 want = glm::normalize(glm::dvec3(d));
        worst_normal = std::max(worst_normal, glm::length(normal_of(pack_normal(d)) - want));
        for (const float side : {-1.0f, 1.0f}) {
            const uint32_t packed = pack_tangent(d, side);
            CHECK((packed >> 31 != 0) == (side < 0));
            worst_tangent = std::max(worst_tangent, glm::length(tangent_of(packed) - want));
        }
    };
    for (int i = 0; i < 200000; ++i) check({any(random), any(random), any(random)});
    for (int axis = 0; axis < 3; ++axis) {
        for (const float sign : {-1.0f, 1.0f}) {
            glm::vec3 d(0);
            d[axis] = sign;
            check(d);
            CHECK(glm::length(normal_of(pack_normal(d)) - glm::dvec3(d)) == 0);   // walls and floors exactly
        }
    }
    CHECK(worst_normal < 1e-4 && worst_tangent < 2e-4);
    std::printf("directions in 32 bits: normals off by at most %.2g, tangents by %.2g\n", worst_normal, worst_tangent);
}

void check_compact(const char* name, const ModelData& data)
{
    const int before = g_failures;
    CompactTriangles compact;
    CHECK(compact_triangles(data, compact));
    CHECK(compact.first.size() == data.instances.size());
    double worst_place = 0, worst_normal = 0, worst_tangent = 0;
    size_t next = 0;
    for (size_t n = 0; n < data.instances.size() && g_failures == before; ++n) {
        const Instance& instance = data.instances[n];
        const Primitive& p = data.primitives[instance.primitive];
        const glm::mat3 m(instance.world);
        const bool mirrored = is_mirrored(instance.world);
        const glm::mat3 turns = glm::mat3(glm::cross(m[1], m[2]), glm::cross(m[2], m[0]), glm::cross(m[0], m[1])) * (mirrored ? -1.0f : 1.0f);
        CHECK(compact.first[n] == next);
        next += p.index_count / 3;
        CHECK(next <= compact.triangles.size());
        if (g_failures > before) break;
        for (uint32_t i = 0; i < p.index_count / 3; ++i) {
            const CompactTriangle& t = compact.triangles[compact.first[n] + i];
            const auto real = [](uint32_t bits) { return std::bit_cast<float>(bits); };
            const glm::vec3 corner = {real(t.corner_n0.x), real(t.corner_n0.y), real(t.corner_n0.z)};
            const glm::vec3 edges[3] = {glm::vec3(0), {real(t.edge1_n1.x), real(t.edge1_n1.y), real(t.edge1_n1.z)},
                                        {real(t.edge2_n2.x), real(t.edge2_n2.y), real(t.edge2_n2.z)}};
            const glm::vec2 uvs[3] = {{real(t.uv01.x), real(t.uv01.y)}, {real(t.uv01.z), real(t.uv01.w)},
                                      {real(t.uv2_density_material.x), real(t.uv2_density_material.y)}};
            const uint32_t normals[3] = {t.corner_n0.w, t.edge1_n1.w, t.edge2_n2.w};
            CHECK(t.uv2_density_material.w == p.material);
            CHECK(std::isfinite(real(t.uv2_density_material.z)));
            for (int k = 0; k < 3; ++k) {
                const ModelVertex& v = data.vertices[p.first_vertex + data.indices[p.first_index + 3 * i + static_cast<uint32_t>(k)]];
                const glm::vec3 want = instance.world * glm::vec4(v.position, 1.0f);
                worst_place = std::max(worst_place, double(glm::length(corner + edges[k] - want)));
                CHECK(uvs[k] == glm::vec2(v.u, v.v));
                // What surface_at in pathtrace.slang turns them into.
                const glm::vec3 normal = turns * v.normal, tangent = glm::mat3(instance.world) * glm::vec3(v.tangent);
                if (glm::length(normal) > 0) worst_normal = std::max(worst_normal, glm::length(normal_of(normals[k]) - glm::dvec3(glm::normalize(normal))));
                if (glm::length(tangent) > 0) worst_tangent = std::max(worst_tangent, glm::length(tangent_of(t.tangents[k]) - glm::dvec3(glm::normalize(tangent))));
                const float side = v.tangent.w * (mirrored ? -1.0f : 1.0f);
                CHECK((t.tangents[k] >> 31 != 0) == (side < 0));
            }
        }
    }
    CHECK(next == compact.triangles.size());
    CHECK(worst_place < 1e-5 && worst_normal < 2e-4 && worst_tangent < 3e-4);
    std::printf("%s in pieces: %zu triangles, places off by at most %.2g m, normals %.2g, tangents %.2g, %d failures\n", name,
                compact.triangles.size(), worst_place, worst_normal, worst_tangent, g_failures - before);
}

// ---- Opacity maps -----------------------------------------------------------

// Vulkan's picture of the order: the small triangle at the first corner, the
// one in the middle (upside down and backwards), at the second, at the third.
void visit(glm::vec2 a, glm::vec2 b, glm::vec2 c, uint32_t level, uint32_t deepest, uint32_t& number, int& wrong)
{
    if (level == 0) {
        const glm::vec2 middle = (a + b + c) / 3.0f;
        wrong += opacity_piece(middle.x, middle.y, deepest) != number++;
        return;
    }
    const glm::vec2 ab = (a + b) * 0.5f, bc = (b + c) * 0.5f, ca = (c + a) * 0.5f;
    visit(a, ab, ca, level - 1, deepest, number, wrong);
    visit(ca, bc, ab, level - 1, deepest, number, wrong);
    visit(ab, b, bc, level - 1, deepest, number, wrong);
    visit(bc, ca, c, level - 1, deepest, number, wrong);
}

void check_order()
{
    for (uint32_t level = 0; level <= kMaxOpacityLevel; ++level) {
        uint32_t number = 0;
        int wrong = 0;
        visit({0, 0}, {1, 0}, {0, 1}, level, level, number, wrong);
        CHECK(number == 1u << (2 * level));
        CHECK(wrong == 0);
    }
}

float texel_alpha(const TextureData& t, int x, int y)
{
    const auto wrap = [](int i, int n, SamplerDesc::Wrap mode) {
        if (mode == SamplerDesc::Wrap::Clamp) return std::clamp(i, 0, n - 1);
        const int period = mode == SamplerDesc::Wrap::Mirror ? 2 * n : n;
        i = ((i % period) + period) % period;
        return i < n ? i : 2 * n - 1 - i;
    };
    const int w = static_cast<int>(t.width), h = static_cast<int>(t.height);
    return static_cast<float>(t.rgba[static_cast<size_t>(4 * (wrap(y, h, t.sampler.v) * w + wrap(x, w, t.sampler.u)) + 3)]) / 255.0f;
}

// As solid_at in raytrace.slang.
bool solid(const ModelData& data, const MaterialData& m, glm::vec2 uv)
{
    float alpha = 1.0f;
    if (m.tex_base_color >= 0) {
        const TextureData& t = data.textures[static_cast<size_t>(m.tex_base_color)];
        const glm::vec2 at = uv * glm::vec2(t.width, t.height) - 0.5f, f = at - glm::floor(at);
        const int x = static_cast<int>(std::floor(at.x)), y = static_cast<int>(std::floor(at.y));
        alpha = glm::mix(glm::mix(texel_alpha(t, x, y), texel_alpha(t, x + 1, y), f.x),
                         glm::mix(texel_alpha(t, x, y + 1), texel_alpha(t, x + 1, y + 1), f.x), f.y);
    }
    return m.base_color.a * alpha >= m.alpha_cutoff;
}

void check_opacity(const char* name, const ModelData& data)
{
    const int before = g_failures;
    const OpacityMaps maps = opacity_maps(data, kMaxOpacityLevel);
    expect(name, opacity_problem(data, maps, kMaxOpacityLevel), "");
    std::mt19937 random(2);
    std::uniform_real_distribution<float> unit;
    size_t asked = 0, points = 0, wrong = 0, holes = 0, solids = 0;
    for (size_t n = 0; n < data.primitives.size(); ++n) {
        const Primitive& p = data.primitives[n];
        const MaterialData& material = data.materials[p.material];
        for (uint32_t i = 0; i < maps.parts[n].count; ++i) {
            glm::vec2 uv[3];
            for (uint32_t k = 0; k < 3; ++k) {
                const ModelVertex& v = data.vertices[p.first_vertex + data.indices[p.first_index + 3 * i + k]];
                uv[k] = {v.u, v.v};
            }
            for (int k = 0; k < 2000; ++k) {
                float u = unit(random), v = unit(random);
                if (u + v > 1) u = 1 - u, v = 1 - v;
                const uint32_t state = opacity_state(maps, maps.parts[n].first + i, u, v);
                const bool is_solid = solid(data, material, uv[0] * (1 - u - v) + uv[1] * u + uv[2] * v);
                ++points;
                holes += state == kHole;
                solids += state == kSolid;
                if (state > kSolid) ++asked;
                else wrong += is_solid != (state == kSolid);
            }
        }
    }
    CHECK(wrong == 0);
    CHECK(maps.triangles == 0 || (holes > 0 && solids > 0 && asked < points));
    std::printf("%s, opacity: %llu masked triangles, %zu maps, %zu bytes; of %zu points %.1f %% need the shader, %zu are wrong, %d failures\n", name,
                static_cast<unsigned long long>(maps.triangles), maps.maps.size(), maps.data.size(), points,
                points ? 100.0 * static_cast<double>(asked) / static_cast<double>(points) : 0.0, wrong, g_failures - before);
}

// Maps on the structures of every layout, and what must be refused.
void check_opacity_problems(const ModelData& data)
{
    const OpacityMaps maps = opacity_maps(data, kMaxOpacityLevel);
    CHECK(!maps.maps.empty());
    const auto broken = [&](const char* what, const char* want, const std::function<void(OpacityMaps&)>& change) {
        OpacityMaps bad = maps;
        change(bad);
        expect(what, opacity_problem(data, bad, kMaxOpacityLevel), want);
    };
    size_t masked = 0;
    while (maps.parts[masked].usage.empty()) ++masked;
    size_t with_map = maps.parts[masked].first;
    while (maps.indices[with_map] < 0) ++with_map;
    broken("a map too far", "outside the data", [](OpacityMaps& m) { m.maps.back().dataOffset += 1; });
    broken("a map too fine", "finer", [](OpacityMaps& m) { m.maps[0].subdivisionLevel = 12; });
    broken("another format", "format", [](OpacityMaps& m) { m.maps[0].format = VK_OPACITY_MICROMAP_FORMAT_2_STATE_EXT; });
    broken("a wrong count", "counted wrongly", [](OpacityMaps& m) { ++m.usage[0].count; });
    broken("a wrong count for a part", "counted wrongly", [&](OpacityMaps& m) { ++m.parts[masked].usage[0].count; });
    broken("an index too large", "leads nowhere", [&](OpacityMaps& m) { m.indices[with_map] = static_cast<int32_t>(m.maps.size()); });
    broken("an index too small", "leads nowhere", [&](OpacityMaps& m) { m.indices[with_map] = -5; });
    broken("an index missing", "one opacity index per triangle", [&](OpacityMaps& m) { --m.parts[masked].count; });
    broken("a list too short", "outside the list", [](OpacityMaps& m) { m.indices.pop_back(); });

    const VkMicromapEXT micromap = std::bit_cast<VkMicromapEXT>(uint64_t{0x77});
    const AccelMemory indices = {0x60000000, maps.indices.size() * sizeof(int32_t)};
    for (const AccelLayout layout : {AccelLayout::PerMesh, AccelLayout::Merged, AccelLayout::PerPart}) {
        AccelPlan plan;
        CHECK(accel_plan(data, plan, layout));
        const auto attached = [&] {
            std::vector<AccelBlas> blas = accel_describe(plan, pretend_inputs(data, plan));
            accel_attach_opacity(plan, maps, indices.address, micromap, blas);
            return blas;
        };
        std::vector<AccelBlas> blas = attached();
        expect("opacity attached", accel_opacity_problem(plan, maps, indices, micromap, blas), "");
        expect("still good inputs", accel_inputs_problem(data, blas, pretend_inputs(data, plan)), "");
        expect("a buffer too short", accel_opacity_problem(plan, maps, {indices.address, 8}, micromap, blas), "outside the buffer");
        size_t mesh = 0, part = 0;
        for (size_t m = 0; m < blas.size(); ++m) {
            for (size_t g = 0; g < blas[m].opacity.size(); ++g) {
                if (blas[m].geometries[g].geometry.triangles.pNext) mesh = m, part = g;
            }
        }
        blas[mesh].opacity[part].indexBuffer.deviceAddress += 4;
        expect("shifted by one", accel_opacity_problem(plan, maps, indices, micromap, blas), "another part");
        blas = attached();
        blas[mesh].geometries[part].geometry.triangles.pNext = nullptr;
        expect("forgotten", accel_opacity_problem(plan, maps, indices, micromap, blas), "not attached");
    }
}

// ---- The shader binding table -----------------------------------------------

void check_ray_table()
{
    for (const RayTableLimits& limits : {RayTableLimits{32, 32, 64, 4096}, RayTableLimits{32, 32, 32, 4096}, RayTableLimits{32, 64, 64, 4096},
                                         RayTableLimits{48, 16, 128, 4096}, RayTableLimits{16, 16, 256, 16}}) {
        const VkDeviceAddress address = 0x7000;
        const uint64_t size = ray_table_size(limits);
        const RayTable table = ray_table_at(limits, address);
        expect("shader binding table", ray_table_problem(table, limits, address, size), "");

        // Each row holds its own handle.
        std::vector<uint8_t> handles;
        for (uint32_t i = 0; i < kRayTableRows * limits.handle_size; ++i) handles.push_back(static_cast<uint8_t>(1 + i / limits.handle_size));
        const std::vector<uint8_t> bytes = ray_table_bytes(limits, handles);
        CHECK(bytes.size() == size);
        uint8_t number = 1;
        for (const auto* row : {&table.start, &table.miss, &table.hit}) {
            for (uint32_t i = 0; i < limits.handle_size; ++i) CHECK(bytes[row->deviceAddress - address + i] == number);
            ++number;
        }

        const auto broken = [&](const char* what, const char* want, const std::function<void(RayTable&)>& change) {
            RayTable bad = table;
            change(bad);
            expect(what, ray_table_problem(bad, limits, address, size), want);
        };
        broken("no address", "misaligned", [](RayTable& t) { t.miss.deviceAddress = 0; });
        broken("a crooked address", "misaligned", [](RayTable& t) { t.hit.deviceAddress += 8; });
        broken("beyond the end", "outside", [&](RayTable& t) { t.hit.deviceAddress += limits.base_alignment * 8ull; });
        broken("before the start", "outside", [&](RayTable& t) { t.start.deviceAddress -= limits.base_alignment; });
        broken("two in one place", "overlaps", [](RayTable& t) { t.hit.deviceAddress = t.miss.deviceAddress; });
        broken("a row too many", "one row", [](RayTable& t) { t.start.size *= 2; });
        broken("no distance", "distance", [](RayTable& t) { t.hit.stride = 0; });
        broken("a callable shader", "callable", [](RayTable& t) { t.callable = t.hit; });
        expect("a buffer too small", ray_table_problem(table, limits, address, size - limits.base_alignment), "outside");
        expect("no limits", ray_table_problem(table, {}, address, size), "limits");
    }
}

void check_features()
{
    for (uint32_t f = 0; f <= 2 * kAllPathFeatures; ++f) {
        for (const bool reorder : {false, true}) {
            for (const bool triangles : {false, true}) {
                const uint32_t got = path_features_checked(f, reorder, triangles);
                CHECK(got <= kAllPathFeatures && path_features_checked(got, reorder, triangles) == got);
                if (got & kReorder) CHECK(got & kPipeline);
                if (got & kPipeline) CHECK(reorder && (got & kLateLight));
                if (got & kOneLight) CHECK(got & kLateLight);
                if (got & kTextureCones) CHECK(got & kCompactHits);
                if (got & kCompactHits) CHECK(triangles);
            }
        }
    }
    CHECK(path_features_checked(0, true, true) == 0);
    CHECK(path_features_checked(kAllPathFeatures, true, true) == kAllPathFeatures);
}

// Pictures made ready for the GPU have no plain pixels any more. The maps must
// come from what the GPU reads instead, and here that is the same.
void check_baked(const std::filesystem::path& file, const ModelData& raw)
{
    ModelData baked;
    CHECK(model_load(file, baked, {.bake = true}));
    const OpacityMaps a = opacity_maps(raw, kMaxOpacityLevel), b = opacity_maps(baked, kMaxOpacityLevel);
    CHECK(!a.data.empty() && a.data == b.data && a.indices == b.indices);
}

}   // namespace

int main(int argc, char** argv)
{
    ModelData data;
    if (!model_load(argc > 1 ? argv[1] : VKPLAY_SOURCE_ASSETS "/models/test_scene.gltf", data)) return 1;
    if (argc > 1) {                 // any other model: only what holds for all
        check_compact(argv[1], data);
        check_opacity(argv[1], data);
        return g_failures == 0 ? 0 : 1;
    }
    const ModelData awkward = awkward_scene(data);
    check_directions();
    check_compact("test scene", data);
    check_compact("awkward scene", awkward);
    check_order();
    check_opacity("test scene", data);
    check_opacity("awkward scene", awkward);
    check_opacity_problems(awkward);
    check_ray_table();
    check_features();
    check_baked(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "models" / "test_scene.gltf", data);
    if (g_failures == 0) std::printf("all fast ray tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
