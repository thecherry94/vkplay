// People in the streets, and whoever else walks on feet. A text file beside a model says who
// is there and what they do: walk along a way, stand, look about, turn, walk on. The bodies and their
// recorded movements come from a glTF file of their own, the cast.
//
// All of it is a function of time: where somebody is and how they stand follows from the clock alone. So a
// film is the same every time, and somebody nobody has looked at for a minute is right again at once.
//
// A recording walks straight ahead, over ground that is flat. Ours has bends and kerbs. So a person's whole round is
// gone through once, when the scene is made, and every place where a foot stands is written down: a print. While
// it is drawn, the body follows the way, each foot keeps to its prints, and the knees do the rest.
#pragma once

#include "base/animation.h"
#include "base/free_ground.h"

#include <array>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

struct ModelData;
struct PictureSettings;

// ---- The text -----------------------------------------------------------------

// book-begin: people-file
struct ActLine {
    enum class Kind { Stands, Walks, Turns } kind = Kind::Stands;
    std::vector<std::string> does;     // stands <movement> ...: one after the other
    std::vector<glm::vec3> through;    // walks x y z  x y z ...: from where one is through these points; y: the ground there
    float yaw = 0;                     // turns <yaw>
};
// What somebody has in a hand.
struct Load {
    std::string thing, hand, held;
};
struct PersonLine {
    std::string name, body;            // person <name> <body of the cast>
    std::string gait = "walk_neutral"; // gait <movement> [speed, 1 = as recorded]
    float speed = 1;
    float tall = 1;                    // tall <times>
    float begins = 0;                  // begins <seconds>: so far into the round when the clock starts
    float takes = 0;                   // takes <seconds>: the whole round, everything a little faster or slower for it. If the rounds of two
                                       //   people have a common multiple, whoever has not met by then never will. 0: as long as it takes
    std::string carries, held;         // carries <thing of the cast> <joint> <movement whose arm holds it>
    std::string hand;
    std::array<Load, 2> only_then;     // carries ... dry, carries ... rain: at the end of the line. Instead of the one above
    std::array<bool, 2> comes = {true, true};      // comes dry, comes rain: only then
    std::string talks;                 // talks <movement> [x z]: head and arms do that while they walk, and now and then they look at whoever walks
    glm::vec2 beside = {};             //   beside them, always so many metres away: two who go the same round, one of them a little to the side
    glm::vec3 tint = glm::vec3(1);     // tint r g b: the clothes' colour times this
    glm::vec3 trousers = glm::vec3(1); // trousers r g b: the same for trousers, skirt and shoes
    glm::vec3 hair = glm::vec3(1);     // hair r g b
    bool drenched = false;             // drenched: out in the rain for a long time, without an umbrella; if it rains, their clothes are wet
    glm::vec3 from = {};               // from x y z yaw: where the round begins, and ends
    float yaw = 0;
    bool rests = false;                // feet <forward> <up>: for somebody on a high stool. The ankles are so far before the hips, the soles so far above
    glm::vec2 feet = {};               //   the place in `from`: on the ring between the legs of the stool
    std::vector<ActLine> acts;
    std::vector<glm::vec3> round;      // instead of the last two: round x y z  x y z ...: a closed way, for ever
};
struct PeopleLines {
    std::vector<std::string> casts;    // cast <file>, from the assets folder. One that is not there is left out with its people
    std::vector<PersonLine> people;
    std::string ground;                // ground <picture beside this file> <x> <z> <metres>: where there is room beside the ways (free_ground.h), from which
    glm::vec2 ground_corner = {};      //   corner on, and how large each square is
    float ground_square = 0.2f;
};
// # starts a comment. On false `line` is the one that is wrong, and `out` stays as it was.
bool parse_people(std::string_view text, PeopleLines& out, uint32_t& line);
// The same line without what is only for other weather.
PersonLine line_today(PersonLine line, bool rains);
// book-end: people-file

// ---- What a cast can do ----------------------------------------------------------

// Something that stands on the ground: a place, and a turn to the left. Its own coordinates look along -z.
struct Footing {
    glm::vec3 at = {};
    float yaw = 0;                     // radians
    glm::vec3 operator()(glm::vec3 p) const;
    Footing operator*(const Footing& inner) const;
    Footing inverse() const;
};

// A foot stands from here to there, in seconds of the movement, at this place of the recording: where it is at `calm`, in
// the middle of the time in which all of the sole is on the ground. Not `flat`: that time is not part of the movement.
struct Stand {
    float from = 0, to = 0, calm = 0;
    bool flat = false;
    Footing place;
};
struct Movement {
    uint32_t clip = 0;                 // of People::moves
    float length = 0;
    bool strides = false;              // ends as it begins, but further on: can be repeated without end
    bool blinks = false;               // the eyes are closed at some time. If not, the face is as good as still
    Footing begin, end;                // where the hips are, and how they are turned
    std::vector<std::vector<Stand>> feet;  // one list per leg
};
// A joint called "foot_..." is one; what it hangs on is the shin, and that hangs on the thigh.
struct Leg {
    uint32_t thigh = 0, shin = 0, foot = 0, toes = 0;      // joints
};
struct Skeleton {
    std::string name;                  // of its first joint
    uint32_t first = 0, count = 0;     // joints: nodes of People::moves, parents first
    std::vector<NodePose> rest;        // per joint, in the pose the skeleton was made in
    std::vector<glm::vec3> places;     // where that puts it
    std::vector<Leg> legs;
    std::vector<bool> face;            // per joint: whether it hangs on "Head", such as eyes, lids, lips and brows. Empty: there are no eyes
    std::array<uint32_t, 2> lids = {}; // of the left eye, above and below
    std::vector<std::pair<std::string, Movement>> movements;
    const Movement* movement(std::string_view name) const;
};

// ---- A round, worked out -----------------------------------------------------------

constexpr float kWayStep = 0.05f;
struct Way {
    std::vector<glm::vec4> at;         // x, y, z, yaw every kWayStep metres; y jumps at a kerb
    float length = 0;
    bool closed = false;
    glm::vec4 operator()(float metres) const;
};

// Part of a round: one movement, played once.
struct Stretch {
    double begin = 0;                  // seconds since the round began
    uint32_t movement = 0;             // of the skeleton
    float speed = 1;
    uint32_t way = kNoNode;            // along which it goes; kNoNode: it stays with `place`
    Footing place;                     // the recording's coordinates in the world; on a way, in a street that is straight
    float stretched = 1;               // metres on the way for each of the recording
    float turns = 0;                   // radians more than recorded
    std::vector<uint32_t> prints;      // per leg: which print its first stand here is
    std::vector<std::vector<Footing>> places;      // per leg where the recording has it: the print before that one, all its stands here, the print after them
};
struct Print {
    double from = 0, to = 0;           // seconds since the round began
    Footing place;                     // y: the ground there
    uint32_t way = kNoNode;            // on which way that is,
    float ahead = 0;                   //   and how many metres along it
};
// Joints that follow another recording than the rest of the body, in time with the clock.
struct Loan {
    uint32_t movement = 0;             // of the skeleton
    std::vector<bool> joints;          // which of its joints
    double ahead = 0;                  // seconds: where the recording is when the clock starts
    bool face = false;                 // only while the round's own recording has a still face
    glm::vec2 beside = {};             // x and z from here to somebody at whom neck and head turn together, now and then. 0: nobody is there
};
struct Person {
    std::string name;
    uint32_t number = 0;               // which one of the text: no two faces do the same at the same time
    uint32_t skeleton = 0;
    uint32_t first_node = 0;           // its joints in the scene's AnimationData::nodes
    float tall = 1, begins = 0;
    double length = 0;                 // of its round
    std::vector<Way> ways;
    std::vector<Stretch> stretches;
    std::vector<std::vector<Print>> prints;    // per leg; before them the last one of the round before, after them the first of the next
    std::vector<Loan> loans;           // the arm that holds something, and a face
    std::vector<bool> borrows;         // per joint: whether it never follows the round itself. Empty: none
    bool rests = false;                // the feet are on the ring of a high stool
    uint32_t mistake = 0;
};
struct People {
    AnimationData moves;               // all movements of all casts, one skeleton each
    std::vector<uint32_t> joint_of;    // per moves.rest: which joint of its skeleton it is
    std::vector<Skeleton> skeletons;
    std::vector<Person> persons;
    FreeGround ground;                 // beside their ways. Nothing in it: nobody can leave theirs
};

// book-begin: detour
// Somebody may leave their way a little: around whoever stands there (going_round.h). It swings out, runs beside the way, and comes back.
struct Detour {
    uint32_t way = kNoNode;
    float middle = 0;                  // metres along the way: where it is widest
    float aside = 0;                   // to the right, there
    float flat = 0;                    // so far before and behind that it stays as wide,
    float before = 1, after = 1;       //   and so far it takes to get there, and back. before = 0: they are there already, nobody walks what lies behind
    float stepped = 1;                 // below 1: somebody who stands is just stepping aside, on the spot, one foot after the other. 0: nothing has moved yet
};
constexpr float kSideStride = 0.36f;   // metres to the side with one step
// What is different from what the clock says.
struct Going {
    double late = 0;                   // seconds: they have stood still for so long
    float still = 0;                   // 0 to 1: they stand and wait, with arms and head of somebody who does
    std::vector<Detour> detours;
    const FreeGround* ground = nullptr;    // how high the ground is beside the way
};
// book-end: detour
// Metres to the right of a way, `ahead` metres along it.
float detour_at(const std::vector<Detour>& detours, uint32_t way, float ahead, const Way& line);
// Where somebody is on their way; `way` is kNoNode while they stand somewhere.
struct OnWay {
    uint32_t way = kNoNode;
    glm::vec3 at = {};                 // the hips, without any detour; y: some ground
    float ahead = 0;
    float decided = 0;                 // metres along the way up to which each foot has its place already: where it stands, or where it is about to come down
    bool both_feet = true;             // on the ground
};
OnWay person_on_way(const People& people, const Person& person, double time);

// Reads out of a cast's movements what each foot does. Empty: fine, otherwise what is missing.
std::string skeletons_find(People& people);
// Whoever walks was recorded with a face like a mask. So they borrow one from somebody who only stands there, for half a minute, and blinks and glances about.
constexpr const char* kFaceMovement = "idle_neutral_05";
// Works out a round. Empty: fine; `out` needs its number, nothing else. The nodes are given to it later.
std::string person_plan(const People& people, const PersonLine& line, uint32_t skeleton, Person& out, uint32_t mistake = 0);
// The first movement in a line that this skeleton has not learnt: its cast is older than the text. Empty: it knows them all.
std::string not_learnt(const Skeleton& s, const PersonLine& line);
void person_poses(const People& people, const Person& person, const std::vector<MovingNode>& nodes, double time, std::vector<NodePose>& poses, const Going* going = nullptr);
// Every joint of everybody at that moment. `poses` belongs to the scene's `nodes` and has everything else already. `goings`: one for each person, or none.
void people_poses(const People& people, const std::vector<MovingNode>& nodes, double time, std::vector<NodePose>& poses, std::span<const Going> goings = {});

// ---- Into a scene ------------------------------------------------------------------

// Reads people.txt beside the model and puts everybody in it into `data`: like something the model's file had brought along.
// Without that file, or without a cast, nothing changes. False: there is something, and it is damaged.
bool people_of_model(const std::filesystem::path& model, ModelData& data, const PictureSettings& pictures, bool rains = false, uint32_t mistake = 0);

// The same in two steps: the first reads, and another thread can do it while this one reads the model.
struct PeopleRead {
    PeopleLines lines;
    std::vector<ModelData> casts;          // none: nobody is there
    std::shared_ptr<People> people;        // what the casts can do; nobody does it yet
    bool damaged = false;
};
PeopleRead people_read(const std::filesystem::path& model, const PictureSettings& pictures);
void people_know(PeopleRead& read);        // `people`, from `casts`
bool people_join(ModelData& data, const PeopleRead& read, bool rains = false, uint32_t mistake = 0);

// Deliberate mistakes (--set break=N).
constexpr uint32_t kBreakAllWeathers = 900;    // everybody comes, whatever the weather
constexpr uint32_t kBreakHangingFeet = 901;    // feet of whoever sits on a stool stay where they were recorded, on a chair
constexpr uint32_t kBreakTalksToNobody = 902;  // whoever talks while they walk looks straight ahead
constexpr uint32_t kBreakNoPrints = 480;       // feet go with the body, wherever the recording has them
constexpr uint32_t kBreakKerbs = 481;          // nobody notices a kerb
constexpr uint32_t kBreakOpenRounds = 482;     // a round ends where its last step happens to end
constexpr uint32_t kBreakArmNotBorrowed = 483; // whoever carries something lets the arm hang
constexpr uint32_t kBreakOneForAll = 484;      // everybody is bent by the joints of the first
constexpr uint32_t kBreakStillFaces = 620;     // nobody borrows a face
constexpr uint32_t kBreakOneClock = 621;       // all of them borrow the same moment of it
