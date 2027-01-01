// The things in a scene that move, from one frame to the next: where they are
// now, how far they have come, and how the GPU learns of it. Everything but
// the last part is plain arithmetic.
//
// A scene in which nothing moves has none of this, and nobody asks for it.
#pragma once

#include "base/animation.h"
#include "base/buffer.h"
#include "base/glances.h"
#include "base/going_round.h"
#include "base/light_list.h"
#include "base/model.h"

#include <algorithm>
#include <cstring>
#include <span>
#include <string>
#include <vector>

// One placed mesh that can move.
struct MovingObject {
    uint32_t node = 0;                     // in AnimationData::nodes
    uint32_t first = 0, count = 0;         // its parts, counted from the first moving instance of the scene
};

// Whether the vertices of a deformed object follow its joints in this frame.
enum class Bending : uint8_t {
    Stays,                                 // they are left as they are, because nobody could notice
    Follows,
    Wakes                                  // follows, for the first time after frames in which it stayed
};
struct BendBox {
    glm::vec3 min = glm::vec3(-1e30f), max = glm::vec3(1e30f);     // at first: anywhere
};

struct MovingScene {
    AnimationData animation;
    std::vector<MovingObject> objects;     // the last ones of ModelData::nodes, in the same order
    uint32_t first_instance = 0;           // all instances from this one on can move
    uint32_t swaying = 0;                  // and so many before them sway in the wind; their movements lie before the others (sway.h)
    uint32_t first_traveller = UINT32_MAX; // and those from this one on leave their place (NodeData::travels), if any do
    struct Part {
        glm::vec3 min = {}, max = {};      // bounds, before the object's transform
        uint32_t draw = 0;                 // in Model::draws
    };
    std::vector<Part> parts;               // one per moving instance

    // book-begin: moving-skins
    // Deformed objects are the last ones; their own place is always the world.
    // What moves them are the joints of their skin.
    struct Skin {
        std::vector<uint32_t> nodes;       // of its joints, in AnimationData::nodes
        std::vector<glm::mat4> inverse_bind;
        uint32_t first_joint = 0;          // in `joints`
    };
    // The vertices that hang on a joint, as a box in the undeformed mesh. A
    // blended vertex lies between the places its joints would each put it at,
    // so the box around all these boxes, moved by their joints, holds it.
    struct JointBox {
        uint32_t joint = 0;                // in `joints`
        glm::vec3 min = {}, max = {};
    };
    std::vector<Skin> skins;
    std::vector<std::vector<JointBox>> boxes;   // per deformed part
    uint32_t first_deformed = UINT32_MAX;  // among `parts`
    std::vector<JointMatrix> joints;       // of all skins, for the GPU
    std::vector<JointMatrix> joints_before;    // and as they were in the last frame
    uint32_t bent = 0;                     // another number whenever a joint has moved
    uint32_t first_bent = 0;               // the first of `objects` that is deformed; for each from there on:
    std::vector<Bending> bending;          //   all follow, unless leave_unwatched is asked (unwatched.h)
    std::vector<BendBox> lies;             //   where its vertices were last put
    Glances glances;                       // faces that may look at somebody
    GoingRound going;                      // and who goes round him
    // book-end: moving-skins

    // Places for things that somebody moves while the scene runs (comings.h): `by_hand` of `objects`, from this one on.
    struct ByHand {
        glm::mat4 world = glm::mat4(1.0f);
        bool there = false, fresh = false;  // fresh: it appears in this frame, and has come from nowhere
    };
    std::vector<ByHand> by_hand;
    uint32_t first_by_hand = 0;

    // The last frame moving_step was called for.
    std::vector<glm::mat4> worlds;         // per object
    std::vector<uint8_t> shown;            // per object; 0: it cannot be drawn, see moving_step
    std::vector<GpuInstance> instances;    // per part
    std::vector<GpuMovement> movement;     // per part
    uint32_t version = 0;                  // another number whenever something has moved
    bool started = false;

    // book-begin: moving-lamps
    // Those of them that glow: the last part of the list from which paths
    // choose lamps (light_list.h), with every corner where it is now.
    struct LampShape {
        glm::vec3 corner, edge1, edge2;    // before the object's transform
        float chance = 0;                  // of being chosen, which stays as the table has it
        uint32_t object = 0;
    };
    std::vector<LampShape> lamp_shapes;
    std::vector<LightTriangle> lamps;
    uint32_t first_lamp = 0;               // of the list
    // book-end: moving-lamps

    std::vector<NodePose> poses;           // working memory
    std::vector<glm::mat4> nodes;
};

// Deliberate mistakes (--set break=N) made here; the others are in
// shaders/model.slang, taa_core.slang, denoise.slang and model_scene.cpp.
constexpr int kBreakNothingCame = 101;     // nothing ever came from anywhere
constexpr int kBreakCameTwice = 102;       // counted from the frame before the last: what is kept per frame slot
constexpr int kBreakOldBoxes = 103;        // the boxes for skipping what is out of view stay where they were
constexpr int kBreakNoInverse = 160;       // joints put vertices where they would be if the mesh had been made around them
constexpr int kBreakBoxesAtRest = 164;     // the boxes of deformed objects stay as they were loaded
constexpr int kBreakMovingLamps = 109;     // the list has lamps where the file has them

// `instances`: those that move, as the model was uploaded with them. Takes the
// animation out of `data`.
MovingScene moving_scene(ModelData& data, std::vector<GpuInstance> instances, const std::vector<ModelDraw>& draws);

// Tells the scene which part of the list moves with it. `data` as for
// moving_scene, `list` as made from it.
void moving_lamps(MovingScene& scene, const ModelData& data, const LightListData& list);
// Puts them where `worlds` says; moving_step does it.
void moving_lamps_step(MovingScene& scene);

// Everything to where it is `time` seconds after the start. How far it has
// come is counted from the last call; `cut`: from here, because there is no
// last picture to compare with. An object that is flat, or beyond all sensible
// numbers, is not shown: rays need the inverse of its transform.
// afloat: what else moves a thing, given where the animation has it; for what lies on water.
// visitor: whom people look at when they come close (glances.h), and whom they go round if he stands in their way (going_round.h).
struct Visitor {
    glm::vec3 eyes = {};
    bool looked_at = false, makes_way = false;
};
void moving_step(MovingScene& scene, double time, bool cut, int mistake = 0, const std::function<glm::mat4(const glm::mat4&)>& afloat = {}, const Visitor& visitor = {});

// Brings the draw calls up to date: bounds, winding, whether to draw at all.
void moving_draws(const MovingScene& scene, std::vector<ModelDraw>& draws, int mistake = 0);

// ---- On the GPU --------------------------------------------------------------
// The table of instances lives in the GPU's own memory, where rays read it
// quickly. Its last part, and the movements behind it, are copied there at the
// start of each frame from a buffer of which there is one per frame slot.
struct MovingBuffers {
    GpuBuffer upload[kFramesInFlight];
    GpuBuffer lamps[kFramesInFlight];      // empty if nothing that moves glows
    std::vector<GpuInstance> instances;    // what the tables on the card hold now: only what has changed since is sent
    std::vector<GpuMovement> movement;
    uint32_t since_all = 0;                // frames since all of it was sent: now and then that is done, should a frame have been lost
};
// Which entries differ from what the card has, as runs of whole blocks (first, how many); `has` holds the new ones afterwards. All of them if the sizes differ.
struct Run { size_t first = 0, count = 0; };
template <class T> std::vector<Run> changed_runs(std::span<const T> now, std::vector<T>& has, size_t block = 64)
{
    std::vector<Run> out;
    if (has.size() != now.size()) {
        has.assign(now.begin(), now.end());
        if (!now.empty()) out.push_back({0, now.size()});
        return out;
    }
    for (size_t first = 0; first < now.size(); first += block) {
        const size_t count = std::min(block, now.size() - first);
        if (std::memcmp(now.data() + first, has.data() + first, count * sizeof(T)) == 0) continue;
        std::memcpy(has.data() + first, now.data() + first, count * sizeof(T));
        if (!out.empty() && out.back().first + out.back().count == first) out.back().count += count;
        else out.push_back({first, count});
    }
    return out;
}
// For rays: where to find how far the point they hit has come. All 0 where
// nothing can move. Must match WaysRef in shaders/ways.slang.
struct WaysRef {
    VkDeviceAddress movement = 0;          // GpuMovement of the instances from first_moving on
    VkDeviceAddress bent = 0;              // three floats per bent vertex
    VkDeviceAddress first_way = 0;         // uint32_t per instance from first_moving on: where its vertices begin in `bent`
    uint32_t first_moving = UINT32_MAX;    // instances from this one on sway or move
    uint32_t first_traveller = UINT32_MAX; // and those from this one on leave their place
    uint32_t turns = 0;                    // which hands the wind has bent in this frame (Sway::turns)
    uint32_t unused = 0;
};
// Where `movement` lies in Model::instances, in bytes: first of those that sway, then of those that move.
constexpr VkDeviceSize movement_offset(size_t instance_count) { return instance_count * sizeof(GpuInstance); }

bool moving_create(Gpu& gpu, const MovingScene& scene, const Model& model, MovingBuffers& out);
// Later, when there is a list of lamps (after moving_lamps).
bool moving_lamps_create(Gpu& gpu, const MovingScene& scene, const LightList& lights, MovingBuffers& out);
void moving_destroy(Gpu& gpu, MovingBuffers& buffers);
// Between frames that read the table and those that read it next; not while
// rendering.
bool moving_upload(Gpu& gpu, MovingBuffers& buffers, VkCommandBuffer cmd, uint32_t slot, const MovingScene& scene, const Model& model,
                   const LightList& lights);
