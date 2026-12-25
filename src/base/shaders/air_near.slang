// The air between the eye and what it sees, a few kilometres of it: AirNear in base/air.h, for every pixel. Far hills lose light on the way
// here, and the air before them, lit by sun and sky, adds its own. That is why they are pale and blue, and it is the same air as in the sky.
module air_near;

import air;

// Must match AirNearData in base/day_sky.h. For the three colours of the air, not those of a screen.
public struct AirNear {
    public float4 lost;                     // share of light lost per metre; w: 0 = there is no such air, only without a time of day
    public float4 clear, molecules, haze;   // what one would see if it went on for ever: in all directions, and towards and around the sun
};

// Deliberate mistakes (--set break=N).
static const uint kAirOnlyTakes = 540,      // it adds no light
                  kAirWithoutSun = 541,     // it is as bright towards the sun as away from it
                  kAirAlwaysLit = 543;      // also right before a wall that keeps the sun away

// book-begin: air-before
// The share of light that is left after so many metres, and what the air has added. direction: from the eye, 1 long.
// The colours of air and screen are close enough for the share that is lost. For the light that is added they are not:
// air_rgb_matrix in air.cpp makes one of the other, and a test compares.
// Air only shines around the sun where the sun gets to it. Ten metres of it between houses lie in their shade, and without this a low sun glows through a wall; over
// kilometres of open land nearly all of it is lit. Nobody traces a ray to find out: the share grows with the way.
public float air_in_sun(float metres, uint mistake)
{
    const float share = metres / (metres + 150);
    return mistake == kAirAlwaysLit ? 1 : share * share;
}
public float3 air_leaves(AirNear air, float metres) { return exp(-air.lost.rgb * metres); }
public float3 air_adds(AirNear air, float3 direction, float metres, float3 to_sun, uint mistake)
{
    if (mistake == kAirOnlyTakes) return 0;
    const float cosine = mistake == kAirWithoutSun ? 0 : dot(direction, to_sun);
    const float3 around_sun = air.molecules.rgb * molecule_phase(cosine) + air.haze.rgb * haze_phase(cosine);
    const float3 added = (air.clear.rgb + around_sun * air_in_sun(metres, mistake)) * (1 - air_leaves(air, metres));
    return max(float3(dot(added, float3(1.24240, -0.26732, -0.00513)), dot(added, float3(0.01032, 1.11515, -0.12421)), dot(added, float3(-0.03383, -0.04590, 1.15571))), 0);
}
// `light` comes along from there; what of it arrives, and with what.
public float3 behind_air(AirNear air, float3 light, float3 direction, float metres, float3 to_sun, uint mistake)
{
    return air.lost.w > 0 ? light * air_leaves(air, metres) + air_adds(air, direction, metres, to_sun, mistake) : light;
}
// book-end: air-before
