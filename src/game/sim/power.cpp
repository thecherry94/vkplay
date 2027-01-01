#include "game/sim/power.h"

#include "game/sim/tuning.h"
#include "game/sim/world.h"

#include <algorithm>
#include <cmath>

// book-begin: power
bool power_shift(Powers& p, Power to)
{
    const auto t = static_cast<size_t>(to);
    if (t >= p.size() || p[t] >= kPowerMost) return false;
    const float wants = std::min(1.0f, kPowerMost - p[t]);
    const size_t a = (t + 1) % p.size(), b = (t + 2) % p.size();
    // Half of it from each; if one has less than that, the other gives the rest.
    float from_a = std::min(wants / 2, p[a]);
    const float from_b = std::min(wants - from_a, p[b]);
    from_a = std::min(wants - from_b, p[a]);
    p[a] -= from_a, p[b] -= from_b, p[t] += from_a + from_b;
    return true;
}

float power_does(const Ship& ship, PowerDoes d)
{
    const float has = ship.power[static_cast<size_t>(d.where)];
    return has < kPowerEven ? d.least + (1 - d.least) * has / kPowerEven : 1 + (d.most - 1) * (has - kPowerEven) / (kPowerMost - kPowerEven);
}

void powered(ShipNumbers& n, const Ship& ship)
{
    const float speed = power_does(ship, power::kSpeed), turning = power_does(ship, power::kTurning);
    n.speed *= speed, n.boost *= speed, n.sideways *= speed, n.full_after /= speed, n.turning *= turning, n.rolling *= turning;
    n.burst *= power_does(ship, power::kBurst);
    n.laser *= power_does(ship, power::kHurts), n.gun *= power_does(ship, power::kHurts);
    n.shield *= power_does(ship, power::kTough), n.shield_back *= power_does(ship, power::kBack);
    n.turning *= ship.fitted.agile, n.rolling *= ship.fitted.agile, n.grip *= ship.fitted.agile, n.full_after /= ship.fitted.agile;
}
// book-end: power

bool power_sound(const Powers& p)
{
    float all = 0;
    for (const float x : p) {
        if (!(x >= 0 && x <= kPowerMost)) return false;
        all += x;
    }
    return std::abs(all - kPowerAll) < 0.01f;
}
