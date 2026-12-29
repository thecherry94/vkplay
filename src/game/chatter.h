// What raiders say on the radio while one deals with them. Nobody decides anything by it: it listens to what happens in a Journey and finds words for some of it, one at a time and not too
// often. Each ship keeps its name and its voice; the voices are nonsense (base/voice.h), so the words are to be read.
//
//     if (const auto said = chatter_hears(chatter, journey, events, seconds)) ...        // once for each picture
#pragma once

#include "game/journey.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct Said {
    std::string who;                    // such as "Harker"
    std::string words;
    uint32_t ship = 0;                  // whose voice it is; 0: somebody in the nest
    uint32_t voice = 0;                 // any number: the same one sounds the same
    bool cut = false;                   // it ends in the middle, with whoever has said it
    bool civil = false;                 // somebody who works here, no raider
    bool quiet = false;                 // to be read only: Philipp, 2026-12-29: "The less important messages can be displayed without the audio"
};

// What there are words for.
enum class Topic : uint8_t { Spotted, WaveOut, Attacks, HurtsYou, LosesShield, Dies, LosesFriend, YouDie, YouComeIn, Follows, TurretGone, DishGone, ReactorHit, Dark, Calls, HelpComes, Hunts, Pulls, TornOut, GotAway, Missile, HitsWall, Waits, Beaten, Robbed, Trap, kCount };

struct Chatter {
    double quiet_for = 1e9;             // seconds since the last one was finished
    double talks_for = 0;               // seconds that the present one still takes
    int weight = 0;                     // of the present one: only something heavier interrupts it
    uint64_t chance = 1, names = 1;     // names: another number, other names
    std::array<uint64_t, static_cast<size_t>(Topic::kCount)> used = {};      // which lines of a topic have been said: each once before any comes again
    std::vector<uint32_t> met;          // ships that have said something already, in that order
    uint32_t last = 0;                  // which ship
    uint32_t asked = 0;                 // a craft that waits for an answer (life/talk.h)
    double greeted = -1e9;              // when a patrol has last spoken to the player, seconds of Life
    double next_talk = 12;              // seconds of silence until somebody around a station says something
    bool inside = false, was_alive = false, reactor_hurt = false;
    size_t turrets = 0;
    double looks = 0;                   // seconds until it is asked again whether the player is inside
};

std::optional<Said> chatter_hears(Chatter& chatter, const Journey& journey, const std::vector<Event>& events, double seconds);

std::string chatter_name(size_t which, uint64_t seed);       // which: the how manieth of those who have spoken
size_t chatter_lines(Topic topic);
std::string_view chatter_line(Topic topic, size_t which);
// How long such a line stays: as long as it takes to read it.
double chatter_lasts(std::string_view words);
