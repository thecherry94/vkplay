// Light for the pixels in which the camera sees a lake. In the G-buffer stands its level surface. Two pictures meet there, as in a pool (clear_paths.slang), but a lake fills
// half of a view, so it has to do with fewer rays:
//   what it mirrors      sky and far shore without any ray (far_light in lake.slang); one short ray looks for what stands closer
//   what lies in it      one ray, only where the ground can be seen at all, and one to the sun
// Nothing else is left to chance, so there is little noise. cs_far_shore makes the panorama, a few columns in each frame.
//
// Set 0 is the texture table, set 1 that of realtime_paths.slang as far as it is used, and that of lake.slang.
import air_near;
import clear;
import clear_paths;
import cloud_shade;
import environment;
import gbuffer;
import lake;
import motion;
import path_surface;
import pathtrace;       // add_to; not its bindings
import pbr;
import random;
import raytrace;
import realtime_frame;
import realtime_paths;
import scene_data;
import shore;
import sun_ray;
import surface_mark;
import water;

[[vk::binding(37, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> diffuse_guide;
[[vk::binding(38, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> specular_guide;
[[vk::binding(39, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> normal_guide;
[[vk::binding(40, 1)]] [[vk::image_format("rg16f")]] RWTexture2D<float2> motion_guide;
[[vk::binding(41, 1)]] [[vk::image_format("r32f")]] RWTexture2D<float> depth_guide;

static const float LEAST_SEEN = 0.01;       // of the light of the ground: below that nobody looks for it
static const float FURTHEST_DOWN = 60;      // metres that a ray looks for it

[[vk::binding(50, 1)]] Texture2D<float4> sky_light;                // lake_around.slang, of the last frame; a = 0: there was none
float3 of_sky(Frame f)
{
    const float4 known = sky_light.Load(int3(0));
    return known.a > 0 ? known.rgb : environment_light(f->paths.environment, float3(0.196, 0.981, 0)) * (f->paths.sun_light.w * kPi);
}

// What a thing that is mirrored sends here, without a path of its own: the sun, and the sky as if half of it were free.
float3 plain_light(Frame f, Thing t, float3 emission, float3 sky, inout uint gave_up)
{
    return emission + sun_on(f, t, f->paths.to_sun.xyz, gave_up) + t.surface.base_color * (1 - t.surface.metallic) / kPi * sky * (0.45 + 0.35 * t.surface.n.y);
}
float3 in_air_as_well(Frame f, float3 light, float3 direction, float metres) { return behind_air(f->paths.air, light, direction, metres, f->paths.to_sun.xyz, f->paths.options.z); }

[[vk::binding(47, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> calm_waves;     // WavesSeen, for lake_after.slang; lost = 0: no water

// book-begin: light-lake
void light_lake(uint3 id)
{
    Frame f = whole_frame;
    uint2 pixel;
    if (!in_area(id, pixel)) return;
    const ViewRays view = f->paths.view;
    Water* w = f->paths.water;
    const float3 eye = view.camera.xyz, from_eye = view_ray(pixel, view) * distance_at(pixel, view), place = eye + from_eye;
    const float away = length(from_eye), pixel_angle = 2 * length(view.down.xyz) / view.size.y;
    // Nothing else lies at the level and is perfectly smooth. (There is a mark for it in the picture, but the clouds are painted into that beside this, and one would have to wait.)
    if (!(away > 0) || roughness_at(pixel) > 0 || abs(place.y - w.level.x) > 0.004 + 2e-4 * away) {
        calm_waves[pixel] = 0;
        return;
    }
    const float3 ray = from_eye / away, v = -ray, to_sun = f->paths.to_sun.xyz;
    const float index = w.clearness.a, strength = f->paths.sun_light.w;
    const float3 origin = float3(place.x, w.level.x + 1e-3, place.z);
    Random random = mirror_random(f, pixel);
    uint gave_up = 0;

    // The network is shown calmer water than there is. The finest waves come after it (lake_after.slang): it could only smear them.
    const WavesSeen waves = waves_seen(w, place.xz, v, away * pixel_angle * the_lake.more.y);
    calm_waves[pixel] = float4(waves.mean, waves.lost);
    const float2 u = float2(random_next(random), random_next(random));
    const Mirrored m = mirrored(w, waves, place.xz, v, u, random_next(random), f->paths.environment, strength);
    float3 light = m.light;
    const float3 sky = of_sky(f), daylight = sky + sunlight_on(f->paths.shade, f->paths.sun_light.rgb, place) * max(to_sun.y, 0);

    // What stands closer than the panorama shows takes the place of what lies behind it.
    bool too_many;
    float mirrored_way = SKY_DISTANCE;
    const Hit close = trace_closest_checked(scene_world, f->paths.scene, origin, m.one, 0, the_lake.shore.w, too_many);
    gave_up += too_many ? 1 : 0;
    if (close.found) {
        float3 emission;
        const Thing t = thing_at(f, close, origin, m.one, mirror_cone(f, away, 0.3), emission);
        light = in_air_as_well(f, plain_light(f, t, emission, sky, gave_up), m.one, close.t) * m.thrown;     // one facet speaks for all, and those that see further speak in other frames
        mirrored_way = close.t;
    }

    // Down to the ground, if it can be seen through so much water.
    float3 down;
    bend(ray, m.through, 1 / index, 0, down);
    down.y = min(down.y, -0.2);
    const float deep = depth_at(place.xz), passes = 1 - m.thrown;
    const float3 left_of_it = absorbed(w.clearness.rgb, deep * (1 / -down.y + 1.2), 0) * passes;
    float3 ground = 0, colour = 0, normal = float3(0, 1, 0), sunk = 0;
    float rough = 0.9, metres = deep / -down.y;
    bool sunny = false, asked = false, seen = max(left_of_it.x, max(left_of_it.y, left_of_it.z)) > LEAST_SEEN;
    if (seen) {
        const float3 below = float3(place.x, w.level.x, place.z);        // not a millimetre deeper: at the edge there is no more
        const Hit hit = trace_closest_checked(scene_world, f->paths.scene, below, down, 0, FURTHEST_DOWN, too_many);
        gave_up += too_many ? 1 : 0;
        seen = hit.found;
        if (hit.found) {
            float3 emission;
            Thing t = thing_at(f, hit, below, down, mirror_cone(f, away, 0), emission);
            const Material made_of = load_material(f->paths.scene.materials + material_of(f->paths.scene.instances[hit.instance].material_flags));
            shore_on(t.surface, w, min(t.position, float3(1e9, w.level.x - 1e-4, 1e9)), made_of.porosity, f->paths.options.z);
            metres = hit.t;
            const float3 way_up = absorbed(w.clearness.rgb, metres, 0) * (passes / (index * index));
            const float lies = max(w.level.x - t.position.y, 0);
            // The sun comes down through the level surface, bent; whether it is free is asked from there.
            if (sun_shines(f->paths.shade, f->paths.sun_light.rgb) && to_sun.y > 0) {
                const SunInWater s = sun_in_water(w, t.position, to_sun, 0);
                const float height = dot(t.surface.n, s.direction);
                const float3 towards = f->paths.to_sun.w > 0 ? towards_sun(to_sun, f->paths.to_sun.w, float2(random_next(random), random_next(random))) : to_sun;
                const float3 got = reaching(f, s.enters, towards, 1e9, gave_up);
                asked = true;
                sunny = any(got > 0.3);
                if (height > 0 && dot(t.geometric_normal, s.direction) > 0) ground = brdf(t.surface, t.back, s.direction) * sunlight_on(f->paths.shade, f->paths.sun_light.rgb, place) * s.share * got * height;
            }
            ground += t.surface.base_color * (1 - t.surface.metallic) / kPi * sky * absorbed(w.clearness.rgb, 1.2 * lies, 0) * (0.93 * (0.55 + 0.45 * t.surface.n.y));
            colour = t.surface.base_color * way_up;
            normal = t.surface.n;
            rough = t.surface.roughness;
            sunk = t.position;
            // Half of what comes up is sent down again by the surface and lights the ground once more, and so on, where it is not far.
            light += ground * way_up / (1 - 0.47 * t.surface.base_color * absorbed(w.clearness.rgb, 3 * lies, 0));
        }
    }
    light += lake_body(w, daylight, metres) * passes;

    // Where some wave might show the sun, the last pass has to know whether it gets here.
    if (!asked && to_sun.y > 0 && sun_shines(f->paths.shade, f->paths.sun_light.rgb)) {
        const WavesSeen any_wave = {float2(0), float2(0.02)};
        if (glitter(w, any_wave, m.seen, v, to_sun) > 0.002) sunny = any(reaching(f, origin, to_sun, 1e9, gave_up) > 0.3);
    }
    mirror_direct[pixel] = float4(usable(f, light), sunny ? -1 : 0);
    diffuse_light[pixel] = float4(0, 0, 0, mirrored_way);
    mirror_color[pixel] = 0;
    if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
    if (the_lake.more.x == 0) return;

    // What the network is told, of both pictures at once; the place is that of the surface, the movement that of what one sees more of.
    diffuse_guide[pixel] = float4(max(colour + w.body.rgb * passes, 1e-4), 1);
    specular_guide[pixel] = float4(m.thrown.xxx, 1);
    normal_guide[pixel] = float4(normalize(lerp(normal, float3(0, 1, 0), m.thrown)), lerp(seen ? rough : 1, sqrt(sqrt(waves.lost.x + waves.lost.y)), m.thrown));
    const MotionCamera camera = *the_lake.motion;
    if (seen && m.thrown < 0.5) {
        const float3 eye_before = eye - camera.moved.xyz;
        motion_guide[pixel] = motion_vector(enters_water(eye, sunk, w.level.x, index) - eye, enters_water(eye_before, sunk, w.level.x, index) - eye_before, camera);
    } else {
        motion_guide[pixel] = motion_in_mirror(from_eye, float3(0, 1, 0), mirrored_way, 0, float3(0), float3(0), camera);
    }
    depth_guide[pixel] = view.camera.w / dot(from_eye, view.ahead.xyz);
}
// book-end: light-lake

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_lake(uint3 id : SV_DispatchThreadID) { light_lake(id); }
[shader("compute")]
[numthreads(8, 4, 1)]
void cs_lake_small(uint3 id : SV_DispatchThreadID) { light_lake(id); }

[[vk::binding(42, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> shore_light;
[[vk::binding(43, 1)]] [[vk::image_format("r32f")]] RWTexture2D<float> shore_away;

// book-begin: far-shore-made
// A panorama of the land from a place near the viewer, half a metre above the water: 360 degrees, and up to 30 above the horizon, finest at the horizon.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_far_shore(uint3 id : SV_DispatchThreadID)
{
    Frame f = whole_frame;
    uint2 size;
    shore_light.GetDimensions(size.x, size.y);
    const uint2 texel = uint2(id.x * the_lake.turn.y + the_lake.turn.x, id.y);
    if (any(texel >= size)) return;
    const float around = 6.2831853 * ((texel.x + 0.5) / size.x - 0.5), up = (texel.y + 0.5) / size.y, height = up * up * SHORE_RISES;
    const float3 direction = float3(sin(around) * cos(height), sin(height), -cos(around) * cos(height)), origin = float3(the_lake.next_shore.x, f->paths.water.level.x + 0.5, the_lake.next_shore.y);
    bool too_many;
    const Hit hit = trace_closest_checked(scene_world, f->paths.scene, origin, direction, the_lake.next_shore.w, 1e9, too_many);
    float4 light = 0;
    float away = 0;
    uint gave_up = too_many ? 1 : 0;
    if (hit.found) {
        float3 emission;
        const Cone cone = {0, 6.2831853 / size.x};
        const Thing t = thing_at(f, hit, origin, direction, cone, emission);
        light = float4(usable(f, in_air_as_well(f, plain_light(f, t, emission, of_sky(f), gave_up), direction, hit.t)), 1);
        away = hit.t * cos(height);
    }
    shore_light[texel] = light;
    shore_away[texel] = away;
    if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
}
// book-end: far-shore-made
