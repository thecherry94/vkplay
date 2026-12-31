// The cockpit in first person: where its parts are, what lights it, and where the glass of its screens is. Each kind of ship has a room of its own (Philipp, 2026-12-31), or borrows that of the Sparrow until it has one.
// The models are tools/space/cockpit.py and cockpit_<ship>.py; a place here and the same place there belong together. All of it is in the ship's own frame, metres; the places in a Seat are counted from the pilot's eyes.
#pragma once

#include "base/free_lamps.h"
#include "game/sim/world.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <vector>

// What the pilot does and what happens to him, as far as one sees it in here.
struct CockpitState {
    glm::vec3 turn = {};            // ShipInput::turn: nose up, nose left, roll
    float throttle = 0;             // 0 to 1
    float alarm = 0;                // 0 to 1: how badly things stand; from a half on a red lamp turns
    float power = 1;                // 0: nothing on board works, and it is dark
    double clock = 0;
};

// A flat piece of glass: its middle, the way to its right and upper edges.
struct Glass {
    glm::vec3 middle = {}, right = {}, up = {};         // of half its width, of half its height
    glm::vec3 at(glm::vec2 p) const { return middle + p.x * right + p.y * up; }        // p from -1 to 1
};
enum class Screen : uint8_t { Middle, Left, Right, SideLeft, SideRight, kCount };

// book-begin: seat
struct SeatLamp {
    glm::vec3 place = {}, ahead = {};
    float cone = 0;                 // half its angle, degrees; 0: there is no lamp
    glm::vec3 light = {};           // a metre away
};
struct Seat {
    const char *room, *stick, *throttle;                // meshes
    const char *glass, *cabin;      // what one sees from outside: the panes, and who sits behind them; nullptr: its glass is painted
    bool own;                       // it is this ship's: then the ship itself is seen around it. If not, it is the Sparrow's, with the Sparrow's hull
    glm::dvec3 eyes;
    struct { glm::vec3 at; float wide, high; } screens[static_cast<size_t>(Screen::kCount)];         // each looks at the eyes
    glm::vec3 stick_at;             // the throttle is its mirror image
    glm::vec3 warnings;             // the lamps of trouble at the right; those at the left are their mirror image
    float warnings_wide;            // as many times larger than in the Sparrow
    glm::vec3 hologram;             // the middle of what floats over the hood
    glm::vec3 alarm;                // where the red lamp is
    glm::vec3 screen_light;         // what each large screen throws at him
    SeatLamp lamps[6];
};
// book-end: seat
const Seat& seat_of(ShipKind kind);
Glass screen_glass(const Seat& seat, Screen screen);

struct StickAndThrottle {
    glm::mat4 stick, throttle;
};
StickAndThrottle hands(const Seat& seat, const CockpitState& state);
// How badly things stand: a hull below three quarters, or air that runs out. air: seconds that are left, `whole` as long as nothing is wrong.
float alarm_of(float hull, double air, double whole);
// One's own laser, from its barrel on the wing to where it ends, both in the ship's frame. The barrels are three metres behind the pilot: whoever aims far to one side has the beam of the other wing go
// right through his head. So it passes him at the side, and this is the place where it turns: beside the picture, when he looks ahead.
glm::vec3 beam_turns_at(const Seat& seat, glm::vec3 barrel, glm::vec3 end);
// The screens and the few lamps in here, in the ship's frame.
std::vector<FreeLamp> cockpit_lamps(const Seat& seat, const CockpitState& state);
