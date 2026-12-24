// What test_accel_plan and test_accel share: a scene with every awkward
// placement, and the checks that need no GPU.
#pragma once

#include "base/accel_plan.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

inline int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

// The test scene has one part per mesh and one masked material. This has a
// mesh of five parts, two of them masked with different pictures, placed in
// every awkward way. The parts do not overlap seen along z, so that all of
// them can be seen when flattened.
inline ModelData awkward_scene(const ModelData& from)
{
    ModelData m;
    m.vertices = from.vertices;
    m.indices = from.indices;
    m.materials = from.materials;
    m.textures = from.textures;

    MaterialData stripes;
    stripes.alpha_mask = true;
    stripes.alpha_cutoff = 0.3f;
    stripes.base_color.a = 0.6f;
    stripes.tex_base_color = static_cast<int>(m.textures.size());
    TextureData picture = {.width = 16, .height = 8};
    picture.sampler.v = SamplerDesc::Wrap::Mirror;
    for (int i = 0; i < 16 * 8; ++i) {
        for (int c = 0; c < 3; ++c) picture.rgba.push_back(200);
        picture.rgba.push_back((i % 16 < 6 || i / 16 < 2) ? 255 : 0);
    }
    m.textures.push_back(picture);
    m.materials.push_back(stripes);
    const uint32_t stripes_material = static_cast<uint32_t>(m.materials.size() - 1);

    const auto add = [&](uint32_t source, glm::vec3 offset, float uv_scale, uint32_t material) {
        Primitive p = from.primitives[source];
        const uint32_t first = p.first_vertex;
        p.first_vertex = static_cast<uint32_t>(m.vertices.size());
        p.material = material;
        for (uint32_t i = 0; i < p.vertex_count; ++i) {
            ModelVertex v = from.vertices[first + i];
            v.position += offset;
            v.u *= uv_scale;
            v.v *= uv_scale;
            m.vertices.push_back(v);
        }
        const uint32_t first_index = static_cast<uint32_t>(m.indices.size());
        for (uint32_t i = 0; i < p.index_count; ++i) m.indices.push_back(from.indices[p.first_index + i]);
        p.first_index = first_index;
        p.min += offset;
        p.max += offset;
        m.primitives.push_back(p);
    };
    add(6, {0, 0, 0.3f}, 1.0f, 5);                          // holes
    add(4, {0.2f, 1.1f, 0}, 1.0f, 2);                       // sphere
    add(7, {-1.1f, 0, -0.3f}, 1.0f, 6);                     // square
    add(6, {1.1f, 0.1f, 0.1f}, 3.0f, stripes_material);
    add(5, {1.3f, 1.2f, -0.2f}, 1.0f, 4);
    m.meshes = {{0, 0}, {0, 5}, {1, 2}, {2, 2}};            // one empty, one never placed

    const auto place = [&](uint32_t mesh, const glm::mat4& world) {
        m.nodes.push_back({mesh, static_cast<uint32_t>(m.instances.size()), world});
        for (uint32_t i = 0; i < m.meshes[mesh].primitive_count; ++i) {
            m.instances.push_back({m.meshes[mesh].first_primitive + i, world});
        }
    };
    // Columns: where the object's x, y and z go, and its position.
    const auto matrix = [](glm::vec3 x, glm::vec3 y, glm::vec3 z, glm::vec3 at) {
        return glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(z, 0), glm::vec4(at, 1));
    };
    const glm::vec3 a = {0.36f, 0.48f, -0.8f}, b = {-0.8f, 0.6f, 0.0f}, c = {0.48f, 0.64f, 0.6f};   // a rotation
    place(1, matrix(a, b, c, {-4, 1, 0}));
    place(1, matrix(a * -1.0f, b, c, {-1, 1, 0}));                       // mirrored
    place(1, matrix(a * 1.5f, b * 0.3f, c * -0.7f, {2, 1, 0}));          // mirrored and squashed
    place(1, matrix(a, b + a * 0.8f, c, {-4, 1, -4}));                   // sheared
    place(1, matrix(a, b, glm::vec3(0), {-1, 1, -4}));                   // flattened along its own z
    place(1, matrix({0.36f, 0, -0.8f}, {-0.8f, 0, 0}, {0.48f, 0, 0.6f}, {2, 2, -4}));   // flattened onto the ground
    place(1, matrix(a, b * -1.0f, c * 1e-6f, {-4, 1, 4}));               // nearly flat, mirrored
    place(1, matrix(a, b, c * 1e-3f, {-1, 1, 4}));                       // thin, but not baked; its sphere is object 36
    place(1, matrix(a * 1e-13f, b * 1e-13f, c * 1e-13f, {5, 3, 5}));     // vanishing
    place(3, matrix({0, 0, -1}, {0, 1, 0}, {1, 0, 0}, {3, 1, 4}));       // another mesh, sharing parts
    return m;
}

// Meshes and nodes must describe the same instances as the flat list.
inline void check_nodes(const ModelData& m)
{
    size_t instance = 0;
    CHECK(m.meshes.size() == 16 && m.nodes.size() == 17);
    for (const NodeData& node : m.nodes) {
        CHECK(node.mesh < m.meshes.size() && node.first_instance == instance);
        if (node.mesh >= m.meshes.size()) return;
        const MeshRange& mesh = m.meshes[node.mesh];
        for (uint32_t i = 0; i < mesh.primitive_count; ++i, ++instance) {
            CHECK(instance < m.instances.size() && m.instances[instance].primitive == mesh.first_primitive + i &&
                  m.instances[instance].world == node.world);
        }
    }
    CHECK(instance == m.instances.size());
}

// Made-up places for the buffers.
inline AccelInputs pretend_inputs(const ModelData& data, const AccelPlan& plan)
{
    return {.vertices = {0x10000, data.vertices.size() * kPositionBytes},
            .indices = {0x20000000, data.indices.size() * sizeof(uint32_t)},
            .baked = {0x40000000, plan.baked.size() * sizeof(glm::vec3)}};
}

// Follows Vulkan's rules from the description of the builds to every single
// vertex, on the CPU, and compares with where the model has it.
inline void check_plan(const char* name, const ModelData& data)
{
    const int before = g_failures;
    AccelPlan plan;
    CHECK(accel_plan(data, plan));
    const AccelInputs inputs = pretend_inputs(data, plan);
    const std::vector<AccelBlas> blas = accel_describe(plan, inputs);
    std::vector<VkDeviceAddress> addresses;
    for (size_t i = 0; i < blas.size(); ++i) addresses.push_back(0x1000 + i * 256);
    AccelPlan placed_plan = plan;
    for (auto& i : placed_plan.instances) {
        CHECK(i.accelerationStructureReference < addresses.size());
        if (g_failures > before) return;
        i.accelerationStructureReference = addresses[static_cast<size_t>(i.accelerationStructureReference)];
    }
    for (const std::string& problem : {accel_inputs_problem(data, blas, inputs),
                                       accel_instances_problem(placed_plan, data, addresses)}) {
        if (problem.empty()) continue;
        std::printf("FAIL %s: %s\n", name, problem.c_str());
        ++g_failures;
    }
    if (g_failures > before) return;       // the rest would read out of bounds itself

    std::vector<int> seen(data.instances.size());
    double worst = 0;
    size_t triangles = 0;
    for (const VkAccelerationStructureInstanceKHR& placed : plan.instances) {
        const size_t mesh = static_cast<size_t>(placed.accelerationStructureReference);
        const auto& m = placed.transform.matrix;
        const bool moves = static_cast<size_t>(&placed - plan.instances.data()) >= plan.instances.size() - plan.moving;
        const bool travels = data.nodes[static_cast<size_t>(&placed - plan.instances.data())].travels;
        CHECK((moves || !travels) && placed.mask == (kSolidThings | (travels ? 0u : kStayingThings)));
        // Who asks for it gets no backs of things that have one side only, and all of the others.
        bool two_sided = false;
        for (size_t g = 0; g < blas[mesh].ranges.size(); ++g) {
            two_sided = two_sided || data.materials[data.primitives[data.instances[placed.instanceCustomIndex + g].primitive].material].double_sided;
        }
        CHECK(((placed.flags & VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR) != 0) == two_sided);
        for (size_t g = 0; g < blas[mesh].ranges.size(); ++g) {
            const auto& range = blas[mesh].ranges[g];
            const auto& geometry = blas[mesh].geometries[g];
            const bool baked = geometry.geometry.triangles.vertexData.deviceAddress == inputs.baked.address;
            const size_t number = placed.instanceCustomIndex + g;
            ++seen[number];
            const Instance& instance = data.instances[number];
            const Primitive& p = data.primitives[instance.primitive];
            const glm::dmat4 world(instance.world);
            CHECK(((geometry.flags & VK_GEOMETRY_OPAQUE_BIT_KHR) != 0) == !data.materials[p.material].alpha_mask);
            // Facing is decided before the transform: only triangles that
            // were mirrored beforehand need turning.
            const bool flipped = (placed.flags & VK_GEOMETRY_INSTANCE_TRIANGLE_FLIP_FACING_BIT_KHR) != 0;
            CHECK(flipped == (baked && glm::determinant(glm::dmat3(world)) < 0));
            CHECK(range.primitiveCount == p.index_count / 3);
            if (range.primitiveCount != p.index_count / 3) continue;
            triangles += range.primitiveCount;
            for (uint32_t i = 0; i < p.index_count; ++i) {
                const uint32_t index = range.firstVertex + data.indices[range.primitiveOffset / 4 + i];
                const glm::vec3 own = baked ? plan.baked[index] : data.vertices[index].position;
                const glm::dvec3 want =
                    world * glm::dvec4(data.vertices[p.first_vertex + data.indices[p.first_index + i]].position, 1);
                for (int row = 0; row < 3; ++row) {
                    const double got = double(m[row][0]) * own.x + double(m[row][1]) * own.y + double(m[row][2]) * own.z + m[row][3];
                    worst = std::max(worst, std::abs(got - want[row]));
                }
            }
        }
    }
    CHECK(worst < 1e-5);
    CHECK(std::all_of(seen.begin(), seen.end(), [](int n) { return n == 1; }));
    std::printf("%s: %zu structures, %zu objects, %zu triangles, largest distance from where they belong %.2g m, %d failures\n",
                name, plan.meshes.size(), plan.instances.size(), triangles, worst, g_failures - before);
}
