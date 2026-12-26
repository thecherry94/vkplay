// Light that arrives at a place in the air, in fog or steam, and is turned
// there towards the camera.
module air_light;

import environment;
import fog_medium;
import free_lamps;
import lights;
import random;
import raytrace;
import scene_data;
import sun_ray;

static const float kTableShare = 0.25;      // of the rays to the surroundings, chosen by brightness

// What can light the air.
public struct AirLight {
    public SceneRef scene;
    public EnvironmentRef environment;
    public float4 to_sun;       // xyz: unit vector, w: the sun's apparent radius, as a tangent
    public float4 sun_light;    // rgb: light arriving from the sun, w: strength of the surroundings
    public float forward;       // of the phase function
    public bool shadows;        // false only as a deliberate mistake
    public bool turned_back;    // the same
};

float pow2(float x) { return x * x; }
public float brightness(float3 light) { return dot(light, float3(0.2126, 0.7152, 0.0722)); }

bool blocked(RaytracingAccelerationStructure world, AirLight a, float3 origin, float3 ray, float end)
{
    if (!a.shadows) return false;
    bool gave_up;
    return ray_blocked_checked(world, a.scene, origin, ray, 0, end, gave_up);
}

// book-begin: sun-and-sky
// One ray to the sun and one to the surroundings. way: the direction in which
// the camera looks. To `from` the directions towards the light are added, each times
// its brightness.
public float3 sun_and_sky(RaytracingAccelerationStructure world, AirLight a, float3 at, float3 way, inout Random random, inout float3 from)
{
    const float g = a.forward, turned = a.turned_back ? -1 : 1;
    float3 light = 0;
    if (any(a.sun_light.rgb > 0)) {
        const float u = random_next(random);
        const float3 to_sun = towards_sun(a.to_sun.xyz, a.to_sun.w, float2(u, random_next(random)));
        if (!blocked(world, a, at, to_sun, 1e9)) light = a.sun_light.rgb * phase(g, turned * dot(way, to_sun));
        from += to_sun * brightness(light);
    }
    // Most rays to the surroundings go where the fog turns light from, some
    // to where the surroundings are bright; divided by the chance of both
    // together neither a small bright spot nor a strong phase can stand out.
    if (a.sun_light.w > 0 && any(a.environment.size.xy != 0)) {
        const bool by_table = random_next(random) < kTableShare;
        const float u = random_next(random);
        const float2 pair = float2(u, random_next(random));
        const float3 d = by_table ? environment_sample(a.environment, pair).direction : phase_sample(g, way, pair);
        const float turned_here = phase(g, dot(way, d));
        const float chance = lerp(turned_here, environment_pdf(a.environment, d), kTableShare);
        if (chance > 0 && !blocked(world, a, at, d, 1e9)) {
            const float3 more = a.sun_light.w * environment_light(a.environment, d) * (turned_here / chance);
            light += more;
            from += d * brightness(more);
        }
    }
    return light;
}
public float3 sun_and_sky(RaytracingAccelerationStructure world, AirLight a, float3 at, float3 way, inout Random random)
{
    float3 from = 0;
    return sun_and_sky(world, a, at, way, random, from);
}
// book-end: sun-and-sky

// A lamp for one place: some are looked at, one is kept as in choose_light
// (lights.slang), with the phase function instead of a surface. No lamp counts
// as closer than `closest`: right beside one its light grows without end, and
// whoever wants the mean of a space with a lamp in it would wait forever.
// from: as above.
public float3 lamp_at(RaytracingAccelerationStructure world, AirLight a, LightListRef list, float3 at, float3 way, float closest, uint mistake,
                      inout Random random, inout float3 from)
{
    if (list.count == 0 || list.candidates == 0) return 0;
    LampPoint kept = {};
    float3 ray = 0;
    float sum = 0, kept_target = 1, kept_share = 0;
    const uint candidates = light_tries(list);
    for (uint i = 0; i < candidates; ++i) {
        const LampPoint p = lamp_point_near(list, at, mistake, random);
        const float keep = random_next(random);
        const float3 to_lamp = p.position - at;
        const float metres = max(length(to_lamp), 1e-4);
        const float3 l = to_lamp / metres;
        const float facing = dot(p.normal, l);
        const float share = phase(a.forward, dot(way, l)) * abs(facing) / pow2(max(metres, closest));
        const float target = share * brightness(p.lamp.light) * lamp_side(p.lamp, facing < 0);
        const float weight = target / p.density;
        if (!(weight > 0 && weight < 1e30)) continue;
        sum += weight;
        if (keep * sum >= weight) continue;
        kept = p;
        kept_target = target;
        kept_share = share;
        ray = to_lamp + p.normal * ((facing < 0 ? 1 : -1) * leaving_offset(p.position, at));
    }
    if (!(sum > 0) || blocked(world, a, at, ray, 1)) return 0;
    const float3 light = light_from(a.scene, kept) * (kept_share * sum / (float(candidates) * kept_target));
    from += normalize(ray) * brightness(light);
    return light;
}
public float3 lamp_at(RaytracingAccelerationStructure world, AirLight a, LightListRef list, float3 at, float3 way, float closest, uint mistake,
                      inout Random random)
{
    float3 from = 0;
    return lamp_at(world, a, list, at, way, closest, mistake, random, from);
}

// The same for a lamp that travels and vanishes (free_lamps.slang).
public float3 free_lamp_at(RaytracingAccelerationStructure world, AirLight a, FreeLampsRef lamps, float3 at, float3 way, float closest, uint mistake,
                           inout Random random, inout float3 from)
{
    if (lamps.count == 0) return 0;
    float counts;
    const uint number = free_near(lamps, at, mistake, random, counts);
    const float2 u = float2(random_next(random), random_next(random));
    if (number == NO_FREE_LAMP) return 0;
    const FreeLamp lamp = lamps.lamps[number];
    const FreeLight l = free_light(lamp, at, mistake);
    if (!any(l.light > 0) || blocked(world, a, at, ray_to_ball(lamp, at, u), 1)) return 0;
    const float3 to_lamp = lamp.place - at;
    const float3 light = l.light * (counts * phase(a.forward, dot(way, l.direction)) * min(dot(to_lamp, to_lamp) / pow2(closest), 1));
    from += l.direction * brightness(light);
    return light;
}
public float3 free_lamp_at(RaytracingAccelerationStructure world, AirLight a, FreeLampsRef lamps, float3 at, float3 way, float closest, uint mistake, inout Random random)
{
    float3 from = 0;
    return free_lamp_at(world, a, lamps, at, way, closest, mistake, random, from);
}
