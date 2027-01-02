// What a pilot reads. The scene fills in the facts, hud_draw only draws them: hud.cpp what lies over the world in flight, hud_marks.cpp the marks in it, hud_parts.h the
// instruments, hud_cockpit.cpp how they lie in the cockpit, hud_screens.cpp what one stops to read, pen.h how all of it looks.
#pragma once

#include "game/life/desk.h"
#include "game/life/workshop.h"
#include "game/sim/world.h"

#include <glm/glm.hpp>

#include <string>
#include <vector>

struct HoloSource;
struct ImDrawList;
struct Journey;
struct Seat;
struct ShipOutline;

// Where the mark for a thing belongs. x and y in the units of `size`.
struct EdgeMark {
    glm::vec2 at = {};
    bool inside = false;        // it is in the picture, and that is where; otherwise this is the point of the edge that lies in its direction
    glm::vec2 towards = {};     // on the screen, y down, of length 1, from the middle to it
};
// view_proj: of the camera, with y down as Vulkan has it. margin: how far the edge lies from that of the picture, as a share of its height.
EdgeMark edge_mark(const glm::mat4& view_proj, glm::vec3 place, glm::vec2 size, float margin = 0.06f);

struct Pen;
struct HoloSource;
struct HudFacts {
    HoloSource* holo = nullptr;             // pictures of ships and things, as lines of light (holo.h); nullptr: there are none
    unsigned long long blurred = 0;         // ImTextureID: the picture without the displays, out of focus (ui_backdrop)
    glm::mat4 view = glm::mat4(1);          // of the camera
    float fov_y = 60;
    bool alive = false, first_person = false;
    bool seated = false, looks_around = false;      // he sits in the cockpit, and most of it stands on its screens; his head is turned
    glm::mat4 cockpit = glm::mat4(1);               // the ship's own frame in the world
    const Seat* seat = nullptr;                     // where its screens are; there while he is seated
    glm::vec3 aim = {};                     // a place on the line on which the weapons shoot
    bool helped = false;                    // and it lies on an enemy
    float hit = 0;                          // 1: a shot of ours has just landed, going down to 0
    glm::vec2 pointer = {};                 // as in Controls
    bool drifting = false, boosting = false, overheated = false;
    Arms arms;                          // what is in his hatches
    int turrets = -1, turrets_all = 0;  // of a corvette: how many are left, and how many it had; -1: he sits in a fighter
    float long_gun = 1;                 // how far that has loaded
    int set = 0;                        // of his guns: which one he has in hand,
    float set_new = 0;                  // seconds that it is still worth a word,
    std::string guns_first, guns_second;                // what each button fires in it
    bool fixed = false, throws = false; // something in it looks where the nose does; something throws what has to be aimed ahead
    bool snaps = false;                 // a fixed gun meets somebody as he flies now
    glm::vec3 nose_at = {};             // a place far ahead of the nose
    float store = 1, dazzled = 0;       // energy for them; seconds that a flare still throws them off
    bool dry = false;
    float lance = 0;                    // how far a lance has taken its power, 0 to 1
    float speed = 0, throttle = 0, shield = 0, hull = 0, heat = 0;      // m/s; the others are shares
    float speed_most = 0;               // m/s that this ship reaches as it flies now, with boost if he boosts; 0: nobody knows
    uint32_t missiles = 0, flares = 0;
    bool racks = true;                  // can it carry missiles at all? If not, nobody counts them
    float charges = 0;                      // bursts that are stored, and how much of the next one
    int charges_most = 0;
    bool coughs = false;                // his engine, after a kick (sim/ability.h)
    bool bursting = false;
    std::string ability;                    // what the key B does in this ship; empty: nothing
    float ability_ready = 0;                // 1: he can use it
    int ability_in = 0;                     // seconds until then
    bool ability_on = false, open = false;  // it goes on; and his shield stops nothing just now
    float power[3] = {2, 2, 2};             // units for engines, weapons, shield; four at most
    float power_new = 0;                    // 1: it has just been changed, going down to 0
    int power_to = 0;                       // where to: 1, 2, 3; 4: evenly
    float armed = 0;                        // 0: his weapons are in the hull; 1: out and locked
    bool arming = false;                    // they are on their way out, or in
    float hurt = 0;                         // 1: something has just hit us, going down to 0
    bool missile_comes = false;
    float missile_in = 0;                   // seconds until the first of them is here; 0: nobody can say, since it gets no closer

    struct Other {
        glm::vec3 place = {};
        glm::vec3 low = {}, high = {};      // its box in its own frame, metres; both the same: nobody knows, and half_long has to do
        glm::mat3 turned = glm::mat3(1);    // its own axes in the world
        std::string ship;                   // what he flies: "Marabou"
        float metres = 0, shield = 0, hull = 0, half_long = 9;
        bool ours = false, target = false, heavy = false;
        bool armed = false;                 // his weapons are out, or coming
        const char* stands = nullptr;       // what it is, if it cannot fly: "turret"
        std::string hold;                   // what is in his hold, once one has looked
        int feels = -1;                     // what his people think of the player: 0 hostile to 4 trusted; -1: nobody asks
        bool caught = false;                // with something that is in no paper
        std::string name, note;             // of somebody who only has his own business: who he is, whom he belongs to and what he does
    };
    std::vector<Other> others;
    std::vector<glm::vec3> passers;          // whoever only passes: on the radar, and nowhere else
    struct Body {                           // a ship from above, or from the side (ShipOutline), with what it is made of
        const ShipOutline* outline = nullptr;       // nullptr: it is not shown
        ShipKind kind = ShipKind::Fighter;
        glm::mat3 turned = glm::mat3(1);            // its own axes in the world
        std::string title, note, pilot;             // "Skua", "raider", and who flies it, once he has said something
        float shield = 1, hull = 1;
        struct Part {
            std::string name;
            glm::vec2 at = {};              // in the outline, metres
            float radius = 1, whole = 1;
        };
        std::vector<Part> parts;
        int chosen = -1;                    // the part he aims at
        int mending = -1;                   // the one that somebody on board works on,
        float mended_in = 0;                // and for how many seconds more
    } theirs, own, own_ship;                        // own: only while something is wrong with it; own_ship: always
    bool part_seen = false;                 // that part, in the world
    glm::vec3 part_at = {};
    float air = -1;                         // seconds that he can still breathe; below 0: his life support works
    bool has_lead = false;
    glm::vec3 lead = {};                    // where to aim the gun at the target
    float lock = 0;                         // 0 to 1: how far the missile's aim has come

    int wave = 0, waves = 0, enemies = 0;
    float next_wave = 0;                    // seconds; 0: one is here
    float outside = 0;                      // seconds that one has been too far away
    float outside_most = 20;
    enum class End : uint8_t { None, Won, Lost } end = End::None;
    float since_begin = 0;                  // seconds
    bool keys = false;                      // all keys are listed
    bool hints = false;                     // what to do next is said, for whoever is new or has asked

    bool under_way = false;                 // no waves: one travels
    struct Break { std::string name; glm::vec3 place = {}; double metres = 0; float hull = 1, shield = 0; };
    std::vector<Break> breaks;              // what he is asked to break now
    std::string night;                      // in the first night: his task, in place of all goals
    struct Ward { bool on = false; float shield = 0, hull = 1; } ward;       // the Meridian, as long as she has to be kept
    bool may_skip = false;                  // it has just begun: he is told how to leave it out
    float skips = 0;                        // 0 to 1: how long he has held the key for that
    int in_line = 0;                        // of the great beam: 1 close to it, 2 in it
    float black = 0;                        // before his eyes
    std::vector<std::pair<std::string, float>> epilogue;       // what he reads there, and how bright each line is
    std::string practice;                   // what stands at the top in place of all goals: this fight is for nothing
    struct Goal {
        std::string name, what;             // what: such as "mine at Pell"; of a signal what it says it is
        glm::vec3 towards = {};             // a direction, from the camera
        double metres = 0;
        float seconds = 0;                  // until one is there, if one flies there now; 0: nobody knows
        bool chosen = false, in_the_way = false;        // a planet stands before it
        int danger = 0;                     // who comes when raiders come on the way there (danger_of_way), and in a word
        const char* danger_word = "";
        bool signal = false, looked_at = false, take = false;              // something beside the way; the nose is on it: the drive brakes for it, and the key makes it the goal; and there is something to be had, now, in its middle
    };
    std::vector<Goal> goals;
    struct Gate {                           // the first ring of a lane
        std::string name;
        glm::vec3 towards = {};
        double metres = 0;
        bool to_goal = false;
        bool back_in = false, dark = false;     // the ring by which one gets into a lane again: an arrow shows it, too; and raiders hold it
    };
    std::vector<Gate> gates;
    struct Neighbour {                      // a smaller station
        std::string name;
        glm::vec3 place = {};
        double metres = 0;
        float seconds = 0;                  // on the highway: until he passes it
        bool wanted = false;                // he has promised to go there
        bool patrol = false;                // no station, but a group of ships that keeps the peace
    };
    std::vector<Neighbour> neighbours;
    bool carried = false, highway = false;  // he is on the highway; there is one near enough to be shown
    glm::vec3 highway_at = {};
    double highway_metres = 0;
    float rides = 0;                        // seconds until the lane ends in which one is; 0: in none
    glm::vec3 nose = {0, 0, -1};            // which way the ship looks
    std::string beside;                     // the place that one is at,
    float clear_in = 0;                     // and so many metres farther out the fast drive can be used; 0: here already
    enum class Caught : uint8_t { No, Hunted, Pulls } caught = Caught::No;     // raiders, in fast flight
    int raiders = 0;
    std::string rank;                       // such as "veterans"
    float behind = 0;                       // metres, while they hunt
    glm::vec3 way_out = {0, 0, -1};         // a direction
    float balance = 0.5f, held = 0, jerk = 0;       // as in Pull
    float dead = 0;                         // 1: nothing on board works, 0: all of it. Then the lines flicker
    bool fast = false, cruise = false;      // cruise: no more than that, around a place
    float loads = 0, charged = 0;           // shares
    float drive_out = 0;                    // seconds before the drive can be loaded again
    std::string says;                       // what the drive has just said
    struct Radio {                          // somebody talks
        std::string who, words;
        float typed = 0;                    // 0 to 1: so much of it is there to be read
        float fades = 0;                    // 1, and at the end down to 0; 0: nobody talks
        bool cut = false;                   // whoever said it is gone
        bool civil = false;                 // somebody who works here, no raider
        std::vector<float> loud;            // of the last moments, the newest last, 0 to 1
    } radio;
    struct Task {                           // what is worth doing here: seen through every wall, and found from everywhere
        std::string name, note;             // note: why, or how long there is time
        glm::vec3 place = {};
        double metres = 0;
    };
    std::vector<Task> tasks;
    struct Station {                        // the one that would hear him now
        bool on = false, chosen = false;
        std::string name, note;             // note: "Port"
        int feels = -1;                     // as in Other
        glm::vec3 place = {};
        double metres = 0;
    } station;
    struct Dock {                           // he flies into a berth
        bool on = false, held = false;      // held: the station flies, or he lies there
        std::string what;                   // while it is held: "automatic approach"
        float left = 0, limit = 0;          // metres to go, and m/s that are asked for
        glm::vec2 beside = {};              // metres that he is right of the line, and above it
    } dock;
    // The hall below the pad (game/life/workshop.h).
    struct Shop {
        bool on = false, ready = false;     // ready: the ship stands, and there is something to choose
        float dark = 0;                     // before the eyes, 0 to 1; also just after he has come up again
        bool inside = false, good = true;
        int card = 0, bay = 0, offer = 0;
        std::string where, says;
        WorkshopSeen seen;
        struct Mark { int bay = 0, many = 0; glm::vec3 place[2] = {}; float seen[2] = {1, 1}; };        // where a part of his ship is, in the ship's own frame: once, or at both sides. seen: 0 where the hull hides it
        std::vector<Mark> marks;
        glm::mat4 view_proj = glm::mat4(1);     // from that frame into the picture
        struct Budget { std::string name; float now = 0, with = 0, most = 1; std::string unit, note; };        // as Pen::Limit: of what this ship has only so much, and what the chosen part would take of it
        std::vector<Budget> budgets;            // energy, weight, heat. Empty as long as the game does not know them: then the numbers of the ship have their place
    } shop;
    struct Desk {                           // the screen of the station where he lies (game/life/desk.h)
        bool on = false;
        bool home = false;                  // only the cards
        int card = 0, page = 0, row = 0;
        DeskSeen seen;
        std::string says;
        bool good = true;
    } desk;
    std::string purse, hold;                // "1,240 credits", "3 / 12 t"
    float fuel = 1;                         // share of the tank
    float limit = 0;                        // m/s that are allowed here, while the drive runs; 0: as much as it can
    std::vector<std::pair<std::string, std::string>> jobs;      // what he has promised, and how it stands; a note that begins with DONE: only the money is missing
    std::string paid, paid_for;                             // while he is docked: what has been paid when he landed, and for what
    std::vector<std::pair<std::string, bool>> tidings;      // and what has come of it; good or not
    float scan = 0;                         // 0 to 1: how far one has looked into the target's hold
    bool may_scan = false, may_hail = false;        // the keys for it are worth telling
    std::vector<std::string> choices;       // what one can say; empty: one does not talk
    struct Talk {                           // with whom
        std::string who, note;              // note: whose, what and how far
        int feels = -1;                     // as in Other
    } talk;
    std::vector<std::pair<std::string, int>> news;          // what somebody thinks has changed by that much
    float says_share = 0;                   // 1 when it says so, fading
};
std::string how_far(double metres);           // "1.1 km"
// What to do next to get to that goal, in a few words; nothing once one is there.
std::string goal_advice(const HudFacts& facts, const HudFacts::Goal& goal);
// What lies under the pointer (pixels) on the screen of a station; -1 and 0: nothing. button: of the chosen row, 1 the main one, -1 the other. Trade: tonnes that stand there in the bar, and -1 and 1 on the keys for fewer and more.
struct DeskAt {
    int card = -1, row = -1, button = 0, tonnes = 0, amount = 0;
    bool back = false;
    bool nothing() const { return card < 0 && row < 0 && button == 0 && tonnes == 0 && amount == 0 && !back; }
};
void desk_facts(const Journey& journey, HudFacts& facts);       // desk_facts.cpp: what the station says now, and what he has just been paid
struct ShopAt { int card = -1, bay = -1, offer = -1; bool back = false, takes = false, turns = false; };       // what lies under a pointer there; in pixels
// Large cards side by side at the foot of the picture: the few places where one can go from here. The same at a station and in the hall below.
int card_at(size_t many, glm::vec2 size, glm::vec2 pointer);
void hud_cards(Pen& pen, const std::vector<Card>& cards, int chosen, int under, const char* goes);
bool on_way_back(glm::vec2 size, glm::vec2 pointer);    // where Esc stands on every screen
void hud_hints(Pen& pen, std::initializer_list<std::pair<const char*, const char*>> keys);      // the line at the very foot
void hud_pointer(Pen& pen, glm::vec2 at);
ShopAt shop_at(const HudFacts::Shop& shop, glm::vec2 size, glm::vec2 pointer);
HudFacts::Shop shop_facts(const Journey& journey, const glm::mat4& view_proj);          // workshop_shown.cpp: all of it, as the game has it now. view_proj: as Shop::view_proj
DeskAt desk_at(const HudFacts::Desk& desk, glm::vec2 size, glm::vec2 pointer);

void hud_radio(const HudFacts& facts, Pen& pen);
void hud_talk(const HudFacts& facts, Pen& pen);
void hud_desk(const HudFacts& facts, Pen& pen);
void hud_draw(const HudFacts& facts, ImDrawList& list, glm::vec2 size);
