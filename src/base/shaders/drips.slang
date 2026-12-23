// Drops that fall from edges, always from the same places (base/drips.h). Drawn
// with the rain, by rain.slang.
//
// No drop is kept anywhere. A pixel looks at a certain height past a string of
// drops, and a drop needs a certain time to fall to that height. So the pixel
// asks whether one has let go just that long ago.
module drips;

import rain_data;

// Must match Drip in base/drips.h.
public struct Drip {
    public float3 from;             // where drops let go
    public float lands;             // the height of what is below
    public float rate;              // drops per second in heavy rain; whole sixteenths, so that all is as it was when the clock starts again
    public uint own, unused, also_unused;
};

static const float GRAVITY = 9.81;
static const float SHUTTER = 1.0 / 36;              // seconds; as long as the streaks of rain
public static const float DRIP = 0.0048;            // metres: half as wide again as a drop of rain
public static const uint LANDING = 3;               // so many drops of a place may have a splash in the air

// Deliberate mistakes (--set break=N): drops fall as fast as when they let go;
// they fall through what is below; all strings keep the same time. 310 and 311 are in drips.h.
static const uint kDripsFloat = 312, kDripsFallOn = 313, kDripsInStep = 314;

float falls_for(Rain r, float metres) { return r.mistake == kDripsFloat ? metres : sqrt(2 * max(metres, 0) / GRAVITY); }

// book-begin: drip
// The drop of a string that has passed a height last, `before` drops earlier, and
// how many seconds ago. False: that one is missing, as many are in light rain.
bool drop_passed(Rain r, Drip d, float metres, uint before, out float seconds, out float3 random)
{
    const uint own = r.mistake == kDripsInStep ? 7 : d.own, all = max(uint(256 * d.rate), 1);
    const float turn = (r.clock + 256 - falls_for(r, metres)) * d.rate + rain_random(int2(int(own), 0), 80000).x - float(before);
    random = rain_random(int2(int(own), 1 + int(uint(turn) % all)), 80001);
    // No two let go after the same time.
    seconds = (turn - floor(turn) + float(before) - 0.5 * random.x) / d.rate;
    return random.y < r.amount;
}
// How much of the string's width a drop hides at this height now, from 0 to 1.
public float drip_at(Rain r, Drip d, float height, out float wide)
{
    wide = DRIP;
    const float fallen = d.from.y - height;
    if (fallen < 0 || (height < d.lands && r.mistake != kDripsFallOn)) return 0;
    float seconds;
    float3 random;
    if (!drop_passed(r, d, fallen, 0, seconds, random)) return 0;
    // While the picture is taken, a drop falls on by some way; and it has a length of its own.
    const float speed = GRAVITY * falls_for(r, fallen), along = seconds / (SHUTTER + DRIP / max(speed, 0.1));
    wide = DRIP * (0.8 + 0.4 * random.z);
    return along > 0 && along < 1 ? 4 * along * (1 - along) : 0;
}
// The splash of a drop that has landed. False: it is over.
public bool drip_landed(Rain r, Drip d, uint before, float lasts, out float seconds, out uint own)
{
    float3 random;
    const bool there = drop_passed(r, d, d.from.y - d.lands, before, seconds, random);
    own = uint(random.z * 1023) & 255;
    return there && seconds >= 0 && seconds < lasts;
}
// book-end: drip
