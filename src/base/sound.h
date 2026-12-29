// Sounds at places: whoever listens sits where the camera is. One small library (miniaudio) opens the device and mixes nothing: that is done here, so it can be tested without a device.
//
//     sound_open(sounds, folder)                                 // every .wav in it, by its name without the end
//     sound_play(sounds, "explosion", place, 1.0f);              // from the next piece of sound on
//     Handle engine = sound_loop(sounds, "engine", place, 0.3f); sound_change(sounds, engine, place, 0.5f, 1.2f); sound_stop(sounds, engine);
//
// Without a device everything can be called as before, and nothing is heard. Space carries no sound; a ship's computer makes these up, so that its pilot hears what is around.
#pragma once

#include "base/handle.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

struct SoundPlace {
    glm::vec3 at = {};
    bool own = false;               // in one's own ship: from no direction, and never farther away; `at` does not count
};
struct SoundMixer;                  // sound.cpp
struct Sounds {
    std::shared_ptr<SoundMixer> mixer;
};
constexpr int kSoundRate = 48000;   // of the output; files may have any
constexpr uint32_t kMostVoices = 64;

// Reads the files. device: also opens the loudspeakers; if there are none, one line in the log. False: no file could be read; everything below then does nothing.
bool sound_open(Sounds& sounds, const std::filesystem::path& folder, bool device);
void sound_close(Sounds& sounds);

void sound_play(Sounds& sounds, std::string_view name, SoundPlace place, float loud, float pitch = 1);
Handle sound_loop(Sounds& sounds, std::string_view name, SoundPlace place, float loud, float pitch = 1);
bool sound_change(Sounds& sounds, Handle loop, SoundPlace place, float loud, float pitch);      // it glides there
bool sound_stop(Sounds& sounds, Handle loop);                                                   // it fades out
// Something that has just been made, once: a voice, `rate` samples a second. Two at a time; a third one ends the oldest. Returns what sound_stop takes.
Handle sound_say(Sounds& sounds, std::vector<float> samples, int rate, SoundPlace place, float loud);
void sound_shift(Sounds& sounds, glm::vec3 by);                                                 // the middle of the world has moved (Stage::shift)
void sound_ears(Sounds& sounds, const glm::mat4& view, float loud);                             // loud: of everything

// What the device is given: left and right in turns, `frames` of each. Also for tests.
void sound_mix(Sounds& sounds, float* out, uint32_t frames);
uint32_t sound_voices(const Sounds& sounds);        // how many are heard just now
