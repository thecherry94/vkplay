// Computes the sounds of the fight in space: assets/sounds/*.wav, 16 bits, one channel, 32000 a second.
//   make_sounds <folder>
// Made of noise through filters, and of tones that glide. What bursts has a hard beginning, a deep body and a long tail; what runs on is a loop whose end meets its beginning.
#include "game/sim/world.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

namespace {

constexpr double kRate = 32000, kPi = 3.14159265358979323846;
using Wave = std::vector<double>;

struct Noise {
    uint64_t state;
    double operator()() { return 2 * chance_share(state) - 1; }
};
// A filter of second order that lets pass what is around a frequency, or below it.
struct Filter {
    double low = 0, band = 0;
    double step(double in, double hertz, double narrow, bool deep)      // Chamberlin's, twice per sample, so it stays calm up to 8 kHz
    {
        const double f = 2 * std::sin(kPi * std::min(hertz, 7800.0) / (2 * kRate)), q = 1 / narrow;
        double high = 0;
        for (int i = 0; i < 2; ++i) low += f * band, high = in - low - q * band, band += f * high;
        return deep ? low : band * q;
    }
};
Wave made(double seconds, const std::function<double(double)>& at)
{
    Wave w(static_cast<size_t>(seconds * kRate));
    for (size_t i = 0; i < w.size(); ++i) w[i] = at(static_cast<double>(i) / kRate);
    return w;
}
double glide(double from, double to, double x) { return from * std::pow(to / from, std::clamp(x, 0.0, 1.0)); }
double soft(double x) { return std::tanh(x); }
void add(Wave& to, const Wave& w, double loud, double after = 0)
{
    const auto first = static_cast<size_t>(after * kRate);
    to.resize(std::max(to.size(), first + w.size()));
    for (size_t i = 0; i < w.size(); ++i) to[first + i] += loud * w[i];
}

Wave explosion(double seconds, double deep, uint64_t seed)
{
    Noise noise{seed};
    Filter body, crack, air;
    double phase = 0;
    return made(seconds, [&](double t) {
        const double n = noise(), x = t / seconds;
        phase += glide(deep * 2.2, deep * 0.55, t / 0.5) / kRate;
        const double thump = std::sin(2 * kPi * phase) * std::exp(-t * 5.5 / seconds);
        const double rumble = body.step(n, glide(900, 70, x * 1.6), 0.8, true) * std::exp(-t * 4.2 / seconds) * (1 + 0.35 * std::sin(2 * kPi * 7 * t + 3 * std::sin(5 * t)));
        const double snap = crack.step(n, 2600, 0.7, false) * std::exp(-t * 45);
        const double hiss = air.step(n, 1500, 0.6, false) * std::exp(-t * 7 / seconds) * 0.12;
        return soft(1.6 * thump + 2.6 * rumble + 1.5 * snap + hiss) * std::min(1.0, t * 900) * (1 - x);
    });
}
// Runs on for ever: its last part is blended into its beginning.
Wave loop(double seconds, const std::function<double(double)>& at)
{
    constexpr double over = 0.25;
    Wave w = made(seconds + over, at);
    const auto n = static_cast<size_t>(seconds * kRate), m = static_cast<size_t>(over * kRate);
    for (size_t i = 0; i < m; ++i) {
        const double x = static_cast<double>(i) / static_cast<double>(m);
        w[i] = w[i] * std::sqrt(x) + w[n + i] * std::sqrt(1 - x);
    }
    w.resize(n);
    return w;
}

bool write(const std::filesystem::path& folder, const std::string& name, Wave w, double loud)
{
    double most = 1e-9;
    for (const double v : w) most = std::max(most, std::abs(v));
    std::ofstream out(folder / (name + ".wav"), std::ios::binary);
    const auto put = [&](uint32_t n, int bytes) { for (int i = 0; i < bytes; ++i) out.put(static_cast<char>(n >> (8 * i) & 255)); };
    const auto size = static_cast<uint32_t>(w.size() * 2), rate = static_cast<uint32_t>(kRate);
    out << "RIFF", put(36 + size, 4), out << "WAVEfmt ", put(16, 4), put(1, 2), put(1, 2), put(rate, 4), put(rate * 2, 4), put(2, 2), put(16, 2), out << "data", put(size, 4);
    for (const double v : w) put(static_cast<uint16_t>(static_cast<int16_t>(std::lround(v / most * loud * 32000))), 2);
    return out.good();
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc != 2) return std::printf("make_sounds <folder>\n"), 2;
    const std::filesystem::path to = argv[1];
    bool ok = true;

    Wave boom = explosion(3.4, 52, 11);
    add(boom, explosion(1.6, 80, 12), 0.45, 0.16), add(boom, explosion(1.2, 95, 13), 0.3, 0.42);
    ok &= write(to, "explosion", boom, 0.98);
    ok &= write(to, "burst", explosion(1.3, 85, 14), 0.9);

    {   // A short hard knock and the ring of a barrel.
        Noise n{21};
        Filter a, b;
        double phase = 0;
        ok &= write(to, "gun", made(0.22, [&](double t) {
            phase += glide(240, 62, t / 0.07) / kRate;
            const double v = n();
            return soft(2.2 * std::sin(2 * kPi * phase) * std::exp(-t * 28) + 2.4 * a.step(v, 1900, 0.8, false) * std::exp(-t * 60) + 1.3 * b.step(v, 500, 1.0, true) * std::exp(-t * 24)) * std::min(1.0, t * 3000);
        }), 0.8);
    }
    {   // A tone that beats, with a rough edge: a loop.
        Noise n{31};
        Filter f;
        ok &= write(to, "laser", loop(1.0, [&](double t) {
            const double hum = std::sin(2 * kPi * 220 * t) + 0.6 * std::sin(2 * kPi * 223 * t) + 0.45 * std::sin(2 * kPi * 440 * t + 0.6 * std::sin(2 * kPi * 31 * t)) + 0.25 * std::sin(2 * kPi * 1320 * t + 1.5 * std::sin(2 * kPi * 62 * t));
            return soft(0.9 * hum) + 0.5 * f.step(n(), 3200, 1.4, false);
        }), 0.55);
    }
    {
        Noise n{41};
        Filter f, g;
        ok &= write(to, "missile", made(1.5, [&](double t) {
            const double v = n(), rises = std::min(1.0, t * 22);
            return soft(2.4 * f.step(v, glide(700, 2300, t / 0.35) * (t < 0.35 ? 1 : std::exp(-(t - 0.35) * 0.9)), 1.2, false) + 1.6 * g.step(v, 160, 0.9, true)) * rises * std::exp(-t * 2.4) * (1 - t / 1.5);
        }), 0.85);
    }
    {   // The pulse laser: a drop of sound that falls and is gone.
        Noise n{301};
        Filter f;
        double phase = 0;
        ok &= write(to, "pulse", made(0.17, [&](double t) {
            phase += glide(2100, 330, t / 0.09) / kRate;
            return soft(1.6 * std::sin(2 * kPi * phase + 0.8 * std::sin(2 * kPi * 0.5 * phase)) * std::exp(-t * 26) + 0.9 * f.step(n(), 4200, 1.1, false) * std::exp(-t * 70)) * std::min(1.0, t * 900) * (1 - t / 0.17);
        }), 0.6);
    }
    {   // The lance takes its power: a second that climbs, closer and closer together. And lets go: a crack, and a room that rings after it.
        Noise n{311};
        Filter f;
        double phase = 0, beat = 0;
        ok &= write(to, "lance_loads", made(0.95, [&](double t) {
            const double x = t / 0.95;
            phase += glide(90, 640, x) / kRate, beat += glide(7, 46, x) / kRate;
            const double shakes = 0.62 + 0.38 * std::sin(2 * kPi * beat);
            return soft((1.3 * std::sin(2 * kPi * phase) + 0.7 * std::sin(2 * kPi * 2.01 * phase) + 0.8 * x * f.step(n(), 900 + 2600 * x, 2.0, false)) * shakes) * (0.12 + 0.88 * x * x) * std::min(1.0, (0.95 - t) * 60);
        }), 0.6);
        Noise m{312};
        Filter a, b, c;
        double deep = 0, ring = 0;
        ok &= write(to, "lance", made(1.5, [&](double t) {
            const double v = m();
            deep += glide(190, 34, t / 0.25) / kRate, ring += glide(1500, 520, t / 0.5) / kRate;
            return soft(3.0 * a.step(v, 3400, 0.6, false) * std::exp(-t * 34) + 2.6 * std::sin(2 * kPi * deep) * std::exp(-t * 6.5) + 0.7 * std::sin(2 * kPi * ring) * std::exp(-t * 7) + 1.2 * b.step(v, glide(1400, 180, t), 0.9, true) * std::exp(-t * 4.5)
                        + 0.5 * c.step(v, 6200, 1.5, false) * std::exp(-t * 9)) * std::min(1.0, t * 2500) * (1 - t / 1.5);
        }), 0.95);
    }
    {   // Somebody comes at one with a lamp in his bow: a howl of two horns that do not quite agree, and the air of a throat that there is not. How high it is says whoever plays it, higher and higher.
        Noise n{341};
        Filter f, g;
        ok &= write(to, "howl", loop(2.0, [&](double t) {
            const double v = n(), a = std::sin(2 * kPi * 196 * t + 0.9 * std::sin(2 * kPi * 5 * t)), b = std::sin(2 * kPi * 293 * t + 0.7 * std::sin(2 * kPi * 7 * t)), c = std::sin(2 * kPi * 98 * t);
            return soft(1.5 * (0.8 * a + 0.55 * b + 0.5 * c + 0.35 * a * b) * (0.8 + 0.2 * std::sin(2 * kPi * 11 * t)) + 1.1 * f.step(v, 1500, 3.0, false) + 0.8 * g.step(v, 260, 1.2, true));
        }), 0.62);
    }
    {   // A beam as thick as a house takes its power: nine seconds that climb out of the floor, until the teeth hum with it. And then it burns: a blow, a roar with two notes in it, and a long way down.
        Noise n{351};
        Filter f, g;
        double low = 0, high = 0, beat = 0;
        ok &= write(to, "great_loads", made(9.0, [&](double t) {
            const double x = t / 9.0, v = n();
            low += glide(31, 92, x) / kRate, high += glide(120, 1150, x * x) / kRate, beat += glide(1.5, 21, x) / kRate;
            const double shakes = 0.7 + 0.3 * std::sin(2 * kPi * beat);
            return soft((1.5 * std::sin(2 * kPi * low) + 0.8 * std::sin(2 * kPi * 2.02 * low) + 0.5 * x * std::sin(2 * kPi * high) + 1.2 * x * f.step(v, 300 + 1800 * x, 1.6, false) + 0.6 * g.step(v, 90, 1.0, true)) * shakes) * (0.08 + 0.92 * x * x) * std::min(1.0, t * 4) * std::min(1.0, (9.0 - t) * 12);
        }), 0.75);
        Noise m{352};
        Filter a, b, c, d;
        double deep = 0, one = 0, two = 0;
        ok &= write(to, "great", made(6.0, [&](double t) {
            const double v = m(), burns = std::min(1.0, t * 60) * (t < 4 ? 1.0 : std::exp(-(t - 4) * 2.2)), sinks = t < 4 ? 1.0 : std::exp(-(t - 4) * 0.7);
            deep += glide(120, 27, t / 0.35) / kRate, one += 55 * sinks / kRate, two += 82.6 * sinks / kRate;
            const double blow = 2.8 * std::sin(2 * kPi * deep) * std::exp(-t * 3.2) + 2.2 * a.step(v, 2600, 0.6, false) * std::exp(-t * 14);
            const double roar = 1.1 * soft(2.2 * std::sin(2 * kPi * one) + 0.9 * std::sin(2 * kPi * two)) + 1.6 * b.step(v, 170, 0.8, true) + 0.55 * c.step(v, 900, 0.9, false) * (0.8 + 0.2 * std::sin(2 * kPi * 13 * t)) + 0.18 * d.step(v, 4200, 1.4, false);
            return soft(blow + roar * burns);
        }), 0.98);
    }
    {   // The storm out of which the black ship comes: a wind so low that one feels it, thunder far away and then closer. After 3.6 seconds it breaks open, and all that follows rolls away: nothing in it climbs, since
        // whatever climbs sounds like a weapon that loads (Philipp, 2026-12-31: "what is that weird sound shortly after it enters the scene? It sounds like a weapon charge").
        Noise n{361}, m{362};
        Filter wind, deep, crack, roll, air;
        double floor = 0, blow = 0;
        constexpr double kBreaks = 3.6;
        constexpr struct { double at, loud; } kThunder[] = {{0.9, 0.30}, {1.75, 0.45}, {2.35, 0.55}, {2.8, 0.75}, {3.2, 0.9}, {5.1, 0.55}, {6.3, 0.40}, {7.9, 0.25}};
        ok &= write(to, "storm", made(12.0, [&](double t) {
            const double v = n(), w = m(), after = t - kBreaks, before = std::min(t / kBreaks, 1.0);
            floor += (27 + 3 * std::sin(2 * kPi * 0.31 * t)) / kRate;
            const double surges = 0.65 + 0.35 * std::sin(2 * kPi * (0.55 * t + 0.4 * std::sin(1.3 * t)));
            const double swells = after < 0 ? 0.10 + 0.90 * before * before : std::exp(-after * 0.42);
            double thunder = 0;
            for (const auto& k : kThunder) if (const double s = t - k.at; s > 0) thunder += k.loud * (std::exp(-s * 2.6) * (0.7 + 0.3 * std::sin(2 * kPi * 7.3 * s + 9 * k.at)) + 0.5 * std::exp(-s * 26));
            double breaks = 0;
            if (after > 0) {
                blow += glide(74, 23, after / 0.5) / kRate;
                breaks = 1.3 * std::sin(2 * kPi * blow) * std::exp(-after * 2.2) + 1.5 * crack.step(w, 1900, 0.6, false) * std::exp(-after * 11) + 4.2 * roll.step(v, 260, 0.7, true) * std::exp(-after * 0.8);
            }
            return soft((0.22 * std::sin(2 * kPi * floor) + 2.6 * wind.step(v, 230, 0.8, true) * surges) * swells + 3.6 * deep.step(w, 240, 0.7, true) * thunder + 0.5 * air.step(w, 850, 0.7, false) * thunder * thunder + breaks) * std::min(1.0, t * 3) * std::min(1.0, (12.0 - t) * 0.6);
        }), 0.95);
    }
    {   // The gun around which a Gyrfalcon is built: coils that fill in six tenths of a second, a blow that one feels in the seat, with a barrel that rings and comes back; and plates that shut before a bow.
        Noise n{371};
        Filter f, g;
        double low = 0, high = 0;
        ok &= write(to, "bow_loads", made(0.66, [&](double t) {
            const double x = t / 0.66, v = n();
            low += glide(70, 190, x) / kRate, high += glide(420, 1900, x * x) / kRate;
            return soft((1.6 * std::sin(2 * kPi * low) + 0.55 * x * std::sin(2 * kPi * high + 1.4 * std::sin(2 * kPi * 2 * low)) + 1.3 * x * f.step(v, 700 + 2600 * x, 1.8, false) + 0.8 * g.step(v, 150, 1.0, true)) * (0.12 + 0.88 * x * x)) * std::min(1.0, t * 40) * std::min(1.0, (0.66 - t) * 60);
        }), 0.7);
        Noise m{372};
        Filter crack, body, tail, slide;
        double deep = 0;
        ok &= write(to, "bow", made(2.4, [&](double t) {
            const double v = m(), back = t - 0.34;
            deep += glide(130, 34, t / 0.22) / kRate;
            const double blow = 3.0 * std::sin(2 * kPi * deep) * std::exp(-t * 5.5) + 3.4 * crack.step(v, 2100, 0.6, false) * std::exp(-t * 34) + 3.0 * body.step(v, 420, 0.8, true) * std::exp(-t * 8);
            const double rings = 0.30 * (std::sin(2 * kPi * 311 * t) + 0.6 * std::sin(2 * kPi * 748 * t)) * std::exp(-t * 7);
            const double rolls = 2.0 * tail.step(v, 190, 0.7, true) * std::exp(-t * 2.0);
            const double runs = back > 0 && back < 0.30 ? 0.5 * slide.step(v, 900 + 900 * back, 2.2, false) * std::sin(kPi * back / 0.30) : 0;       // the barrel comes out again, and locks
            const double locks = t > 0.66 ? 0.8 * std::sin(2 * kPi * 170 * t) * std::exp(-(t - 0.66) * 55) : 0;
            return soft(0.62 * blow + rings + rolls + runs + locks) * std::min(1.0, t * 2500) * std::min(1.0, (2.4 - t) * 3);
        }), 0.97);
        Noise p{373};
        Filter hum, clang;
        double turns = 0;
        ok &= write(to, "plates", made(0.9, [&](double t) {
            const double v = p(), shut = t - 0.28;
            turns += glide(120, 210, t / 0.28) / kRate;
            const double moves = t < 0.28 ? (0.8 * std::sin(2 * kPi * turns) + 1.1 * hum.step(v, 750, 1.6, false)) * std::sin(kPi * t / 0.28) : 0;
            const double hits = shut > 0 ? (2.2 * std::sin(2 * kPi * 68 * shut) + 0.8 * std::sin(2 * kPi * 233 * shut) + 0.45 * std::sin(2 * kPi * 587 * shut)) * std::exp(-shut * 13) + 2.4 * clang.step(v, 1500, 0.7, false) * std::exp(-shut * 48) : 0;
            return soft(moves + hits) * std::min(1.0, (0.9 - t) * 8);
        }), 0.85);
    }
    {   // Fourteen pieces from one barrel: a door that is slammed, and what falls after it.
        Noise n{321};
        Filter a, b, c;
        double phase = 0;
        ok &= write(to, "scatter", made(0.62, [&](double t) {
            const double v = n();
            phase += glide(170, 40, t / 0.12) / kRate;
            const double action = t > 0.33 && t < 0.42 ? std::exp(-(t - 0.33) * 90) : t > 0.46 ? 0.8 * std::exp(-(t - 0.46) * 100) : 0;            // the next one is loaded
            return soft(3.2 * std::sin(2 * kPi * phase) * std::exp(-t * 13) + 3.0 * a.step(v, 1300, 0.6, false) * std::exp(-t * 30) + 1.8 * b.step(v, 380, 0.9, true) * std::exp(-t * 11) + 0.9 * c.step(v, 2700, 2.5, false) * action) * std::min(1.0, t * 1800) * (1 - t / 0.62);
        }), 0.9);
    }
    {   // A bolt that is faster than its sound: a whip, metal, and the rails that hum out.
        Noise n{331};
        Filter a, b;
        double phase = 0;
        ok &= write(to, "rail", made(1.15, [&](double t) {
            const double v = n();
            phase += glide(5200, 260, t / 0.05) / kRate;
            const double rails = std::sin(2 * kPi * 97 * t + 1.5 * std::sin(2 * kPi * 194 * t)) * std::exp(-t * 4.2) + 0.4 * std::sin(2 * kPi * 1164 * t) * std::exp(-t * 6);
            return soft(2.2 * std::sin(2 * kPi * phase) * std::exp(-t * 40) + 3.4 * a.step(v, 5200, 0.6, false) * std::exp(-t * 55) + 1.5 * b.step(v, 240, 0.9, true) * std::exp(-t * 12) + 0.8 * rails) * std::min(1.0, t * 4000) * (1 - t / 1.15);
        }), 0.92);
    }
    {   // Something heavy leaves: a clamp, a push, and an engine that takes its time.
        Noise n{341};
        Filter a, b;
        double phase = 0;
        ok &= write(to, "torpedo", made(2.4, [&](double t) {
            const double v = n(), burns = std::clamp((t - 0.35) * 2.2, 0.0, 1.0);
            phase += glide(120, 30, t / 0.2) / kRate;
            return soft(2.6 * std::sin(2 * kPi * phase) * std::exp(-t * 12) + burns * (2.0 * b.step(v, 130, 0.9, true) + 1.3 * a.step(v, glide(260, 900, (t - 0.35) / 1.2), 1.0, false)) * std::exp(-std::max(0.0, t - 0.9) * 1.8)) * std::min(1.0, t * 900) * (1 - t / 2.4);
        }), 0.9);
    }
    {   // A shield takes a hit: a bell of glass and water.
        Noise n{51};
        Filter f;
        ok &= write(to, "shield", made(0.38, [&](double t) {
            const double wobble = 1 + 0.02 * std::sin(2 * kPi * 38 * t);
            double v = 0;
            for (const auto& [hertz, loud] : {std::pair(410.0, 1.0), std::pair(637.0, 0.7), std::pair(1013.0, 0.45), std::pair(1571.0, 0.3)}) v += loud * std::sin(2 * kPi * hertz * wobble * t) * std::exp(-t * hertz / 45);
            return (v + 1.2 * f.step(n(), 2100, 0.8, false) * std::exp(-t * 40)) * std::min(1.0, t * 1500) * (1 - t / 0.38);
        }), 0.6);
        double phase = 0;
        ok &= write(to, "shield_down", made(0.9, [&](double t) {
            phase += glide(900, 70, t / 0.75) / kRate;
            return soft(1.8 * std::sin(2 * kPi * phase) + 0.9 * std::sin(6 * kPi * phase) + 1.4 * f.step(n(), glide(4000, 200, t / 0.7), 0.9, false)) * std::min(1.0, t * 800) * std::exp(-t * 2.2) * (1 - t / 0.9);
        }), 0.85);
        phase = 0;
        ok &= write(to, "shield_back", made(0.8, [&](double t) {
            phase += glide(180, 620, t / 0.6) / kRate;
            return (std::sin(2 * kPi * phase) + 0.4 * std::sin(4 * kPi * phase)) * std::min(1.0, t * 12) * (1 - t / 0.8);
        }), 0.45);
    }
    {   // Motors and rails: something heavy comes out of a hull. Then the blow with which it locks.
        Noise n{91};
        Filter f, g;
        double phase = 0;
        ok &= write(to, "servo", made(1.0, [&](double t) {
            const double runs = std::min(1.0, t * 14) * std::min(1.0, (1.0 - t) * 9), v = n();
            phase += (150 + 190 * std::min(1.0, t * 5) - 60 * std::max(0.0, t - 0.7)) / kRate;
            const double teeth = std::sin(2 * kPi * phase) + 0.5 * std::sin(4 * kPi * phase + 0.7 * std::sin(2 * kPi * 23 * t)) + 0.35 * std::sin(10 * kPi * phase);
            const double latch = std::exp(-t * 55) * 2.2 * g.step(v, 900, 0.9, false);      // at first a bolt lets go
            return (soft(0.7 * teeth) * (0.75 + 0.25 * std::sin(2 * kPi * 17 * t)) + 0.9 * f.step(v, 1500, 0.8, false)) * runs + latch * std::min(1.0, t * 2000);
        }), 0.55);
        Filter a, b;
        double low = 0;
        ok &= write(to, "lock", made(0.42, [&](double t) {
            const double v = n(), second = t > 0.055 ? std::exp(-(t - 0.055) * 42) : 0.0;
            low += glide(150, 52, t / 0.09) / kRate;
            double ring = 0;
            for (const auto& [hertz, loud] : {std::pair(287.0, 0.9), std::pair(463.0, 0.6), std::pair(911.0, 0.45), std::pair(1490.0, 0.25)}) ring += loud * std::sin(2 * kPi * hertz * t) * std::exp(-t * hertz / 34);
            return soft(2.4 * std::sin(2 * kPi * low) * std::exp(-t * 20) + 0.8 * ring + 2.2 * a.step(v, 1700, 0.8, false) * std::exp(-t * 70) + 1.8 * b.step(v, 700, 0.9, false) * second) * std::min(1.0, t * 2500) * (1 - t / 0.42);
        }), 0.8);
    }
    {   // Metal that is torn.
        Noise n{61};
        Filter f, g;
        ok &= write(to, "hull", made(0.5, [&](double t) {
            const double v = n();
            double ring = 0;
            for (const auto& [hertz, loud] : {std::pair(173.0, 1.0), std::pair(311.0, 0.8), std::pair(547.0, 0.6), std::pair(863.0, 0.5), std::pair(1409.0, 0.3)}) ring += loud * std::sin(2 * kPi * hertz * t + 0.4 * std::sin(2 * kPi * 23 * t)) * std::exp(-t * (9 + hertz / 90));
            return soft(1.3 * ring + 2.4 * f.step(v, 1200, 0.8, false) * std::exp(-t * 32) + 2 * g.step(v, 220, 0.9, true) * std::exp(-t * 14)) * std::min(1.0, t * 2500) * (1 - t / 0.5);
        }), 0.9);
    }
    {
        Noise n{71};
        Filter f, g;
        ok &= write(to, "engine", loop(2.0, [&](double t) {
            const double v = n(), tone = std::sin(2 * kPi * 58 * t) + 0.55 * std::sin(2 * kPi * 87 * t + 0.5 * std::sin(2 * kPi * 4 * t)) + 0.3 * std::sin(2 * kPi * 116 * t + 0.8);
            return soft(0.75 * tone + 2.2 * f.step(v, 210, 0.9, true)) + 0.35 * g.step(v, 900, 0.7, false);
        }), 0.6);
        Filter h, k;
        ok &= write(to, "boost", loop(1.5, [&](double t) { const double v = n(); return soft(2.6 * h.step(v, 420, 0.9, true) + 0.7 * std::sin(2 * kPi * 46 * t)) + 0.8 * k.step(v, 1700, 0.8, false); }), 0.7);
    }
    {
        Noise n{81};
        Filter f;
        ok &= write(to, "flare", made(0.7, [&](double t) { return f.step(n(), glide(3600, 900, t / 0.6), 1.0, false) * std::min(1.0, t * 300) * std::exp(-t * 5) * (1 - t / 0.7); }), 0.6);
        // Somebody falls out of the void: it comes up to a point, bangs, and rolls away.
        Filter g;
        double phase = 0;
        Wave w = made(0.45, [&](double t) {
            phase += glide(60, 900, t / 0.45) / kRate;
            return (std::sin(2 * kPi * phase) + 1.5 * g.step(n(), glide(200, 5000, t / 0.45), 1.5, false)) * std::pow(t / 0.45, 2.2);
        });
        add(w, explosion(2.2, 60, 15), 1.3, 0.44);
        ok &= write(to, "arrival", w, 0.85);
    }
    // The fast drive. It winds up in three seconds, tears one away, hums, and lets go.
    {
        Noise n{91};
        Filter f, g;
        double low = 0, high = 0;
        ok &= write(to, "drive_loads", made(3.0, [&](double t) {
            const double x = t / 3, v = n();
            low += glide(42, 96, x) / kRate, high += glide(180, 1150, x * x) / kRate;
            const double beats = 1 + 0.6 * std::sin(2 * kPi * (4 * t + 2.2 * t * t));
            return (soft(1.4 * std::sin(2 * kPi * low)) + 0.30 * x * std::sin(2 * kPi * high) * beats + 0.5 * x * f.step(v, glide(300, 3200, x), 2.5, false)) * std::min(1.0, 4 * t) * (0.35 + 0.65 * x) * std::min(1.0, (3 - t) * 40);
        }), 0.6);
        double phase = 0;
        Wave w = made(2.4, [&](double t) {
            const double v = n();
            phase += glide(150, 34, t / 0.9) / kRate;
            return std::min(1.0, t * 400) * (1.2 * std::sin(2 * kPi * phase) * std::exp(-2.0 * t) + 1.5 * g.step(v, glide(5200, 260, t / 1.6), 0.9, false) * std::exp(-1.7 * t)) * std::min(1.0, (2.4 - t) * 8);
        });
        add(w, explosion(1.6, 50, 21), 0.8);
        ok &= write(to, "drive_goes", w, 0.9);
        Filter h, k;
        ok &= write(to, "drive", loop(4.0, [&](double t) {
            const double v = n(), sways = 1 + 0.25 * std::sin(2 * kPi * 0.5 * t);
            return soft(0.9 * std::sin(2 * kPi * 41 * t) + 0.5 * std::sin(2 * kPi * 61.5 * t + 0.8 * std::sin(2 * kPi * 0.75 * t)) + 0.22 * std::sin(2 * kPi * 164 * t)) + sways * (0.9 * h.step(v, 340, 0.8, true) + 0.16 * k.step(v, 2300, 1.2, false));
        }), 0.6);
        Filter o;
        double down = 0;
        Wave out = made(1.5, [&](double t) {
            const double v = n();
            down += glide(620, 40, t / 0.5) / kRate;
            return std::min(1.0, t * 500) * (0.9 * std::sin(2 * kPi * down) * std::exp(-4 * t) + 1.3 * o.step(v, glide(3000, 180, t / 0.8), 0.8, false) * std::exp(-3.2 * t)) * std::min(1.0, (1.5 - t) * 8);
        });
        add(out, explosion(1.4, 64, 27), 0.5);
        ok &= write(to, "drive_out", out, 0.85);
    }
    // A burst: a dull blow, then thrust, that sinks away together with the speed. Nothing in it has a pitch that climbs and falls: with a deep tone that did, Philipp heard a car.
    {
        Noise n{407}, m{408};
        Filter deep, body, tears, air, sways;
        const auto soft_step = [](double x) { x = std::clamp(x, 0.0, 1.0); return x * x * (3 - 2 * x); };
        double blow = 0;
        Wave w = made(3.0, [&](double t) {
            const double v = n(), u = m(), swells = 0.30 * std::min(1.0, t * 40) + 0.70 * soft_step(t / 0.28), sinks = t < 0.5 ? 1.0 : std::exp(-2.3 * (t - 0.5));
            const double uneven = 1 + 0.25 * std::clamp(26 * sways.step(u, 17, 0.7, true), -0.8, 0.8);         // gas never burns evenly
            blow += glide(88, 34, t / 0.12) / kRate;
            const double rips = tears.step(v, 850, 0.6, false), crackle = std::max(0.0, rips) * std::abs(rips) * 5;      // one-sided, as the noise of a jet is
            const double thrust = 3.4 * deep.step(u, 105, 0.7, true) + 1.5 * body.step(v, 330, 0.55, false) + crackle * std::exp(-1.0 * t) + 0.42 * air.step(u, glide(5600, 1700, t / 1.8), 0.6, false) * std::exp(-1.2 * t);
            return (soft(1.25 * thrust * uneven) * swells * sinks + 0.42 * std::sin(2 * kPi * blow) * std::exp(-15 * t) * std::min(1.0, t * 500)) * soft_step((3.0 - t) / 0.7);
        });
        ok &= write(to, "kick", w, 0.95);
    }
    // Caught in fast flight: a warning, the strain while they pull, the moment when it tears, and the other one when one gets away.
    {
        Noise n{133};
        double phase = 0;
        ok &= write(to, "hunted", made(1.5, [&](double t) {
            const double beat = std::fmod(t, 0.5);
            phase += (beat < 0.16 ? 620 : 465) / kRate;
            return soft(2.2 * std::sin(2 * kPi * phase)) * (beat < 0.34 ? std::min(1.0, beat * 200) * std::min(1.0, (0.34 - beat) * 60) : 0.0) * 0.8;
        }), 0.5);
        Filter f, g, h;
        ok &= write(to, "pulled", loop(5.0, [&](double t) {
            // Metal under load: low tones that rub against each other, and groans that come and go.
            const double v = n(), groan = std::pow(0.5 + 0.5 * std::sin(2 * kPi * 0.6 * t), 3), other = std::pow(0.5 + 0.5 * std::sin(2 * kPi * 0.8 * t + 2), 4);
            const double rough = 0.6 + 0.4 * std::sin(2 * kPi * 23 * t);
            return soft(1.3 * std::sin(2 * kPi * 47 * t + 1.6 * std::sin(2 * kPi * 6 * t)) + 0.9 * rough * std::sin(2 * kPi * 71 * t)) + 1.8 * groan * f.step(v, 210 + 40 * std::sin(2 * kPi * 1.2 * t), 9, false) + 1.3 * other * g.step(v, 520 + 90 * std::sin(2 * kPi * 0.8 * t), 12, false) + 0.35 * h.step(v, 1800, 0.8, false);
        }), 0.7);
        Filter a, b, c;
        double down = 0, scream = 0;
        Wave w = made(3.6, [&](double t) {
            const double v = n(), x = t / 3.6;
            down += glide(260, 26, t / 1.3) / kRate, scream += glide(2400, 300, t / 0.8) / kRate;
            const double whirls = 0.5 + 0.5 * std::sin(2 * kPi * (2.6 * t - 0.30 * t * t));                  // the ship turns over and over, slower and slower
            return std::min(1.0, t * 900) * (1.5 * std::sin(2 * kPi * down) * std::exp(-1.5 * t) + 0.55 * soft(3 * std::sin(2 * kPi * scream)) * std::exp(-4.5 * t) + 2.0 * a.step(v, glide(6500, 500, t / 0.7), 0.7, false) * std::exp(-3.5 * t)
                + 1.5 * whirls * b.step(v, 260 + 500 * whirls, 1.4, false) * std::exp(-0.7 * t) + 0.8 * c.step(v, 120, 0.8, true) * (1 - x)) * std::min(1.0, (3.6 - t) * 3);
        });
        add(w, explosion(2.6, 44, 61), 1.4);
        add(w, explosion(1.4, 70, 67), 0.7, 0.16);
        ok &= write(to, "torn", w, 0.97);
        Filter u;
        double up = 0;
        Wave free = made(1.7, [&](double t) {
            const double v = n();
            up += glide(90, 760, t / 0.5) / kRate;
            return std::min(1.0, t * 500) * (0.9 * std::sin(2 * kPi * up) * std::exp(-3.2 * t) + 1.5 * u.step(v, glide(400, 6000, t / 0.45), 1.1, false) * std::exp(-2.6 * t)) * std::min(1.0, (1.7 - t) * 8);
        });
        add(free, explosion(1.1, 90, 71), 0.6);
        ok &= write(to, "got_away", free, 0.85);
        // In a lane: a ring every quarter of a second goes past, over a high hum.
        Filter w1, w2;
        ok &= write(to, "lane", loop(4.21, [&](double t) {
            const double v = n(), x = t * 3.8 - std::floor(t * 3.8), rush = std::exp(-22 * (x - 0.5) * (x - 0.5));
            return soft(0.8 * std::sin(2 * kPi * 57 * t) + 0.4 * std::sin(2 * kPi * 114 * t + 0.9 * std::sin(2 * kPi * 0.95 * t)) + 0.16 * std::sin(2 * kPi * 342 * t)) + 2.0 * rush * w1.step(v, 380 + 900 * rush, 1.3, false) + 0.25 * w2.step(v, 2600, 0.9, false);
        }), 0.6);
        // A voice nobody can understand, through a bad radio: three words, hiss, and a tone before and after.
        Filter low, high, hiss;
        double tone = 0;
        ok &= write(to, "signal", made(2.6, [&](double t) {
            const double v = n(), word = t > 0.35 && t < 2.2 ? std::pow(std::max(0.0, std::sin(2 * kPi * (1.45 * t + 0.12 * std::sin(9 * t)))), 0.6) : 0;
            tone += (118 + 26 * std::sin(5.1 * t) + 14 * std::sin(13 * t)) / kRate;
            const double buzz = 2 * (tone - std::floor(tone)) - 1, vowel = 620 + 330 * std::sin(7.3 * t) + 160 * std::sin(17 * t);
            const double voice = word * (2.2 * low.step(buzz, vowel, 5, false) + 0.9 * high.step(buzz + 0.4 * v, 1900 + 500 * std::sin(8.7 * t), 5, false));
            const double beep = (t < 0.13 || (t > 2.3 && t < 2.43)) ? 0.5 * std::sin(2 * kPi * 1150 * t) : 0;
            const double breaks = std::sin(2 * kPi * 3.7 * t + 4 * std::sin(2.2 * t)) > -0.72 ? 1 : 0.15;
            return soft(1.6 * breaks * voice) + beep + (0.22 + 0.25 * (1 - breaks)) * hiss.step(v, 2400, 0.8, false) * std::min(1.0, (2.6 - t) * 10);
        }), 0.5);
    }
    // A bar behind a wall: a bass that walks, a drum, and somebody who hits a tin.
    {
        Noise n{211};
        Filter wall, tin, dull;
        constexpr double beat = 60.0 / 114;
        constexpr int steps[] = {0, 0, 3, 5, 0, 0, 7, 5, -2, -2, 1, 3, 5, 3, 0, -2, 0, 12, 3, 5, 0, 0, 7, 10, 8, 7, 5, 3, 1, 1, 0, 0};
        double phase = 0, organ = 0;
        ok &= write(to, "den_music", loop(beat * 16, [&](double t) {
            const double at = t / (beat / 2), v = n();
            const int which = static_cast<int>(at) % 32;
            const double x = (at - std::floor(at)) * beat / 2, tone = 55 * std::exp2(steps[which] / 12.0);
            phase += tone / kRate, organ += tone * (which / 8 % 2 ? 4.5 : 4.0) / kRate;
            const double quarter = std::fmod(t, beat), half = std::fmod(t + beat, 2 * beat);
            const double bass = soft(2.4 * (std::sin(2 * kPi * phase) + 0.4 * std::sin(4 * kPi * phase))) * std::min(1.0, x * 200) * std::exp(-x * 5);
            const double drum = 1.5 * std::sin(2 * kPi * (48 * quarter + 9 * (1 - std::exp(-quarter * 30)))) * std::exp(-quarter * 11);
            const double hit = 0.9 * tin.step(v, 1900, 3, false) * std::exp(-half * 22), chord = 0.22 * (std::sin(2 * kPi * organ) + std::sin(3 * kPi * organ)) * std::exp(-x * 9);
            return wall.step(1.1 * bass + drum + hit + chord, 520, 0.8, true) + 0.05 * dull.step(v, 900, 0.8, false);
        }), 0.6);
        // A large machine stops: it runs down, and something heavy falls into its place.
        double down = 0, hum = 0;
        Filter f;
        Wave off = made(2.6, [&](double t) {
            down += glide(420, 22, t / 2.1) / kRate, hum += glide(100, 9, t / 2.3) / kRate;
            return std::min(1.0, t * 60) * (0.7 * soft(2 * std::sin(2 * kPi * hum)) + 0.35 * std::sin(2 * kPi * down) + 0.5 * f.step(n(), glide(2600, 120, t / 1.8), 1.2, false)) * std::exp(-0.9 * t) * std::min(1.0, (2.6 - t) * 5);
        });
        add(off, explosion(1.5, 46, 219), 0.7, 1.35);
        ok &= write(to, "power_down", off, 0.85);
    }
    return ok ? 0 : 1;
}
