// Movement written down as keys: at this moment, this place. Read from a
// glTF file by base/model_data.h; here it is turned into matrices for a
// moment in time. Plain numbers and pure functions, no GPU.
//
// Rigid movement only: whole nodes are shifted, turned and scaled. Skins and
// morph targets are not here.
#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct People;

constexpr uint32_t kNoNode = UINT32_MAX;

// book-begin: animation-data
enum class KeyStep : uint8_t { Step, Linear, Cubic };                // how to get from one key to the next
enum class KeyTarget : uint8_t { Translation, Rotation, Scale };

// The keys of one property of one node.
struct AnimationChannel {
    uint32_t pose = 0;                     // which of AnimationData::rest it changes
    KeyTarget target = KeyTarget::Translation;
    KeyStep step = KeyStep::Linear;
    uint32_t first_key = 0, key_count = 0; // in AnimationData::times
    uint32_t first_value = 0;              // in AnimationData::values: one per key; Cubic three (slope before, value, slope after)
};

// Repeats after `length` seconds.
struct AnimationClip {
    std::string name;
    float length = 0;
    std::vector<AnimationChannel> channels;
};

// What keys can change of a node.
struct NodePose {
    glm::vec3 translation = glm::vec3(0.0f);
    glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    glm::vec3 scale = glm::vec3(1.0f);
};

// A node that moves, or hangs on one that does. Its place in the world is
// (its parent's place) * fixed * (its pose).
struct MovingNode {
    uint32_t parent = kNoNode;               // stands before its children; kNoNode: hangs on nothing that moves
    uint32_t pose = kNoNode;                 // kNoNode: moved by its parents only
    glm::mat4 fixed = glm::mat4(1.0f);
};

struct Going;
struct AnimationData {
    std::vector<float> times;              // seconds
    std::vector<glm::vec4> values;         // rotations: x, y, z, w
    std::vector<AnimationClip> clips;      // all play at once; no two move the same node
    std::vector<NodePose> rest;            // of the nodes with keys, as in the file
    std::vector<MovingNode> nodes;
    std::vector<std::string> names;        // of these nodes, as in the file; may be empty
    std::shared_ptr<const People> people;  // those of the nodes that no key moves, but somebody who walks (people.h)
};
// book-end: animation-data

// Why the functions below must not be given this; empty = nothing found.
std::string animation_problem(const AnimationData& data);

// The value of a channel `time` seconds after the clip's start: before the
// first key the first one's, after the last the last one's.
glm::vec4 animation_value(const AnimationData& data, const AnimationChannel& channel, float time);

glm::mat4 pose_matrix(const NodePose& pose);

// The place in the world of every node of `data`, `time` seconds after the
// start. `poses` is only working memory, kept to avoid asking for it anew.
// `goings`: what is different for its people from what the clock says (people.h), or nullptr.
void animation_worlds(const AnimationData& data, double time, std::vector<NodePose>& poses, std::vector<glm::mat4>& worlds, const std::vector<Going>* goings = nullptr);
