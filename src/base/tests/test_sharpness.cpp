// Lines by the time of the card, tried on cards that are only numbers.
#include "base/sharpness.h"

#include <cmath>
#include <cstdio>

int g_failures = 0;
#define CHECK(cond, what) do { if (!(cond)) std::printf("FAIL line %d: %s\n", __LINE__, what), ++g_failures; } while (0)

namespace {

// Seconds in places that cost so many ms for each million pixels; the times come three frames late and are not all the same.
struct Flight { int changes = 0; float slowest = 0, slow_for = 0; uint32_t lines = 0; };
Flight fly(Sharpness& s, float seconds, float costs, uint32_t most = 1440, bool cut = false)
{
    Flight f;
    float late[3] = {}, slow = 0;
    int n = 0;
    for (float t = 0; t < seconds; ++n) {
        const float pixels = static_cast<float>(s.lines) * static_cast<float>(s.lines) * 16 / 9 * 1e-6f, wobble = 1 + 0.04f * std::sin(1.7f * static_cast<float>(n));
        const float ms = (2 + costs * pixels) * wobble + (n % 97 == 0 ? 12.0f : 0.0f), dt = std::max(ms, 1000.0f / 170) / 1000;
        const uint32_t before = s.lines, now = sharpness_step(s, late[n % 3], dt, most, cut && n == 0);
        late[n % 3] = ms, t += dt;
        f.changes += now != before;
        slow = 2 + costs * pixels > s.budget ? slow + dt : 0, f.slow_for = std::max(f.slow_for, slow), f.slowest = std::max(f.slowest, ms);
    }
    f.lines = s.lines;
    return f;
}

}   // namespace

int main()
{
    // Measured on 2026-12-30: outside Kestrel and in its harbour, a cold card.
    CHECK(std::abs(sharpness_guess(7.6f, 720, 960) - 11.8f) < 0.5f && std::abs(sharpness_guess(9.6f, 720, 960) - 15.3f) < 0.5f && std::abs(sharpness_guess(5.1f, 540, 720) - 7.5f) < 0.5f, "the guess is what was measured");

    Sharpness s;
    Flight f = fly(s, 30, 5.7f);
    std::printf("outside a station: %u lines after %d changes\n", f.lines, f.changes);
    CHECK(f.lines == 960 && f.changes == 1, "outside a station: sharp");
    f = fly(s, 60, 8.4f);
    std::printf("in the harbour: %u lines after %d changes, too slow for %.1f s\n", f.lines, f.changes, static_cast<double>(f.slow_for));
    CHECK(f.lines == 720 && f.changes == 1 && f.slow_for < 2.5f, "in the harbour it gives way soon, once, and stays there");
    f = fly(s, 15, 4.4f);
    CHECK(f.lines == 720 && f.changes == 0, "it does not run up again at once");
    f = fly(s, 40, 4.4f);
    std::printf("in open space: %u lines after %d changes\n", f.lines, f.changes);
    CHECK(f.lines == 1080 && f.changes == 2, "but in the end");

    Sharpness hot;                                       // a card that is just at the limit, for ten minutes
    f = fly(hot, 600, 7.75f);
    std::printf("at the limit: %d changes in ten minutes\n", f.changes);
    CHECK(f.changes <= 1, "no swinging to and fro");
    for (float costs = 1; costs < 40; costs *= 1.03f) {
        Sharpness any;
        f = fly(any, 120, costs);
        CHECK(f.changes <= 3 && (f.slow_for < 2.5f || any.lines == 540), "whatever it costs, it finds a size and keeps it");
    }

    // A hot card brakes for a second or so, some seconds after a fight has begun: measured on 2026-12-31 in the cockpit of a Shrike, 12.5 ms and for 1.2 s up to 18.5. Nobody notices that; four soft frames
    // and twenty seconds with fewer lines he does.
    Sharpness braked;
    fly(braked, 30, 6.4f);
    CHECK(braked.lines == 960, "sharp in the cockpit");
    for (int i = 0; i < 5; ++i) CHECK(fly(braked, 1.2f, 9.8f).changes + fly(braked, 6, 6.4f).changes == 0 && braked.lines == 960, "a card that brakes for a second is no reason");
    f = fly(braked, 10, 16);
    CHECK(braked.lines < 960 && f.slow_for < 1.6f, "but what is far too slow has to go soon");

    Sharpness fell{.lines = 720, .fell = true};
    fly(fell, 2, 4.4f);
    CHECK(fell.lines == 720 && fly(fell, 0.1f, 4.4f, 1440, true).changes == 1, "when the picture changes altogether nobody sees it, so it need not wait");
    Sharpness small;
    CHECK(fly(small, 20, 1, 360).lines == 360 && fly(small, 20, 1000, 360).lines == 360, "never more than the screen has");
    Sharpness blind;
    for (int i = 0; i < 1000; ++i) sharpness_step(blind, 0, 0.01f, 1440, true);
    CHECK(blind.lines == 720, "without times it leaves things alone");
    if (g_failures == 0) std::printf("as sharp as there is time for\n");
    return g_failures ? 1 : 0;
}
