// Somebody talks on a bad radio, and nobody can make out a word: the melody and the rhythm of a sentence, its question or its shout, without its language. Computed, not recorded: a buzz as vocal
// cords make it, through three filters that move as a mouth does, then through a small loudspeaker. The same words with the same voice give the same sound.
//
//     sound_say(sounds, voice_gibberish("Who turned off the lights?", {.which = 7}), kVoiceRate, {.own = true}, 0.5f);
#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

constexpr int kVoiceRate = 24000;       // samples a second

struct VoiceWish {
    uint32_t which = 0;                 // whose voice: how deep, how large a head, how fast, how rough
    bool cut = false;                   // it ends in noise, in the middle
};
std::vector<float> voice_gibberish(std::string_view words, const VoiceWish& wish);
// How loud it is over time, 0 to 1, `steps` a second: for drawing it.
std::vector<float> voice_envelope(const std::vector<float>& samples, int steps);
