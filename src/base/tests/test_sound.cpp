// Sounds at places, mixed into memory: no device is opened (base/sound.h).
//   test_sound <folder of the sounds> [device]      device: only says whether loudspeakers can be opened
#include "base/sound.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <numbers>
#include <thread>
#include <vector>

namespace {

int g_failures = 0;
void expect(bool ok, const char* what)
{
    if (ok) return;
    std::printf("FAIL %s\n", what);
    ++g_failures;
}

void write_tone(const std::filesystem::path& file, int rate, double seconds)
{
    std::vector<int16_t> s;
    for (int i = 0; i < static_cast<int>(rate * seconds); ++i) s.push_back(static_cast<int16_t>(16000 * std::sin(2 * std::numbers::pi * 440 * i / rate)));
    std::ofstream out(file, std::ios::binary);
    const auto put = [&](uint32_t n, int bytes) { for (int i = 0; i < bytes; ++i) out.put(static_cast<char>(n >> (8 * i) & 255)); };
    const auto size = static_cast<uint32_t>(s.size() * 2);
    out << "RIFF", put(36 + size, 4), out << "WAVEfmt ", put(16, 4), put(1, 2), put(1, 2), put(static_cast<uint32_t>(rate), 4), put(static_cast<uint32_t>(rate) * 2, 4), put(2, 2), put(16, 2), out << "data", put(size, 4);
    for (const int16_t v : s) put(static_cast<uint16_t>(v), 2);
}

struct Heard {
    float left = 0, right = 0, most = 0;
    int waves = 0;                  // how often the left side goes up through zero
};
Heard listen(Sounds& sounds, double seconds)
{
    std::vector<float> s(2 * static_cast<size_t>(kSoundRate * seconds));
    for (size_t at = 0; at < s.size(); at += 960) sound_mix(sounds, s.data() + at, static_cast<uint32_t>(std::min<size_t>(960, s.size() - at) / 2));
    Heard h;
    for (size_t i = 0; i < s.size(); i += 2) {
        h.left += s[i] * s[i], h.right += s[i + 1] * s[i + 1];
        h.most = std::max({h.most, std::abs(s[i]), std::abs(s[i + 1])});
        if (i > 1 && s[i - 2] <= 0 && s[i] > 0) ++h.waves;
    }
    const auto n = static_cast<float>(s.size() / 2);
    h.left = std::sqrt(h.left / n), h.right = std::sqrt(h.right / n);
    return h;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc == 3) {                // are there loudspeakers? Nothing is played
        Sounds real;
        const bool ok = sound_open(real, argv[1], true);
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        sound_close(real);
        return ok ? 0 : 1;
    }
    const std::filesystem::path own = "sound-test";
    std::filesystem::create_directories(own);
    write_tone(own / "tone.wav", 24000, 1);
    std::ofstream(own / "broken.wav") << "RIFF and nothing else that makes sense, though it is long enough to look like a file";
    Sounds s;
    expect(!sound_open(s, "no-such-folder", false) && !s.mixer, "without a folder there are none");
    sound_play(s, "tone", {}, 1), sound_ears(s, glm::mat4(1), 1);
    expect(listen(s, 0.1).most == 0 && sound_voices(s) == 0, "and all calls do nothing");
    expect(sound_open(s, own, false), "a damaged file does not keep the others away");
    sound_ears(s, glm::mat4(1), 1);
    expect(listen(s, 0.1).most == 0, "silence when nothing plays");

    sound_play(s, "tone", {.own = true}, 1);
    Heard h = listen(s, 0.5);
    expect(std::abs(h.waves - 220) <= 2 && h.left > 0.1f && std::abs(h.left / h.right - 1) < 0.01f, "a file of another rate keeps its pitch, one's own ship is heard on both sides");
    h = listen(s, 0.6);
    expect(sound_voices(s) == 0 && listen(s, 0.1).most == 0, "it ends, and gives its voice back");
    sound_play(s, "tone", {.own = true}, 1, 2);
    expect(std::abs(listen(s, 0.25).waves - 220) <= 2, "twice the pitch");
    listen(s, 1);

    sound_play(s, "tone", {.at = {-50, 0, -10}}, 1);
    h = listen(s, 0.9);
    expect(h.left > 3 * h.right && h.right > 0, "what is on the left is louder there");
    listen(s, 0.3);
    sound_ears(s, glm::mat4(glm::mat3(-1, 0, 0, 0, 1, 0, 0, 0, -1)), 1);        // turned round
    sound_play(s, "tone", {.at = {-50, 0, -10}}, 1);
    h = listen(s, 0.9);
    expect(h.right > 3 * h.left, "whoever turns round hears it on the other side");
    listen(s, 0.3);
    sound_play(s, "tone", {.at = {0, 0, 800}}, 1);
    const Heard away = listen(s, 0.9);
    expect(away.left < 0.15f * h.right && away.left > 0, "far away it is faint");
    listen(s, 0.3);

    for (int i = 0; i < 200; ++i) sound_play(s, "tone", {.own = true}, 1);
    expect(sound_voices(s) == kMostVoices && listen(s, 0.9).most <= 0.96f, "64 at once, and not more than a loudspeaker can");
    listen(s, 0.3);
    sound_ears(s, glm::mat4(1), 1), listen(s, 1);

    const Handle loop = sound_loop(s, "tone", {.own = true}, 0.5f);
    listen(s, 3);
    expect(loop && sound_voices(s) == 1 && sound_change(s, loop, {.own = true}, 0.25f, 1), "a loop goes on");
    listen(s, 0.2);
    expect(std::abs(listen(s, 0.5).left - 0.25f * 0.8f * 0.488f * 0.707f) < 0.005f, "and is as loud as it was told");
    expect(sound_stop(s, loop) && !sound_stop(s, loop), "it is stopped once");
    listen(s, 0.3);
    expect(sound_voices(s) == 0 && !sound_change(s, loop, {}, 1, 1), "fades out, and then its handle finds nobody");
    sound_play(s, "nobody", {}, 1), sound_play(s, "nobody", {}, 1);
    expect(sound_voices(s) == 0, "a sound that does not exist is one line in the log");
    sound_close(s);

    if (argc > 1) {
        expect(sound_open(s, argv[1], false), "ours can be read");
        for (const char* name : {"laser", "gun", "missile", "shield", "shield_down", "shield_back", "hull", "explosion", "burst", "engine", "boost", "kick", "flare", "arrival", "drive_loads", "drive_goes", "drive", "drive_out", "hunted", "pulled", "torn", "got_away", "signal", "lane"}) {
            const uint32_t before = sound_voices(s);
            sound_play(s, name, {.own = true}, 1);
            expect(sound_voices(s) == before + 1, name);
            const Heard own_sound = listen(s, 6);
            std::printf("%-12s loudest %.2f, mean %.3f\n", name, own_sound.most, own_sound.left);
            expect(own_sound.most > 0.1f && sound_voices(s) == 0, "it is heard, and ends");
        }
        sound_close(s);
    }
    std::filesystem::remove_all(own);
    if (g_failures == 0) std::printf("all is heard as it should be\n");
    return g_failures ? 1 : 0;
}
