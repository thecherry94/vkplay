// Checks what would be given to the GPU to build acceleration structures,
// without touching a GPU. gpu_accel only runs if this passes.
#include "base/tests/test_accel_scenes.h"

#include <filesystem>

namespace {

void expect(const char* what, const std::string& got, const char* want)
{
    if (got.find(want) != std::string::npos && !got.empty()) return;
    std::printf("FAIL %s: expected '%s', got '%s'\n", what, want, got.c_str());
    ++g_failures;
}

void refuses_wrong_inputs(const ModelData& data)
{
    AccelPlan plan;
    CHECK(accel_plan(data, plan));
    const AccelInputs inputs = pretend_inputs(data, plan);
    const auto broken = [&](const char* what, const char* want, const auto& damage) {
        std::vector<AccelBlas> blas = accel_describe(plan, inputs);
        damage(blas[0].geometries[1].geometry.triangles, blas[0].ranges[1]);
        expect(what, accel_inputs_problem(data, blas, inputs), want);
    };
    using Triangles = VkAccelerationStructureGeometryTrianglesDataKHR;
    using Range = VkAccelerationStructureBuildRangeInfoKHR;
    CHECK(accel_inputs_problem(data, accel_describe(plan, inputs), inputs).empty());
    broken("misaligned index offset", "multiple of 4", [](Triangles&, Range& r) { r.primitiveOffset += 2; });
    broken("offset past the end", "indices outside", [](Triangles&, Range& r) { r.primitiveOffset += 1u << 30; });
    broken("too many triangles", "indices outside", [](Triangles&, Range& r) { r.primitiveCount += 1u << 30; });
    broken("first vertex too large", "above maxVertex", [](Triangles&, Range& r) { r.firstVertex += 1; });
    broken("first vertex huge", "above maxVertex", [](Triangles&, Range& r) { r.firstVertex = UINT32_MAX; });
    broken("maxVertex too large", "vertices outside", [](Triangles& t, Range&) { t.maxVertex += 1u << 20; });
    broken("maxVertex too small", "above maxVertex", [](Triangles& t, Range&) { t.maxVertex -= 1; });
    broken("wrong stride", "vertex size", [](Triangles& t, Range&) { t.vertexStride = 32; });
    broken("foreign vertices", "belongs to no buffer", [](Triangles& t, Range&) { t.vertexData.deviceAddress += 12; });
    broken("another number format", "vertex size", [](Triangles& t, Range&) { t.vertexFormat = VK_FORMAT_R16G16B16A16_SFLOAT; });
    broken("foreign indices", "belongs to no buffer", [](Triangles& t, Range&) { t.indexData.deviceAddress = 0; });

    AccelInputs shifted = inputs;
    shifted.indices.address += 2;
    expect("misaligned buffer", accel_inputs_problem(data, accel_describe(plan, shifted), shifted), "misaligned");
    // The attributes lie behind the positions in the same buffer. A build that
    // is given all of it could take them for positions.
    AccelInputs whole = inputs;
    whole.vertices.size *= 2;
    expect("attributes as positions", accel_inputs_problem(data, accel_describe(plan, whole), whole), "more positions");
    AccelInputs small = inputs;
    small.vertices.size /= 2;
    expect("vertex buffer too small", accel_inputs_problem(data, accel_describe(plan, small), small), "vertices outside");
    small = inputs;
    small.baked.size -= 1;
    expect("baked buffer too small", accel_inputs_problem(data, accel_describe(plan, small), small), "vertices outside");
}

void refuses_wrong_scratch()
{
    constexpr VkDeviceSize kAlignment = 128;
    std::vector<AccelBlas> blas(7);
    for (size_t i = 0; i < blas.size(); ++i) blas[i].scratch = 100 + 150 * i;   // 100 to 1000
    const AccelScratch good = accel_place_scratch(blas, kAlignment, 1500);
    const AccelMemory memory = {0x8000, good.size};
    CHECK(good.batches.size() > 1 && good.batches[0].end > 1);                  // several, and builds side by side
    CHECK(accel_scratch_problem(blas, good, memory, kAlignment).empty());
    AccelScratch bad = good;
    bad.offsets[1] = bad.offsets[0];
    expect("shared scratch", accel_scratch_problem(blas, bad, memory, kAlignment), "share");
    bad = good;
    bad.offsets[1] += 4;
    expect("misaligned scratch", accel_scratch_problem(blas, bad, memory, kAlignment), "misaligned");
    bad = good;
    bad.batches.pop_back();
    expect("forgotten batch", accel_scratch_problem(blas, bad, memory, kAlignment), "missing");
    expect("small scratch buffer", accel_scratch_problem(blas, good, {0x8000, good.size / 2}, kAlignment), "outside");
    // One larger than the whole budget still gets its place.
    CHECK(accel_scratch_problem(blas, accel_place_scratch(blas, kAlignment, 200), {0x8000, 1024}, kAlignment).empty());
}

void refuses_wrong_objects(const ModelData& data)
{
    AccelPlan good;
    CHECK(accel_plan(data, good));
    std::vector<VkDeviceAddress> loose, compacted;                              // before and after compaction
    for (size_t i = 0; i < good.meshes.size(); ++i) {
        loose.push_back(0x100000 + i * 4096);
        compacted.push_back(0x900000 + i * 1024);
    }
    const auto check = [&](const std::vector<VkDeviceAddress>& used, const auto& damage) {
        AccelPlan plan = good;
        for (auto& i : plan.instances) i.accelerationStructureReference = used[static_cast<size_t>(i.accelerationStructureReference)];
        damage(plan.instances[0]);
        return accel_instances_problem(plan, data, compacted);
    };
    using Placed = VkAccelerationStructureInstanceKHR;
    CHECK(check(compacted, [](Placed&) {}).empty());
    expect("addresses from before compaction", check(loose, [](Placed&) {}), "will not exist");
    expect("no address", check(compacted, [](Placed& p) { p.accelerationStructureReference = 0; }), "will not exist");
    expect("number out of range", check(compacted, [](Placed& p) { p.instanceCustomIndex = 0xffffff; }), "out of range");
    // Within range, but the triangles found there would be another object's.
    expect("another object's number", check(compacted, [](Placed& p) { ++p.instanceCustomIndex; }), "other triangles");
    expect("flat transform", check(compacted, [](Placed& p) {
        for (auto& row : p.transform.matrix) row[2] = 0;
    }), "inverse");
}

}   // namespace

int main()
{
    ModelData data;
    if (!model_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "models" / "test_scene.gltf", data)) return 1;
    const ModelData awkward = awkward_scene(data);
    check_nodes(data);
    check_plan("test scene", data);
    check_plan("awkward scene", awkward);
    for (const AccelLayout layout : {AccelLayout::Merged, AccelLayout::PerPart}) {
        const bool merged = layout == AccelLayout::Merged;
        check_plan(merged ? "test scene, merged" : "test scene, every part alone", data, layout);
        check_plan(merged ? "awkward scene, merged" : "awkward scene, every part alone", awkward, layout);
    }
    refuses_wrong_inputs(awkward);
    refuses_wrong_scratch();
    refuses_wrong_objects(awkward);
    if (g_failures == 0) std::printf("all plan tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
