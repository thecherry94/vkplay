// Light in clear air, as base/air.h describes it and air.cpp calculates it for
// the processor. Lengths are kilometres. The two tables come from there; light
// is that of three pure colours until rgb_of_air turns it into a screen's.
module air;

public static const float EARTH = 6360, AIR_HEIGHT = 100;   // radius and depth of the air
static const uint2 SUNLIGHT_TABLE = uint2(256, 64), AROUND_TABLE = uint2(64, 32);
static const uint STEPS = 32;
static const float STRAIGHT_ON = 0.4;    // of the light haze scatters, see air.cpp
static const float SUN_HALF = 0.0047;    // the sun's radius as a sine
static const float PI = 3.14159265358979;

// Must match AirData in base/day_sky.h.
public struct AirData {
    public float4 molecules, haze_scattered, haze_lost, ozone;   // per kilometre
    public float4 red, green, blue;                              // the matrix, row by row, times the strength of the sun
    public float4* sunlight;                                     // the tables
    public float4* around;
};

// Between the entries of a table; the first and the last lie on its edge.
public float3 table_at(float4* table, uint2 size, float2 at)
{
    const float2 p = saturate(at) * float2(size - 1);
    const uint2 low = min(uint2(p), size - 2);
    const float2 part = p - float2(low);
    const uint first = low.y * size.x + low.x;
    return lerp(lerp(table[first].rgb, table[first + 1].rgb, part.x), lerp(table[first + size.x].rgb, table[first + size.x + 1].rgb, part.x), part.y);
}

public float3 rgb_of_air(AirData air, float3 light) { return float3(dot(air.red.rgb, light), dot(air.green.rgb, light), dot(air.blue.rgb, light)); }

public float molecule_phase(float c) { return 3 / (16 * PI) * (1 + c * c); }
public float haze_phase(float c)
{
    const float3 g = float3(0.764, 0.978, -0.687), base = 1 + g * g - 2 * g * c;
    return dot(float3(0.918, 0.072, 0.010), (1 - g * g) / (4 * PI * base * sqrt(base)));
}

// The sine of the horizon seen from `height`: a little below 0.
public float horizon_at(float height) { return -sqrt(height * (2 * EARTH + height)) / (EARTH + height); }

// How much sunlight arrives at `height`, the sun standing at this sine.
float3 sunlight_at(AirData air, float height, float sun)
{
    const float horizon = horizon_at(height), risen = smoothstep(-SUN_HALF, SUN_HALF, sun - horizon);
    if (risen <= 0) return 0;
    const float r = EARTH + height, mu = max(sun, horizon);
    const float to_horizon = sqrt(height * (2 * EARTH + height)), widest = sqrt(AIR_HEIGHT * (2 * EARTH + AIR_HEIGHT));
    const float shortest = AIR_HEIGHT - height, longest = to_horizon + widest;
    const float way = -r * mu + sqrt(max(r * r * mu * mu + (AIR_HEIGHT - height) * (2 * EARTH + AIR_HEIGHT + height), 0));
    return risen * table_at(air.sunlight, SUNLIGHT_TABLE, float2((way - shortest) / (longest - shortest), to_horizon / widest));
}

float3 around_at(AirData air, float height, float sun)
{
    return table_at(air.around, AROUND_TABLE, float2(0.5 + 0.5 * sign(sun) * sqrt(min(abs(sun), 1)), sqrt(saturate(height / AIR_HEIGHT))));
}

public struct AirAlong {
    public float3 clear;       // light towards the eye: from molecules, and all that was scattered more than once
    public float3 haze;        // sunlight scattered once by haze, still to be multiplied by haze_phase
    public float3 through;     // share of the light from the other end that gets here
};

// book-begin: along
// What a ray from `height` meets on its way out of the air or down to the
// ground: 32 steps, longer and longer. `cosine`: between the ray and the sun.
public AirAlong air_along(AirData air, float height, float up, float sun_up, float cosine)
{
    AirAlong out;
    out.clear = 0;
    out.haze = 0;
    out.through = 1;
    const float r = EARTH + height, here = height * (2 * EARTH + height);
    const float inside = r * r * up * up - here;     // of the root for where the ray meets the Earth
    const bool down = up < 0 && inside >= 0;
    const float way = down ? here / (-r * up + sqrt(inside)) : -r * up + sqrt(max(r * r * up * up + (AIR_HEIGHT - height) * (2 * EARTH + AIR_HEIGHT + height), 0));
    const float phase = 3 / (16 * PI) * (1 + cosine * cosine);
    float before = 0;
    for (uint i = 0; i < STEPS; ++i) {
        const float share = float(i + 1) / STEPS, end = way * share * share, length = end - before, t = before + 0.5 * length;
        const float q = max(here + t * t + 2 * r * up * t, 0), centre = sqrt(EARTH * EARTH + q), h = min(q / (EARTH + centre), AIR_HEIGHT);
        const float sun = (r * sun_up + t * cosine) / centre;
        const float3 molecules = air.molecules.rgb * exp(-h / 8);
        const float3 haze = air.haze_scattered.rgb * exp(-h / 1.2);
        const float3 lost = molecules + air.haze_lost.rgb * exp(-h / 1.2) - STRAIGHT_ON * haze + air.ozone.rgb * max(0, 1 - abs(h - 25) / 15);
        const float3 kept = exp(-lost * length), weight = out.through * (1 - kept) / lost;
        const float3 light = sunlight_at(air, h, sun);
        out.clear += weight * (molecules * phase * light + (molecules + (1 - STRAIGHT_ON) * haze) * around_at(air, h, sun));
        out.haze += weight * haze * light;
        out.through *= kept;
        before = end;
    }
    return out;
}
// book-end: along
