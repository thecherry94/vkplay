// The part of building acceleration structures that needs no GPU: what to
// build, and whether that is safe to hand to a GPU. Everything here works on
// plain numbers, so tests can call it with made-up addresses.
#pragma once

#include "base/model.h"
#include "base/moving.h"

#include <span>
#include <string>
#include <vector>

// Which rays see an object: those that ask for its kind. As in shaders/raytrace.slang.
// Solid things that never leave their place (NodeData::travels) are of two kinds:
// a ray that asks for kStayingThings goes through all others.
constexpr uint32_t kSolidThings = 1, kPanes = 2, kStayingThings = 4, kClearThings = 8;

struct AccelPart {
    uint32_t first_index = 0, index_count = 0;
    uint32_t first_vertex = 0, vertex_count = 0;
    bool opaque = true;                   // false: has holes, or is glass; the shader decides
    bool pane = false;
    bool clear = false;                   // a closed body that bends light
    bool two_sided = false;               // seen from behind as well
    uint32_t primitive = 0;               // its number in the model
};
struct AccelMesh {
    std::vector<AccelPart> parts;
    bool baked = false;                   // vertices are in AccelPlan::baked, not in the model
    uint8_t turn = 0;                     // when the wind bends it (wind_turns in sway.h); 0: in every frame
    bool bends = false;                   // a skin or the wind deforms it: refitted or built anew while running
};
struct AccelPlan {
    std::vector<AccelMesh> meshes;        // one bottom-level structure each
    std::vector<glm::vec3> baked;         // world-space vertices of flattened objects
    std::vector<VkAccelerationStructureInstanceKHR> instances;   // one per node; refers to a number in `meshes`
    size_t swaying = 0;                   // so many of them, just before those that move, lean with the wind (sway.h)
    size_t moving = 0;                    // so many of them, the last ones, are placed anew every frame
    size_t bending = 0;                   // so many of `meshes`, the last ones, bend
};
// Whether the hardware can work with this transform. If not, an object that
// stands still is flattened beforehand, and one that moves is left out.
bool accel_usable(const glm::mat4& world);
glm::mat4 accel_transform(const VkAccelerationStructureInstanceKHR& instance);
void accel_place(VkAccelerationStructureInstanceKHR& instance, const glm::mat4& world);
// Logs the reason and returns false if the scene is more than can be numbered.
bool accel_plan(const ModelData& data, AccelPlan& out);

// A buffer as the GPU sees it.
struct AccelMemory {
    VkDeviceAddress address = 0;
    VkDeviceSize size = 0;
};
struct AccelInputs {
    AccelMemory vertices, indices, baked;   // vertices: positions only, kPositionBytes each
};
// One bottom-level structure as Vulkan wants it described.
struct AccelBlas {
    std::vector<VkAccelerationStructureGeometryKHR> geometries;
    std::vector<VkAccelerationStructureBuildRangeInfoKHR> ranges;
    std::vector<VkAccelerationStructureTrianglesOpacityMicromapEXT> opacity;   // see base/opacity.h; may be empty
    VkDeviceSize size = 0, scratch = 0;   // known once the GPU was asked
};
std::vector<AccelBlas> accel_describe(const AccelPlan& plan, const AccelInputs& inputs);

// Builds `first` to `end` - 1 run side by side.
struct AccelBatch {
    size_t first = 0, end = 0;
};
struct AccelScratch {
    std::vector<AccelBatch> batches;
    std::vector<VkDeviceSize> offsets;    // of each build's working memory
    VkDeviceSize size = 0;
};
AccelScratch accel_place_scratch(const std::vector<AccelBlas>& blas, VkDeviceSize alignment, VkDeviceSize budget);

// Each says why the GPU must not be given this; empty = nothing found.
std::string accel_inputs_problem(const ModelData& data, const std::vector<AccelBlas>& blas, const AccelInputs& inputs);
std::string accel_scratch_problem(const std::vector<AccelBlas>& blas, const AccelScratch& scratch, AccelMemory memory,
                                  VkDeviceSize alignment);
// `addresses`: of the structures that will still exist when rays are traced,
// in the order of plan.meshes.
std::string accel_instances_problem(const AccelPlan& plan, const ModelData& data, const std::vector<VkDeviceAddress>& addresses);

// ---- Objects that move ---------------------------------------------------------
// The top level is built or refitted in every frame from the same list, of which only
// the last entries change, and of those only two things: the transform, and
// whether the object takes part. `checked` are these entries as they passed
// accel_instances_problem.
using AccelPlaced = VkAccelerationStructureInstanceKHR;
std::vector<AccelPlaced> accel_place_moving(std::span<const AccelPlaced> checked, std::span<const glm::mat4> worlds, std::span<const uint8_t> shown);
// Every frame, before the GPU sees the list.
std::string accel_moving_problem(std::span<const AccelPlaced> now, std::span<const AccelPlaced> checked);
// Whether this top level can be refitted (see below) instead of built anew: it is not older than `every`
// refits, and what takes part is the same as `before`, when it was built or refitted last. Vulkan
// forbids a refit in which an object comes or goes. Where nothing moves, but things sway in the wind, both lists are empty and its age does not count: a tree leans
// to and fro and stays where it is. To build that of 210,000 plants anew took 1 ms, in one frame out of 120.
bool accel_may_refit(std::span<const AccelPlaced> now, std::span<const AccelPlaced> before, uint32_t age, uint32_t every);

// What one of the builds that take turns reads and writes.
struct AccelRebuild {
    AccelMemory list, scratch, structure;
    VkDeviceSize scratch_needed = 0, structure_needed = 0;
    size_t count = 0;                     // of objects in the list
};
std::string accel_rebuilds_problem(std::span<const AccelRebuild> turns, VkDeviceSize scratch_alignment);

// ---- Objects that bend -----------------------------------------------------------
// A bent mesh has other vertices in every frame, at the same addresses. Its
// structure can be refitted: the tree stays, its boxes are stretched to hold
// the triangles where they are now. That is quick, but the further the pose is
// from the one the tree was made for, the more boxes overlap, and rays get
// slower. So each is built anew from time to time.
constexpr uint32_t kNeverBuilt = UINT32_MAX;
constexpr uint32_t kRefits = 120;                      // between two builds: two seconds. 20 people who walk about are traced as quickly as with 30
constexpr uint64_t kBuildBudget = 25'000;              // triangles built anew per frame, or one mesh
// Which are built anew in this frame, 1 or 0 each; the others are refitted.
// ages: frames since each was built. `every`: refits between two builds, 0 =
// never again. The oldest come first, so nobody waits for ever.
std::vector<uint8_t> accel_choose_builds(std::span<const uint32_t> ages, std::span<const uint32_t> triangles, uint32_t every, uint64_t budget = kBuildBudget);
// What is to be done to each structure that bends: nothing (rests), or a build, or else a refit. In the list those with joints come first; whoever of them stays as they
// are (bending; none said: all follow) needs nothing. Behind them stands what the wind bends, whenever it is its turn (AccelMesh::turn, Sway::turns), and that is
// never built again: however hard it blows, a plant comes back to where it was, so its tree stays good. Building that of a large lime takes 3.7 ms, in one frame.
struct BendWork {
    std::vector<uint8_t> rests, builds;
};
BendWork accel_bend_work(std::span<const uint32_t> ages, std::span<const uint32_t> triangles, std::span<const uint8_t> turns, std::span<const Bending> bending, uint32_t turns_now, uint32_t every);
// Every frame, before the GPU is told: only what was built can be refitted.
std::string accel_bend_problem(std::span<const uint32_t> ages, std::span<const uint8_t> builds, size_t count);
