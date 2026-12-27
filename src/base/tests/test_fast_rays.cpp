// What makes paths faster (base/fast_paths.h), as far as it can be checked
// without a GPU: triangles in one piece, opacity maps, and who gets what when
// something is switched on. The GPU follows what is written here without asking,
// so all of this must pass before one sees any of it.
#include "base/compact_triangles.h"
#include "base/fast_paths.h"
#include "base/model.h"
#include "base/model_copies.h"
#include "base/opacity.h"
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

void check_compact(const char* name, const ModelData& data, ShareTriangles share)
{
    const int before = g_failures;
    CompactTriangles compact;
    CHECK(compact_triangles(data, compact, share));
    CHECK(compact.first.size() == data.instances.size());
    expect(name, compact_triangles_problem(data, compact), "");
    const std::vector<uint32_t> flags = motion_flags(data);
    const size_t first_moving = data.instances.size() - data.moving_instances - data.swaying_instances;
    std::vector<int> stands(data.primitives.size());        // so often without moving
    for (size_t n = 0; n < first_moving; ++n) ++stands[data.instances[n].primitive];
    std::vector<uint32_t> once(data.primitives.size(), UINT32_MAX);
    bool placed = false, bent = false;
    double worst_place = 0, worst_normal = 0, worst_tangent = 0;
    size_t next = 0;
    for (size_t n = 0; n < data.instances.size() && g_failures == before; ++n) {
        const Instance& instance = data.instances[n];
        const Primitive& p = data.primitives[instance.primitive];
        // What moves is kept as it was modelled, and so is what stands in several places. It says so.
        const bool as_modelled = n >= first_moving || share == ShareTriangles::Always || (share == ShareTriangles::Repeated && stands[instance.primitive] > 1);
        const glm::mat4 world = as_modelled ? glm::mat4(1.0f) : instance.world;
        placed = placed || as_modelled;
        // What a skin or the wind bends has other triangles in each frame, so none are kept of it.
        if ((flags[n] & kInstanceBends) != 0) {
            CHECK(compact.first[n] == kNoEntries);
            bent = true;
            continue;
        }
        if (as_modelled && once[instance.primitive] != UINT32_MAX) {     // whoever comes later finds them where the first has them
            CHECK(compact.first[n] == once[instance.primitive]);
            continue;
        }
        if (as_modelled) once[instance.primitive] = compact.first[n];
        const glm::mat3 m(world);
        const bool mirrored = is_mirrored(world);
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
            CHECK(t.uv2_density_material.w == p.material && t.tangents.w == (as_modelled ? 1u : 0u));
            CHECK(std::isfinite(real(t.uv2_density_material.z)));
            for (int k = 0; k < 3; ++k) {
                const ModelVertex& v = data.vertices[p.first_vertex + data.indices[p.first_index + 3 * i + static_cast<uint32_t>(k)]];
                const glm::vec3 want = world * glm::vec4(v.position, 1.0f);
                worst_place = std::max(worst_place, double(glm::length(corner + edges[k] - want)));
                CHECK(uvs[k] == glm::vec2(v.u, v.v));
                // What surface_at in pathtrace.slang turns them into.
                const glm::vec3 normal = turns * v.normal, tangent = m * glm::vec3(v.tangent);
                if (glm::length(normal) > 0) worst_normal = std::max(worst_normal, glm::length(normal_of(normals[k]) - glm::dvec3(glm::normalize(normal))));
                if (glm::length(tangent) > 0) worst_tangent = std::max(worst_tangent, glm::length(tangent_of(t.tangents[k]) - glm::dvec3(glm::normalize(tangent))));
                const float side = v.tangent.w * (mirrored ? -1.0f : 1.0f);
                CHECK((t.tangents[k] >> 31 != 0) == (side < 0));
            }
        }
    }
    CHECK(std::max<size_t>(next, 1) == compact.triangles.size() && placed == compact.placed && bent == compact.bent);
    CHECK(worst_place < 1e-5 && worst_normal < 2e-4 && worst_tangent < 3e-4);
    std::printf("%s in pieces, share_triangles=%d: %zu triangles, places off by at most %.2g m, normals %.2g, tangents %.2g, %d failures\n", name, static_cast<int>(share),
                compact.triangles.size(), worst_place, worst_normal, worst_tangent, g_failures - before);
}

void check_compact(const char* name, const ModelData& data)
{
    for (const auto share : {ShareTriangles::Never, ShareTriangles::Repeated, ShareTriangles::Always}) check_compact(name, data, share);
}

// The last thing of a scene, taken for a tree in the wind, or for grass.
ModelData in_the_wind(ModelData data, Windy how = Windy::Tree)
{
    NodeData& last = data.nodes.back();
    data.meshes.push_back(data.meshes[last.mesh]);
    data.meshes.back().windy = how;
    last.mesh = static_cast<uint32_t>(data.meshes.size() - 1);
    last.sways = 1;
    data.swaying_instances = data.meshes.back().primitive_count;
    return data;
}

// Shaders follow the numbers of the table without asking. What does not fit the scene must be noticed before.
void check_problems(const ModelData& data)
{
    CompactTriangles good;
    CHECK(compact_triangles(data, good) && good.bent);
    const size_t last = data.instances.size() - 1;
    CHECK(good.first[0] != kNoEntries && good.first[last] == kNoEntries);
    const auto broken = [&](const char* what, const char* want, const std::function<void(CompactTriangles&)>& change) {
        CompactTriangles bad = good;
        change(bad);
        expect(what, compact_triangles_problem(data, bad), want);
    };
    broken("an object too few", "objects", [](CompactTriangles& t) { t.first.pop_back(); });
    broken("a triangle too few", "outside", [](CompactTriangles& t) { t.triangles.pop_back(); });
    broken("one that rests without entries", "rests", [](CompactTriangles& t) { t.first[0] = kNoEntries; });
    broken("one that bends with entries", "bends", [&](CompactTriangles& t) { t.first[last] = 0; });
    broken("nobody says that something bends", "bends", [](CompactTriangles& t) { t.bent = false; });
    // The mistake takes bent things as they were loaded. That is wrong, but nothing in it leads nowhere.
    CompactTriangles stiff;
    CHECK(compact_triangles(data, stiff, ShareTriangles::IfFew, kBreakUnbent) && stiff.first[last] != kNoEntries && !stiff.bent);
    CHECK(stiff.triangles.size() > good.triangles.size() && stiff.first[last] < stiff.triangles.size());
}

// However often a scene is repeated, it needs no more triangles than once.
void check_copies(const ModelData& data)
{
    CompactTriangles two, many, each;
    ModelData copies = data;
    CHECK(model_copies(copies, 2) && compact_triangles(copies, two));
    copies = data;
    CHECK(model_copies(copies, 100) && compact_triangles(copies, many) && compact_triangles(copies, each, ShareTriangles::Never));
    CHECK(!two.placed && many.placed && each.triangles.size() > kMostInTheWorld);
    CHECK(many.triangles.size() == data.indices.size() / 3);
    // What the choice between them is told: counted without making the table.
    for (const ShareTriangles share : {ShareTriangles::Never, ShareTriangles::Repeated, ShareTriangles::Always, ShareTriangles::IfFew}) {
        CompactTriangles made;
        CHECK(compact_triangles(copies, made, share) && compact_question(copies, share, 0).table == made.triangles.size() * sizeof(CompactTriangle));
    }
    const uint64_t one = compact_question(data, ShareTriangles::IfFew, 0).others, hundred = compact_question(copies, ShareTriangles::IfFew, 0).others;
    CHECK(one > 0 && hundred > one);
    std::printf("100 copies: %zu triangles, or %zu if each has its own\n", many.triangles.size(), each.triangles.size());
}

// Whether a scene gets the table: memory in, an answer out.
void check_choice()
{
    constexpr uint64_t kMiB = 1u << 20, kGiB = 1u << 30;
    const auto ask = [](uint64_t table, uint64_t others, uint64_t card, ShareTriangles share = ShareTriangles::IfFew) {
        return compact_answer({.share = share, .table = table, .others = others, .card = card});
    };
    // What does not fit is left out. To the byte, with what is kept free.
    const uint64_t table = 500 * kMiB, others = 1500 * kMiB, just = table + others + kRoomForPictures + kRoomForOthers;
    CHECK(ask(table, others, just) == TableAnswer::Yes && ask(table, others, just + 1) == TableAnswer::Yes && ask(table, others, just - 1) == TableAnswer::NoRoom);
    CHECK(ask(table, others, 0) == TableAnswer::NoRoom && ask(0, 0, kRoomForPictures + kRoomForOthers) == TableAnswer::Yes);
    // The scenes we have, on the cards we have (8188 and 10240 MiB as the drivers count them): the largest is the land with 306 and about 1000 MiB.
    for (const uint64_t card : {8188 * kMiB, 10240 * kMiB}) CHECK(ask(306 * kMiB, 1000 * kMiB, card) == TableAnswer::Yes && ask(306 * kMiB, 5500 * kMiB, 8188 * kMiB) == TableAnswer::NoRoom);
    // Whoever says what they want gets it, whatever we think of it.
    for (const uint64_t card : {uint64_t{0}, uint64_t{1}, 8 * kGiB}) {
        for (const ShareTriangles share : {ShareTriangles::Never, ShareTriangles::Repeated, ShareTriangles::Always}) CHECK(ask(table, others, card, share) == TableAnswer::Yes);
        CHECK(ask(table, others, card, ShareTriangles::Nowhere) == TableAnswer::NotWanted);
    }
    // Numbers so large that a sum of them would begin again at 0.
    CHECK(ask(UINT64_MAX - 5, 10, 8 * kGiB) == TableAnswer::NoRoom && ask(10, UINT64_MAX - 5, 8 * kGiB) == TableAnswer::NoRoom);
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

// Maps on the structures, and what must be refused.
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
    AccelPlan plan;
    CHECK(accel_plan(data, plan));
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

// ---- Switches ----------------------------------------------------------------

// What --set makes of these names, in this order.
uint32_t chosen(std::initializer_list<std::pair<const char*, float>> settings, bool otherwise = false)
{
    FastChoice choice;
    for (const auto& [name, value] : settings) CHECK(fast_set(choice, name, value));
    return fast_features(choice, otherwise);
}

void check_switches()
{
    CHECK(chosen({}) == 0 && chosen({}, true) == kFast && !(kFast & kEarlyRoulette));
    CHECK(chosen({{"fast", 0.0f}}, true) == 0 && chosen({{"fast", 1.0f}}) == kFast);
    CHECK(chosen({{"fast", 1.0f}, {"fast_roulette", 1.0f}}) == (kFast | kEarlyRoulette));
    uint32_t together = 0;
    for (const FastSwitch& s : kFastSwitches) {
        CHECK((together & s.feature) == 0);
        together |= s.feature;
        // Alone, and as the only one missing, whichever is said first.
        const uint32_t alone = s.feature == kTextureCones ? kCompactHits | kTextureCones : uint32_t{s.feature};
        const uint32_t missing = kFast & ~uint32_t{s.feature};
        CHECK(chosen({{s.setting, 1.0f}}) == alone && chosen({{"fast", 0.0f}, {s.setting, 1.0f}}, true) == alone);
        CHECK(chosen({{s.setting, 0.0f}}) == 0 && chosen({{s.setting, 0.0f}}, true) == missing);
        CHECK(chosen({{"fast", 1.0f}, {s.setting, 0.0f}}) == missing && chosen({{s.setting, 0.0f}, {"fast", 1.0f}}) == missing);
        CHECK(chosen({{s.setting, 0.0f}, {s.setting, 1.0f}}) == alone && chosen({{s.setting, 1.0f}, {s.setting, 0.0f}}) == 0);
        CHECK(fast_text(s.feature) == s.setting);
    }
    CHECK(together == kAllFast);
    CHECK(chosen({{"fast_cones", 1.0f}, {"fast_triangles", 0.0f}}) == kTextureCones);     // cones do without
    CHECK(fast_text(0) == "off" && fast_text(kBandsTogether | kEarlyRoulette) == "fast_bands, fast_roulette");
    FastChoice choice;
    CHECK(!fast_set(choice, "fast_", 1) && !fast_set(choice, "rays", 1) && !fast_set(choice, "", 1));
    CHECK(fast_features(choice, false) == 0);
    // The real-time paths have a set of their own; single switches work on it as well.
    CHECK(fast_features(choice, true, kFastRealtime) == kFastRealtime && (kFastRealtime & kEarlyRoulette) && (kFastRealtime & kOneLaterRay) && (kFastRealtime & kFast) == kFast);
    CHECK(fast_set(choice, "fast_roulette", 0) && fast_features(choice, true, kFastRealtime) == (kFastRealtime & ~kEarlyRoulette));

    // Whoever changes the renderer in the panel gets what `fast` stands for in the
    // new one, and keeps the exceptions made before.
    const FastBuilt built = {.triangles = true, .micromaps = false};
    FastChoice nothing_said, without_roulette;
    CHECK(fast_set(without_roulette, "fast_roulette", 0));
    CHECK(fast_now(nothing_said, true, false, built) == (kFast & ~kMicromaps) && fast_now(nothing_said, true, true, built) == (kFastRealtime & ~kMicromaps));
    CHECK(fast_now(without_roulette, true, true, built) == (kFastRealtime & ~(kMicromaps | kEarlyRoulette)));
    CHECK(fast_now(nothing_said, false, false, built) == 0 && (fast_now(nothing_said, true, true, {}) & (kCompactHits | kTextureCones)) == kTextureCones);
    // What an NVIDIA card older than Ada leaves out, and what all others do. Asked
    // for by name it is there all the same; the reference stays the reference.
    for (const bool before_ada : {false, true}) {
        const uint32_t left_out = before_ada ? kMicromaps : kSmallGroups;
        CHECK(fast_worth_it(before_ada) == (kAllFast & ~left_out));
        const FastBuilt here = {.triangles = true, .micromaps = true, .worth_it = fast_worth_it(before_ada)};
        for (const bool realtime : {false, true}) {
            const uint32_t all = realtime ? kFastRealtime : kFast;
            CHECK(fast_now(nothing_said, true, realtime, here) == (all & ~left_out) && fast_now(nothing_said, false, realtime, here) == 0);
            FastChoice by_name;
            CHECK(fast_set(by_name, before_ada ? "fast_micromaps" : "fast_groups", 1));
            CHECK(fast_now(by_name, true, realtime, here) == ((all & ~left_out) | left_out));
        }
    }
    // A switch is shown where it does something: everything in `fast` does, and
    // what a shader is asked about.
    for (const bool realtime : {false, true}) {
        const uint32_t shown = fast_switches(realtime, built), all = realtime ? kFastRealtime : kFast, asked = realtime ? kFastInRealtime : kFastInShader;
        CHECK((all & ~shown & ~(kMicromaps | (realtime ? kBandsTogether : 0u))) == 0 && (asked & kAllFast & ~shown) == 0);
        CHECK(!(shown & (kMicromaps | kMovingHits)) && (shown & kBandsTogether) == (realtime ? 0u : kBandsTogether));
        CHECK((fast_switches(realtime, {}) & (kCompactHits | kTextureCones)) == kTextureCones);
    }

    for (uint32_t f = 0; f <= 2 * kAllFast; ++f) {
        for (const bool triangles : {false, true}) {
            for (const bool micromaps : {false, true}) {
                const uint32_t got = fast_possible(f, triangles, micromaps);
                CHECK((got & ~(f & kAllFast)) == 0 && fast_possible(got, triangles, micromaps) == got);
                CHECK((got & kTextureCones) == (f & kTextureCones));        // with triangles in one piece or without
                if (got & kCompactHits) CHECK(triangles);
                if (got & kMicromaps) CHECK(micromaps);
            }
        }
        // Moving things: a bit more, exactly when triangles come in one piece.
        const uint32_t moving = fast_possible(f, true, true, true);
        CHECK(moving == (fast_possible(f, true, true) | (f & kCompactHits ? kMovingHits : 0u)));
        CHECK(fast_possible(f, true, true, true, true) == (moving | (f & kCompactHits ? kDeformingHits : 0u)));
        if ((f & ~kAllFast) == 0 && (!(f & kTextureCones) || (f & kCompactHits))) CHECK(fast_possible(f, true, true) == f);
    }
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
    ModelData moving;
    CHECK(model_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "models" / "moving_scene.gltf", moving));
    CHECK(moving.moving_instances > 0 && moving.moving_instances < moving.instances.size());
    check_compact("moving scene", moving);
    ModelData skins;
    CHECK(model_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "models" / "skin_scene.gltf", skins) && !skins.skinned.empty());
    check_compact("scene with skins", skins);
    check_problems(skins);
    const ModelData windy = in_the_wind(data);
    check_compact("scene in the wind", windy);
    check_compact("scene with grass", in_the_wind(data, Windy::Grass));
    check_problems(windy);
    check_copies(data);
    check_choice();
    check_order();
    check_opacity("test scene", data);
    check_opacity("awkward scene", awkward);
    check_opacity_problems(awkward);
    check_switches();
    check_baked(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "models" / "test_scene.gltf", data);
    if (g_failures == 0) std::printf("all fast ray tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
