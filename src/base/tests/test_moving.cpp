// Unit tests for things that move from frame to frame (base/moving.h), and for
// the list from which the top acceleration structure is rebuilt every frame:
// what the GPU will read is followed to the last number here, and everything
// that could mislead it is broken on purpose. No GPU.
#include "base/accel_plan.h"
#include "base/moving.h"
#include "base/tests/gltf_file.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <limits>
#include <random>

static int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

// Everything model_upload would have made, without a GPU.
struct Uploaded {
    ModelData data;
    PackedVertices packed;
    std::vector<ModelDraw> draws;
    std::vector<GpuInstance> instances;
    MovingScene scene;
    AccelPlan plan;
    std::vector<VkDeviceAddress> addresses;

    explicit Uploaded(const File& file)
    {
        CHECK(file.load(data));
        CHECK(vertices_pack(data, packed));
        draws = model_draws(data);
        for (const Instance& i : data.instances) instances.push_back(gpu_instance(data, packed, i));
        CHECK(accel_plan(data, plan));
        for (size_t i = 0; i < plan.meshes.size(); ++i) addresses.push_back(0x900000 + i * 1024);
        for (auto& i : plan.instances) i.accelerationStructureReference = addresses[static_cast<size_t>(i.accelerationStructureReference)];
        CHECK(accel_instances_problem(plan, data, addresses).empty());
        CHECK(plan.moving <= plan.instances.size());
        scene = moving_scene(data, {instances.end() - data.moving_instances, instances.end()}, draws);
    }
    std::span<const AccelPlaced> checked() const { return std::span(plan.instances).last(plan.moving); }
    std::vector<AccelPlaced> list() const { return accel_place_moving(checked(), scene.worlds, scene.shown); }
};

static glm::vec3 turned(const glm::vec4 (&rows)[3], glm::vec4 p) { return {glm::dot(rows[0], p), glm::dot(rows[1], p), glm::dot(rows[2], p)}; }

// Four nodes: one still, one that turns, slides and grows, one on it, and one
// whose size goes from 1 over 0 to -1.
static MovingFile busy_file()
{
    MovingFile f;
    f.nodes = R"({"mesh":0,"translation":[0,0,-5]},{"mesh":0,"children":[2],"translation":[1,0,0]},{"mesh":0,"translation":[0,0,3],"scale":[2,1,1]},{"mesh":0,"translation":[4,0,0]})";
    f.scene = "0,1,3";
    const int t = f.floats({0, 1, 2}, 1);
    f.keys(1, "rotation", t, f.floats({0, 0, 0, 1, 0, 0.70710678f, 0, 0.70710678f, 0, 1, 0, 0}, 4));
    f.keys(1, "translation", t, f.floats({1, 0, 0, 1, 2, 0, 3, 2, 0}, 3));
    f.keys(1, "scale", t, f.floats({1, 1, 1, 2, 2, 2, 1, 3, 1}, 3));
    f.keys(3, "scale", t, f.floats({1, 1, 1, 0, 0, 0, -1, -1, -1}, 3));
    f.clip("busy");
    return f;
}

static void test_still()
{
    Uploaded u(square("{}"));
    CHECK(u.scene.objects.empty() && u.scene.parts.empty() && u.plan.moving == 0 && u.data.moving_instances == 0);
    MovingScene& scene = u.scene;
    moving_step(scene, 1, false);
    CHECK(scene.nodes.empty() && u.list().empty() && accel_moving_problem(u.list(), u.checked()).empty());
}

// What stands still does not say how far it has come: it leaves the image of
// that alone. So nothing that moves may have been drawn before it, or a still
// leaf in front of a moving thing takes over its movement.
static void test_order()
{
    ModelData data;
    CHECK(model_load(fs::path(VKPLAY_SOURCE_ASSETS) / "models" / "moving_scene.gltf", data));
    const uint32_t first_moving = static_cast<uint32_t>(data.instances.size()) - data.moving_instances;
    int still_masked = 0, moving = 0, late = 0, masked_early = 0;
    bool seen_masked[2] = {};
    for (const ModelDraw& draw : model_draws(data)) {
        const bool moves = draw.instance >= first_moving;
        moving += moves;
        still_masked += !moves && draw.masked;
        late += !moves && moving > 0;
        // Within each, parts with holes last: they are slower, and more of them is hidden by then.
        masked_early += !draw.masked && seen_masked[moves];
        seen_masked[moves] = seen_masked[moves] || draw.masked;
    }
    std::printf("order: %d moving parts, %d still ones with holes, %d still ones drawn after something that moves\n", moving, still_masked, late);
    CHECK(moving > 0 && still_masked > 0 && late == 0 && masked_early == 0);
}

static void test_steps()
{
    Uploaded u(busy_file());
    MovingScene& scene = u.scene;
    CHECK(scene.objects.size() == 3 && scene.first_instance == 1 && scene.instances.size() == 3 && u.plan.moving == 3);
    if (scene.objects.size() != 3) return;

    moving_step(scene, 0.25, false);         // the first frame: from nowhere
    for (const GpuMovement& m : scene.movement) CHECK(m.rows[0] == glm::vec4(0) && m.rows[1] == glm::vec4(0) && m.rows[2] == glm::vec4(0));
    const uint32_t first = scene.version;
    moving_step(scene, 0.25, false);         // the same moment again: nothing has come from anywhere
    for (const GpuMovement& m : scene.movement) CHECK(m.rows[0] == glm::vec4(0) && m.rows[1] == glm::vec4(0) && m.rows[2] == glm::vec4(0));
    CHECK(scene.version == first);
    moving_step(scene, 0.5, false);
    CHECK(scene.version != first && scene.movement[0].rows[1].w > 0.49f && scene.movement[0].rows[1].w < 0.51f);
    moving_step(scene, 0.75, true);          // after a cut there is nothing to compare with
    for (const GpuMovement& m : scene.movement) CHECK(m.rows[1] == glm::vec4(0));

    // Any moments, in any order: what the GPU gets says where every corner is
    // and where it was; the box holds it; the list for the rays agrees.
    std::mt19937 random(3);
    std::uniform_real_distribution<double> moment(0.0, 2.0);
    std::vector<NodePose> poses;
    std::vector<glm::mat4> nodes;
    double before = 0.75, worst = 0, worst_before = 0;
    int mirrored = 0;
    for (int frame = 0; frame < 500 && g_failures == 0; ++frame) {
        const double now = frame % 7 == 0 ? before : moment(random);
        moving_step(scene, now, false);
        moving_draws(scene, u.draws);
        const std::vector<AccelPlaced> list = u.list();
        CHECK(accel_moving_problem(list, u.checked()).empty());
        std::vector<glm::mat4> then;
        animation_worlds(scene.animation, before, poses, then);
        animation_worlds(scene.animation, now, poses, nodes);
        for (size_t i = 0; i < scene.objects.size(); ++i) {
            const MovingObject& o = scene.objects[i];
            CHECK(scene.shown[i] == 1);
            for (uint32_t k = o.first; k < o.first + o.count; ++k) {
                const uint32_t number = scene.first_instance + k;
                const Primitive& p = u.data.primitives[u.data.instances[number].primitive];
                const ModelDraw& draw = u.draws[scene.parts[k].draw];
                CHECK(draw.instance == number && !draw.hidden);
                for (uint32_t v = 0; v < p.vertex_count; ++v) {
                    const glm::vec4 corner(u.data.vertices[p.first_vertex + v].position, 1);
                    const glm::vec3 there = nodes[o.node] * corner, was = then[o.node] * corner;
                    const glm::vec3 told = turned(scene.instances[k].world, corner), came = turned(scene.movement[k].rows, corner);
                    worst = std::max(worst, double(glm::length(told - there)));
                    worst_before = std::max(worst_before, double(glm::length(told - came - was)));
                    CHECK(glm::all(glm::greaterThanEqual(there, draw.min - 1e-5f)) && glm::all(glm::lessThanEqual(there, draw.max + 1e-5f)));
                    for (int row = 0; row < 3; ++row) {
                        const float* m = list[i].transform.matrix[row];
                        CHECK(std::abs(m[0] * corner.x + m[1] * corner.y + m[2] * corner.z + m[3] - there[row]) < 1e-5f);
                    }
                }
                CHECK(list[i].instanceCustomIndex + (k - o.first) == number);
                const bool flag = (scene.instances[k].material_flags >> 24 & kInstanceMirrored) != 0;
                CHECK(flag == is_mirrored(nodes[o.node]) && flag == draw.mirrored);
                mirrored += flag;
                // All else is as it was uploaded and checked.
                GpuInstance same = scene.instances[k];
                for (int row = 0; row < 3; ++row) same.world[row] = u.instances[number].world[row];
                same.material_flags = u.instances[number].material_flags;
                CHECK(std::memcmp(&same, &u.instances[number], sizeof(same)) == 0);
                CHECK((scene.instances[k].material_flags & ~(kInstanceMirrored << 24)) == (u.instances[number].material_flags & ~(kInstanceMirrored << 24)));
            }
        }
        before = now;
    }
    CHECK(worst < 1e-5 && worst_before < 1e-5 && mirrored > 100);
    std::printf("500 steps: corners off by at most %.2g m, a frame ago by %.2g m, %d times mirrored\n", worst, worst_before, mirrored);
}

// An object may shrink to nothing. Then it is not there, for nobody.
static void test_hidden()
{
    Uploaded u(busy_file());
    MovingScene& scene = u.scene;
    moving_step(scene, 0.5, false);
    const GpuInstance last = scene.instances[2];
    const uint32_t version = scene.version;
    moving_step(scene, 1, false);            // the third object: size 0
    moving_draws(scene, u.draws);
    CHECK(scene.shown[0] && scene.shown[1] && !scene.shown[2] && scene.version != version);
    CHECK(u.draws[scene.parts[2].draw].hidden && !u.draws[scene.parts[0].draw].hidden);
    CHECK(std::memcmp(&last, &scene.instances[2], sizeof(last)) == 0);
    // It is parked: where it was, with its structure, and no ray sees it. So a refit is enough for it to go and to come back.
    std::vector<AccelPlaced> list = u.list();
    CHECK(list[2].accelerationStructureReference != 0 && list[2].mask == 0 && list[1].mask != 0 && accel_moving_problem(list, u.checked()).empty());
    CHECK(list[2].transform.matrix[0][3] == last.world[0].w && list[2].transform.matrix[1][1] == last.world[1].y && accel_may_refit(list, u.checked(), 1, 2) && accel_may_refit(u.checked(), list, 1, 2));
    moving_step(scene, 1.5, false);
    moving_draws(scene, u.draws);
    CHECK(scene.shown[2] && !u.draws[scene.parts[2].draw].hidden && u.draws[scene.parts[2].draw].mirrored);

    // Numbers that are none, in the middle of the run.
    for (const float odd : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 1e30f}) {
        Uploaded broken(busy_file());
        moving_step(broken.scene, 0.5, false);
        for (glm::vec4& v : broken.scene.animation.values) v.x = odd;
        moving_step(broken.scene, 0.7, false);
        for (const GpuInstance& i : broken.scene.instances) {
            for (const glm::vec4& row : i.world) CHECK(glm::length(row) < 1e3f);
        }
        for (const GpuMovement& m : broken.scene.movement) {
            for (const glm::vec4& row : m.rows) CHECK(glm::length(row) < 1e3f);
        }
        CHECK(!broken.scene.shown[0] && accel_moving_problem(broken.list(), broken.checked()).empty());
    }

    // Flat from the start: a still object would be flattened into vertices of
    // its own; this one keeps its mesh and waits for its turn.
    MovingFile flat = busy_file();
    flat.nodes.replace(flat.nodes.find(R"("translation":[4,0,0])"), 21, R"("translation":[4,0,0],"scale":[0,0,0])");
    Uploaded f(flat);
    CHECK(f.plan.baked.empty() && f.plan.meshes.size() == 1 && f.plan.moving == 3);
}

static void test_mistakes()
{
    Uploaded u(busy_file());
    moving_step(u.scene, 0.25, false);
    moving_draws(u.scene, u.draws);
    const glm::vec3 box = u.draws[u.scene.parts[0].draw].min;
    moving_step(u.scene, 1.75, false, kBreakNothingCame);
    CHECK(u.scene.movement[0].rows[0] == glm::vec4(0));
    moving_draws(u.scene, u.draws, kBreakOldBoxes);
    CHECK(u.draws[u.scene.parts[0].draw].min == box);
    Uploaded right(busy_file()), twice(busy_file());
    for (Uploaded* one : {&right, &twice}) {
        moving_step(one->scene, 0.25, false);
        moving_step(one->scene, 0.5, false, one == &twice ? kBreakCameTwice : 0);
    }
    float longest = 0;
    for (size_t i = 0; i < right.scene.movement.size(); ++i) {
        for (int row = 0; row < 3; ++row) {
            CHECK(twice.scene.movement[i].rows[row] == right.scene.movement[i].rows[row] * 2.0f);
            longest = std::max(longest, glm::length(right.scene.movement[i].rows[row]));
        }
    }
    CHECK(longest > 0.05f);
}

static void expect(const char* what, const std::string& got, const char* want)
{
    if (want[0] ? got.find(want) != std::string::npos : got.empty()) return;
    std::printf("FAIL %s: expected '%s', got '%s'\n", what, want, got.c_str());
    ++g_failures;
}

// What may change from frame to frame, and what may not.
static void test_list()
{
    Uploaded u(busy_file());
    moving_step(u.scene, 0.5, false);
    const std::vector<AccelPlaced> good = u.list();
    const auto check = [&](const char* what, const char* want, const std::function<void(std::vector<AccelPlaced>&)>& damage) {
        std::vector<AccelPlaced> list = good;
        damage(list);
        expect(what, accel_moving_problem(list, u.checked()), want);
    };
    using List = std::vector<AccelPlaced>;
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    check("as it is", "", [](List&) {});
    check("one too few", "missing", [](List& l) { l.pop_back(); });
    check("one too many", "missing", [](List& l) { l.push_back(l.back()); });
    check("another number", "another number", [](List& l) { l[1].instanceCustomIndex ^= 1; });
    check("two swapped", "another number", [](List& l) { std::swap(l[0], l[1]); });
    check("another structure", "another structure", [](List& l) { l[0].accelerationStructureReference += 256; });
    check("a number for an address", "another structure", [](List& l) { l[0].accelerationStructureReference = 1; });
    check("other flags", "other flags", [](List& l) { l[2].flags ^= VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR; });
    check("another mask", "other flags", [](List& l) { l[2].mask = 2; });
    check("a row of the shader binding table", "other flags", [](List& l) { l[2].instanceShaderBindingTableRecordOffset = 1; });
    check("no number", "inverse", [&](List& l) { l[0].transform.matrix[0][0] = nan; });
    check("no number for a place", "inverse", [&](List& l) { l[0].transform.matrix[2][3] = nan; });
    check("infinitely far", "inverse", [&](List& l) { l[0].transform.matrix[1][3] = inf; });
    check("flat", "inverse", [](List& l) { for (auto& row : l[0].transform.matrix) row[1] = 0; });
    check("left out", "", [](List& l) { l[1].accelerationStructureReference = 0; });
    check("parked", "", [](List& l) { l[1].mask = 0; });
    check("parked nowhere", "inverse", [&](List& l) { l[1].mask = 0, l[1].transform.matrix[0][0] = nan; });
    check("left out, whatever its place", "", [&](List& l) {
        l[1].accelerationStructureReference = 0;
        l[1].transform.matrix[0][0] = nan;
    });
    // Fewer places than objects: the rest is left out, not made up.
    const std::vector<AccelPlaced> few = accel_place_moving(u.checked(), std::span(u.scene.worlds).first(1), std::span(u.scene.shown).first(1));
    CHECK(few.size() == 3 && few[0].accelerationStructureReference != 0 && few[1].accelerationStructureReference == 0 && few[2].accelerationStructureReference == 0);

    // Refitted is only what was built, not too often, and only if the same things take part.
    const List all = u.list();
    List less = all, elsewhere = all;
    less[1].accelerationStructureReference = 0;
    elsewhere[0].transform.matrix[0][3] += 5;
    CHECK(accel_may_refit(all, all, 0, 2) && accel_may_refit(all, all, 1, 2) && accel_may_refit(elsewhere, all, 1, 2) && accel_may_refit(less, less, 1, 2));
    CHECK(!accel_may_refit(all, all, 2, 2) && accel_may_refit(all, all, 1000, 0));
    CHECK(accel_may_refit({}, {}, 1000, 2) && !accel_may_refit({}, {}, kNeverBuilt, 2));         // only the wind blows
    CHECK(!accel_may_refit(all, {}, kNeverBuilt, 2) && !accel_may_refit(all, all, kNeverBuilt, 0));
    CHECK(!accel_may_refit(less, all, 0, 2) && !accel_may_refit(all, less, 0, 2) && !accel_may_refit(std::span(all).first(2), all, 0, 2));

    // The plan itself.
    AccelPlan plan = u.plan;
    plan.moving = 4 + 1;
    expect("more move than there are", accel_instances_problem(plan, u.data, u.addresses), "more objects move");
    plan = u.plan;
    for (auto& row : plan.instances[0].transform.matrix) row[0] = 0;
    expect("a still one is flat", accel_instances_problem(plan, u.data, u.addresses), "inverse");
    plan = u.plan;
    plan.instances[3].accelerationStructureReference = 0;
    expect("a moving one without a structure", accel_instances_problem(plan, u.data, u.addresses), "will not exist");
    ModelData mixed = u.data;
    std::swap(mixed.nodes[0], mixed.nodes[3]);
    CHECK(!accel_plan(mixed, plan));
}

static void test_rebuilds()
{
    // Two builds that take turns, 5 objects each.
    const std::vector<AccelRebuild> good = {
        {.list = {0x1000, 5 * 64}, .scratch = {0x4000, 1000}, .structure = {0x8000, 2048}, .scratch_needed = 1000, .structure_needed = 2000, .count = 5},
        {.list = {0x1140, 5 * 64}, .scratch = {0x5000, 1000}, .structure = {0x8800, 2048}, .scratch_needed = 1000, .structure_needed = 2000, .count = 5},
    };
    const auto check = [&](const char* what, const char* want, const std::function<void(AccelRebuild&, AccelRebuild&)>& damage) {
        std::vector<AccelRebuild> turns = good;
        damage(turns[0], turns[1]);
        expect(what, accel_rebuilds_problem(turns, 128), want);
    };
    using R = AccelRebuild;
    check("as it is", "", [](R&, R&) {});
    check("nothing", "nothing to build", [](R&, R& b) { b.count = 0; });
    check("a longer list than its buffer", "too short", [](R& a, R&) { a.count = 6; });
    check("a count from nowhere", "too short", [](R& a, R&) { a.count = SIZE_MAX; });
    check("a list at an odd place", "list of objects is misaligned", [](R& a, R&) { a.list.address += 8; });
    check("no list", "list of objects is misaligned", [](R& a, R&) { a.list.address = 0; });
    check("working memory at an odd place", "working memory is misaligned", [](R&, R& b) { b.scratch.address += 64; });
    check("little working memory", "working memory is too small", [](R&, R& b) { b.scratch_needed += 1; });
    check("a small place", "does not fit", [](R&, R& b) { b.structure_needed = 2049; });
    check("the same list", "share memory", [](R& a, R& b) { b.list = a.list; });
    check("the same working memory", "share memory", [](R& a, R& b) { b.scratch = a.scratch; });
    check("the same structure", "share memory", [](R& a, R& b) { b.structure = a.structure; });
    check("overlapping", "share memory", [](R& a, R& b) { b.structure.address = a.structure.address + 0x700; });
    check("working memory on top of the other's structure", "share memory", [](R& a, R& b) { b.scratch.address = a.structure.address; });
}

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::printf("usage: test_moving <folder for temporary files>\n");
        return 2;
    }
    g_out = argv[1];
    fs::create_directories(g_out);
    test_still();
    test_order();
    test_steps();
    test_hidden();
    test_mistakes();
    test_list();
    test_rebuilds();
    std::printf(g_failures == 0 ? "tests of moving things passed\n" : "%d tests of moving things FAILED\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
