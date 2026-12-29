#include "game/life/standing.h"

#include <algorithm>

Feels feels(double s) { return s <= kHostileBelow ? Feels::Hostile : s <= -15 ? Feels::Dislikes : s < 25 ? Feels::Neutral : s < 60 ? Feels::Likes : Feels::Friend; }

// book-begin: standing
void standing_moves(Standing& s, Owner whose, double by)
{
    const auto add = [&](Owner o, double much) { s[o] = std::clamp(s[o] + much, -100.0, 100.0); };
    add(whose, by);
    // A private yacht has no friends but the law.
    for (size_t i = 0; i < kOwners; ++i) {
        const auto o = static_cast<Owner>(i);
        if (o == whose || o == Owner::Private) continue;
        add(o, o == Owner::Watch && by < 0 ? 0.5 * by : whose == Owner::Private ? 0 : 0.4 * by);
    }
}
// book-end: standing

void standing_heals(Standing& s, double seconds)
{
    for (double& x : s.of) if (x < -10) x = std::min(-10.0, x + seconds / 60);
}
