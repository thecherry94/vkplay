// Faces that notice whoever comes close, such as the camera of somebody who walks through the street: the eyes come to them, the
// head follows, and after a moment both go on, as strangers do.
//
// Everything else that people do follows from the clock alone (people.h). This follows from the clock and from the way
// of the camera: the same two make the same film. While the clock stands, nothing here moves either.
//
// It is laid over the finished pose, whatever made that: only the places of the joints on a head are changed.
#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <array>
#include <cstdint>
#include <vector>

struct ModelData;

// book-begin: glance-numbers
// Metres, seconds, degrees.
constexpr float kNotices = 4.0f, kLosesSight = 5.0f;        // so close somebody has to come, and so far they may go
constexpr float kNoticesWithin = 50.0f, kLosesWithin = 60.0f;   // of where the face would look without them
constexpr float kNoticesAbove = 25.0f;                      // and so far above or below: nobody looks up at somebody who flies
constexpr float kEyesTurn = 30.0f;                          // eyes never look further to the side of a face than this
constexpr float kHeadShare = 0.65f, kHeadTurns = 35.0f, kHeadNods = 15.0f;   // the part of the way that the head takes, and its limits
constexpr float kHeadWaits = 0.2f, kHeadTakes = 0.8f;       // it starts later than the eyes, and is slow
constexpr float kLidFollows = 1.0f, kLowerLidFollows = 0.5f;    // of the way the eye goes up or down. Skin follows its joint by a part only
// How long a look lasts, how long it is until the next, and how long it takes until somebody who has just come is noticed: from, to.
constexpr std::array<float, 2> kLooksFor = {1.0f, 1.8f}, kLeavesAlone = {6.0f, 14.0f}, kNeedsToNotice = {0.1f, 0.7f};
// book-end: glance-numbers

struct Face {
    // Numbers of AnimationData::nodes. What hangs on the head lies between it and `end`; `on_head` says for each of those, the head included, whether it does.
    uint32_t head = 0, end = 0;
    std::vector<bool> on_head;
    struct Eye {
        uint32_t ball = 0, upper = 0, lower = 0;      // the lids' edges
        glm::quat made = {};                          // turns back how the joint stood when the body was made, looking along -z
        float open = 0;                               // metres between the lids then
    };
    std::array<Eye, 2> eyes;
    glm::quat made = {};
};

struct Glance {
    double from = -1e9, until = -1e9;      // of the clock: the last look
    double next = -1e9;                    // no other one before this
    uint32_t looks = 0;                    // so far
    glm::vec3 at = {};                     // what is looked at, seen from between the eyes as the recording holds the head
    bool gone = false;                     // it is behind them now, and `at` stays where it was last
};
struct Glances {
    std::vector<Face> faces;
    std::vector<Glance> each;              // one per face
    double clock = -1e9;                   // of the last step
};

// Every face in the scene whose joints have the names of the library our people come from: "Head", "LEye", "LEyeBlinkTop" and so on.
Glances glances_find(const ModelData& data);

// `worlds`: of all nodes, as the recordings have them; heads, eyes and lids are turned away from there. visitor: whom they may look at.
void glances_step(Glances& glances, double time, glm::vec3 visitor, std::vector<glm::mat4>& worlds, uint32_t mistake = 0);

// Where an eye looks, seen from its face: degrees to the left, and up.
glm::vec2 eye_direction(const Face& face, size_t eye, const std::vector<glm::mat4>& worlds);

// Deliberate mistakes (--set break=N).
constexpr uint32_t kBreakNeverLetsGo = 622;    // whoever is looked at is followed all around the head
constexpr uint32_t kBreakHeadAtOnce = 623;     // the head goes as quickly as the eyes, and with them
constexpr uint32_t kBreakLooksOnHeldClock = 624;   // eyes follow the camera although the clock stands
constexpr uint32_t kBreakLidsStay = 625;       // the lids stay where they are when the eyes look down
