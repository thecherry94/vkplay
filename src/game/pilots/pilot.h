// Somebody who flies by himself: sees the world and makes inputs, as a hand on the controls does. He knows nothing that a player
// could not see, and his ship does nothing that a player's could not do.
//
// He is not a good shot on purpose. He sees late that somebody flies another way, and his hand wobbles: how much, says his skill.
#pragma once

#include "game/sim/world.h"

struct RockGrid;
struct Tuning;

struct Pilot {
    uint32_t ship = 0;
    float skill = 0;                     // 0..1
    // Attack, and Help: somebody who attacks somebody else. BreakOff: away from there, behind a rock if there is one. Position: close by, until
    // it is his turn. Dodge: a missile is after him.
    enum class Aim : uint8_t { Position, Attack, BreakOff, Help, Dodge } aim = Aim::Position;
    uint32_t whom = 0;                   // 0: nobody
    double until = 0;                    // the time (steps * kStep) at which this ends at the latest
    bool has_shot = false;               // since this attack began: nobody turns back before
    double offers = 0;                   // until then he flies straight on after an attack, as a chance for whoever he has attacked
    double lit = 0;                      // seconds for which a Lancer has shown his lamp in this attack
    double rested = 0;                   // since when he has not attacked: whoever has waited longest is next

    uint64_t chance = 1;                 // his own, so that what he does depends on nobody else's luck
    glm::dvec3 seen_speed = {};          // the speed that he thinks his target has
    glm::dvec2 wobble = {}, wobble_to = {};      // of his hand, of its full size
    double wobble_until = 0;
    glm::dvec3 way = {};                 // the direction that he has decided for,
    double way_until = 0;                // and when he looks again
    bool way_is_long = false;            // nothing is in it for a long while: he may boost
    glm::dvec3 refuge = {};              // where he goes when he breaks off
    // Among walls: inside something one can fly into, or after somebody who is.
    bool inside = false, his_inside = false;
    bool round = false;                  // what he wants is behind a wall: he flies to `via` first
    glm::dvec3 via = {};
    double via_until = 0, via_long = 0;  // when he looks again; metres of the whole way
    bool hunts = false;                  // he has torn somebody out of fast flight, and bursts after him wherever he drifts
    int64_t behind = -1;                 // the number of the rock that he wants between him and the other
    bool operator==(const Pilot&) const = default;
};

// How a kind of ship is flown. A Light one sits behind somebody. A Lancer comes from far away, straight and fast, shows a lamp before he shoots, flies past, and turns only far behind. Gnats come close, all at once, and
// are back at once. A Bulwark hardly goes away: it keeps its bow towards him.
constexpr float kThrowsFlares = 0.7f;     // of a pilot's skill: from there on he throws flares at guns too, not only at missiles
constexpr double kLancerShows = 1.2;     // seconds of the lamp before his first shot
constexpr double kLancerFrom = 1300;     // metres: closer than that he does not begin

bool attacks(const Pilot& pilot);        // Attack or Help

// What his hands do in this step. Changes what he is up to when an attack is over or a missile comes; whom to attack next
// is not for him to say (fight.cpp).
ShipInput pilot_fly(Pilot& pilot, const World& world, const RockGrid& rocks, const Tuning& tuning);

// To be called when ships are gone: he forgets them.
void pilot_forgets(Pilot& pilot, const World& world);
