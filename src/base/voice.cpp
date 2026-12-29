#include "base/voice.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <string>

namespace {

constexpr float kRate = static_cast<float>(kVoiceRate), kTurn = 6.2831853f;
constexpr size_t kLongest = 9 * kVoiceRate;

struct Dice {
    uint64_t state;
    float operator()()                   // 0 to 1
    {
        uint64_t z = (state += 0x9e3779b97f4a7c15ull);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull, z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
        return static_cast<float>((z ^ (z >> 31)) >> 40) * 0x1p-24f;
    }
    float in(float low, float high) { return low + (high - low) * (*this)(); }
};
// A resonance: what is around `hertz` rings, `wide` hertz of it.
struct Ring {
    float a = 0, b = 0;
    float step(float x, float hertz, float wide)
    {
        const float r = std::exp(-3.14159265f * wide / kRate), y = (1 - r * r) * x + 2 * r * std::cos(kTurn * hertz / kRate) * a - r * r * b;
        b = a, a = y;
        return y;
    }
};
struct Low {                            // lets pass what is below
    float y = 0;
    float step(float x, float hertz) { return y += (x - y) * (1 - std::exp(-kTurn * hertz / kRate)); }
};

// One piece of speech: where the mouth is going, and what comes out.
struct Sound {
    float lasts, f1, f2, f3, voiced, hiss, hiss_at;
};
// Where the tongue is for a, e, i, o, u: the first two resonances of a grown person's mouth.
constexpr std::array<std::array<float, 2>, 5> kMouth = {{{730, 1150}, {520, 1800}, {310, 2200}, {480, 880}, {340, 1050}}};

}   // namespace

// book-begin: gibberish
std::vector<float> voice_gibberish(std::string_view words, const VoiceWish& wish)
{
    Dice own{wish.which * 7919ull + 3};
    const float deep = 82 * std::exp2(own.in(0, 1.35f)), head = own.in(0.88f, 1.22f), fast = own.in(0.88f, 1.2f), rough = own.in(0.02f, 0.30f), sings = own.in(1.0f, 2.0f), drive = own.in(0.45f, 1.1f);
    const size_t turned = 1 + static_cast<size_t>(own() * 4), hears = static_cast<size_t>(own() * 5);
    Dice dice{wish.which * 31337ull + words.size() * 101 + 17};

    // The letters become other letters: the rhythm stays, the sense goes.
    std::vector<Sound> sounds;
    std::vector<float> accent;                              // for each: how much higher it is
    float word = 0;
    bool open = false;
    for (size_t i = 0; i < words.size(); ++i) {
        const char c = static_cast<char>(std::tolower(static_cast<unsigned char>(words[i])));
        const size_t vowel = std::string_view("aeiou").find(c == 'y' ? 'i' : c);
        const auto say = [&](Sound s) { s.lasts *= fast, sounds.push_back(s), accent.push_back(word); };
        if (vowel != std::string_view::npos) {
            if (open) { sounds.back().lasts += 0.03f * fast; continue; }      // two of them are one long one
            const auto& m = kMouth[(vowel * turned + hears) % 5];
            say({dice.in(0.085f, 0.125f), m[0], m[1], 2500, 1, 0.02f, 2500}), open = true;
            continue;
        }
        open = false;
        if (c == ' ') { word = dice.in(-1, 1) * 3.6f; if (dice() < 0.6f) say({0.032f, 400, 1200, 2500, 0, 0, 2500}); }
        else if (c == '.' || c == '?' || c == '!') say({0.20f, 400, 1200, 2500, 0, 0, 2500});
        else if (c == ',') say({0.12f, 400, 1200, 2500, 0, 0, 2500});
        else if (std::string_view("szfxhcv").find(c) != std::string_view::npos) say({0.065f, 350, 1500, 2600, 0.12f, 0.55f, c == 'h' || c == 'v' || c == 'f' ? 1500.0f : 2900.0f});
        else if (std::string_view("ptkqbdg").find(c) != std::string_view::npos) say({0.032f, 250, 1300, 2500, 0.05f, 0, 2000}), say({0.018f, 350, 1500, 2600, 0.2f, 0.7f, 1900});
        else if (std::isalpha(static_cast<unsigned char>(c))) say({0.055f, 280, 1150, 2300, 0.55f, 0, 2000});
    }
    float lasts = 0;
    for (const Sound& s : sounds) lasts += s.lasts;
    const float before = 0.13f, after = wish.cut ? 0.42f : 0.20f;
    const size_t n = std::min(static_cast<size_t>((before + lasts + after) * kRate), kLongest);
    std::vector<float> out(n);

    const bool asks = words.ends_with('?'), shouts = words.find('!') != std::string_view::npos;
    Ring r1, r2, r3, s1;
    Low thin, thin2, dull, dull2, air;
    float f1 = 450, f2 = 1300, f3 = 2500, voiced = 0, hiss = 0, high = 0, phase = 0, wanders = 0, wants = 0;
    size_t at = 0;
    float left = sounds.empty() ? 0 : sounds[0].lasts;
    const auto smooth = [](float seconds) { return 1 - std::exp(-1 / (seconds * kRate)); };
    const float mouth = smooth(0.022f), throat = smooth(0.010f), melody = smooth(0.035f), hand = smooth(0.09f);
    for (size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / kRate - before, x = lasts > 0 ? t / lasts : 1;
        const bool talks = t >= 0 && at < sounds.size();
        const Sound now = talks ? sounds[at] : Sound{0, 400, 1200, 2500, 0, 0, 2500};
        if (talks && (left -= 1 / kRate) <= 0 && ++at < sounds.size()) left = sounds[at].lasts;
        f1 += (now.f1 * head - f1) * mouth, f2 += (now.f2 * head - f2) * mouth, f3 += (now.f3 * head - f3) * mouth;
        voiced += (now.voiced - voiced) * throat, hiss += (now.hiss - hiss) * throat;
        // The melody: down over the sentence, up at the end of a question, higher all over in a shout; each word a little otherwise, and never quite still.
        if (i % 1200 == 0) wants = dice.in(-1, 1);
        wanders += (wants - wanders) * hand;
        const float rises = talks && now.voiced > 0.9f ? 1.6f : 0;       // each syllable has a little hill of its own
        const float ends = std::max(0.0f, (x - 0.72f) / 0.28f), want = sings * (2.5f - 5 * x + (talks ? accent[std::min(at, accent.size() - 1)] : 0) + (asks ? 8 * ends : 0) + rises) + (shouts ? 4.5f : 0) + 0.7f * wanders;
        high += (want - high) * melody;
        phase += deep * std::exp2(high / 12) / kRate * (1 + rough * 0.25f * (dice() - 0.5f));
        phase -= std::floor(phase);
        const float noise = 2 * dice() - 1, cords = phase < 0.62f ? std::sin(3.14159265f * phase / 0.62f) * (phase / 0.62f) : -0.45f * std::exp(-(phase - 0.62f) * 14);      // they open slowly and shut at once
        const float breath = voiced * (cords + 0.10f * noise) + 0.25f * hiss * noise;
        float v = 2.6f * r1.step(breath, f1, 80) + 3.4f * r2.step(breath, f2, 110) + 1.7f * r3.step(breath, f3, 180) + 1.5f * hiss * s1.step(noise, now.hiss_at, 900);
        // A small loudspeaker at the other end: nothing deep, nothing high, and too loud for it.
        v = std::tanh(drive * v);
        v -= thin.step(v, 380);
        v -= thin2.step(v, 300);
        v = dull2.step(dull.step(v, 3100), 3300);
        const float fades = std::min(1.0f, static_cast<float>(i) / (0.02f * kRate)), crackle = dice() < 0.0006f ? 0.5f * noise : 0.0f;
        float all = 1.6f * v + 0.028f * air.step(noise, 2400) * 2 + crackle * 0.35f;
        // A click and a tone when the key is pressed; noise when it is let go, or when whoever held it is no more.
        if (t < -0.02f) all += 0.16f * std::sin(kTurn * 1180 * t) * (t > -before + 0.03f ? 1 : 0);
        const float gone = t - lasts;
        if (gone > 0) all += (wish.cut ? 0.55f : 0.20f) * air.y * 2.4f * std::exp(-gone * (wish.cut ? 5.5f : 16));
        out[i] = std::clamp(all * fades * std::min(1.0f, static_cast<float>(n - i) / (0.03f * kRate)), -1.0f, 1.0f);
    }
    return out;
}
// book-end: gibberish

std::vector<float> voice_envelope(const std::vector<float>& samples, int steps)
{
    const size_t piece = static_cast<size_t>(std::max(1, kVoiceRate / std::max(steps, 1)));
    std::vector<float> out;
    float most = 1e-3f;
    for (size_t i = 0; i < samples.size(); i += piece) {
        float sum = 0;
        const size_t end = std::min(i + piece, samples.size());
        for (size_t k = i; k < end; ++k) sum += samples[k] * samples[k];
        out.push_back(std::sqrt(sum / static_cast<float>(end - i)));
        most = std::max(most, out.back());
    }
    for (float& v : out) v /= most;
    return out;
}
