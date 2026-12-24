// Light for the pixels in which the camera sees a clear body: solid glass, or water. In the
// G-buffer stands its front. Two pictures meet there, that of what lies behind it, bent, and
// that of what it mirrors. Everything that chance has no part in is found first: both
// surfaces, their colours, their glow, the sun on them. What is left, light that lamps, the sky and
// other surfaces send there, is noisy, and one path per pixel looks for it, at one of the two.
// cs_paths leaves these pixels alone. The reference is cross_face in pathtrace.slang.
//
// Set 0 is the texture table, set 1 that of realtime_paths.slang.
import clear;
import environment;
import gbuffer;
import glass;
import guides_core;
import material_split;
import mirrors;
import path_surface;
import pathtrace;
import pbr;
import pbr_sample;
import random;
import raytrace;
import realtime_frame;
import realtime_paths;
import scene_data;
import sun_ray;
import water;
import ways;

// So many faces the eye is followed through; after that it goes straight on. A bottle has
// four, and a glass behind it as many.
static const uint EYE_FACES = 8;

// Deliberate mistakes (--set break=N).
static const uint kSunThroughStone = 508,       // nothing throws a shadow into the water
                  kLayersAdded = 509,           // what the face mirrors is added, and nothing taken from what is behind
                  kChoiceUnpaid = 510;          // one of the two pictures gets the path, and it counts once

// book-begin: look-into
// Where the eye's ray ends that enters a clear body, and what is left of its light.
struct Behind {
    Hit hit;                    // of something solid; not found: the sky
    float3 origin, direction;   // of the last piece of the way
    float3 left;                // of the light, on the way back to the first face
    float way;                  // how far behind the face it seems to be: glass and water make things look closer
    bool inside;                // it lies in the body, as the ground of a pool does
    float3 clearness;           // of that body
};

Behind look_into(Frame f, float3 origin, float3 direction, float3 n, float3 geometric_normal, uint material, float3 eye, inout uint gave_up)
{
    const SceneRef scene = f->paths.scene;
    const uint mistake = f->paths.options.z;
    Material m = load_material(scene.materials + material);
    float index = max(-m.emissive_metallic.a, 1);
    Behind b = {};
    b.left = mistake == kRadianceKept ? 1 : 1 / (index * index);
    b.inside = true;
    b.clearness = m.base_color.rgb;
    bend(direction, n, 1 / index, mistake, b.direction);
    if (dot(b.direction, geometric_normal) >= 0) bend(direction, geometric_normal, 1 / index, mistake, b.direction);
    b.origin = origin - geometric_normal * leaving_offset(origin, eye);
    for (uint faces = 0; ; ++faces) {
        bool too_many;
        b.hit = trace_closest_checked(scene_world, scene, b.origin, b.direction, 0, 1e9, too_many, faces < EYE_FACES ? kSolidThings | kClearThings : kSolidThings);
        gave_up += too_many ? 1 : 0;
        if (!b.hit.found) return b;
        b.way += b.hit.t / (b.inside ? index : 1);
        if (b.inside) b.left *= absorbed(b.clearness, b.hit.t, mistake);
        if (!is_clear(scene, b.hit.instance)) return b;

        // Another face. What it throws back is not followed, and not missed either: it is taken to be as
        // bright as what it keeps out. Only where all light is thrown back the ray goes that way.
        const PathSurface p = surface_at(scene, b.hit, b.direction);
        if (b.hit.front) {
            m = load_material(scene.materials + (scene.instances[b.hit.instance].material_flags & 0xffffff));
            index = max(-m.emissive_metallic.a, 1);
        }
        const float ratio = b.hit.front ? 1 / index : index;
        float3 normal = p.surface.n;
        if (has_pool(f->paths)) normal = waved(f->paths.water, normal, p.position, 0, mistake);
        float3 on;
        float3 side = -p.geometric_normal;
        if (bend(b.direction, normal, ratio, mistake, on) && dot(on, side) > 0) {
            if (mistake != kRadianceKept) b.left *= ratio * ratio;
            b.inside = b.hit.front;
            b.clearness = m.base_color.rgb;
        } else {
            on = reflect(b.direction, normal);
            if (dot(on, p.geometric_normal) <= 0) on = reflect(b.direction, p.geometric_normal);
            side = p.geometric_normal;
        }
        b.origin = p.position + side * leaving_offset(p.position, b.origin);
        b.direction = on;
    }
}
// book-end: look-into

PathSurface thing_at(Frame f, Hit hit, float3 origin, float3 direction, inout Cone cone)
{
    const SceneRef scene = f->paths.scene;
    PathSurface p;
    if (has(f, kCompactHits)) {
        p = compact_surface(scene, f->paths.triangles, f->paths.first_triangles, hit, origin, direction, has(f, kTextureCones),
                            has(f, kMovingHits), has(f, kDeformingHits), cone, has(f, kWetInShader) ? kWetCloseBy : kDry);
    } else {
        p = surface_at(scene, hit, direction, has(f, kWetInShader) ? kWetCloseBy : kDry);
    }
    if (has(f, kWetInShader)) rain_on_later(p, f->paths.rain, direction, true);
    return p;
}

// book-begin: sun-on-thing
// The sun on what is seen. Behind the face any point of it, as on surfaces seen directly, so that
// shadows have soft edges; in the mirror only its middle, whose edge is then no source of noise.
// in_water: it lies in the pool, and the light has come down through waves.
float3 sun_on(Frame f, PathSurface p, float3 v, float3 origin, bool in_water, float3 to_sun, inout uint gave_up)
{
    if (!any(f->paths.sun_light.rgb > 0) || to_sun.y <= 0) return 0;
    if (!in_water) {
        const float height = dot(p.surface.n, to_sun);
        if (!(height > 0) || dot(p.geometric_normal, to_sun) <= 0) return 0;
        const float3 light = brdf(p.surface, v, to_sun) * f->paths.sun_light.rgb * height;
        return light * reaching(f, origin, to_sun, 1e9, gave_up);
    }
    Water* w = f->paths.water;
    SunInWater s = sun_in_water(w, p.position, f->paths.to_sun.xyz, f->paths.options.z);
    const float height = dot(p.surface.n, s.direction);
    if (!(height > 0) || dot(p.geometric_normal, s.direction) <= 0) return 0;
    const float pattern = with_waves(w, s, w.level.w > 0 ? sample_finest(uint(w.level.w), s.pattern) : float4(1, 0, 0, 0), f->paths.options.z);
    // Only above the surface something can be in the way: a leaf that floats, a wall. In the water of
    // ours there is nothing, and it would be one ray more.
    const float3 arrives = f->paths.options.z == kSunThroughStone ? float3(1) : reaching(f, s.enters, to_sun, 1e9, gave_up);
    return brdf(p.surface, v, s.direction) * f->paths.sun_light.rgb * s.share * arrives * (height * pattern);
}
// book-end: sun-on-thing

// book-begin: rest-of-light
// All other light on it, by chance: a lamp and the sky, which share a ray, and one path. In water light
// from a lamp or from the sky is taken to come straight down, only weakened; the path is bent as it
// should be, and from below the surface throws back whatever comes too flat.
float3 rest_of_light(Frame f, PathSurface p, float3 v, float3 origin, bool in_water, float3 clearness, inout Random random, inout uint gave_up)
{
    const uint mistake = f->paths.options.z;
    float3 light = 0;
    const float3 u = float3(random_next(random), random_next(random), random_next(random));
    const BrdfSample b = brdf_sample(p.surface, v, u);
    const float level = in_water ? f->paths.water.level.x : 0;
    const float index = in_water ? f->paths.water.clearness.a : 1;
    if (f->paths.options.x > 1 && b.pdf > 0 && dot(p.geometric_normal, b.direction) > 0) {
        float3 from = origin, towards = b.direction, passes = 1;
        if (in_water && towards.y > 0) {
            // First to the surface, unless a wall of the pool is nearer.
            const float up = (level - origin.y) / towards.y;
            bool too_many;
            const bool blocked = ray_blocked_checked(scene_world, f->paths.scene, origin, towards, 0, up, too_many);
            if (!blocked) {
                from = origin + towards * up;
                const float3 down = waved(f->paths.water, float3(0, -1, 0), float3(from.x, level, from.z), 0, mistake);
                float3 on;
                passes = absorbed(clearness, up, mistake);
                if (bend(b.direction, down, index, mistake, on) && on.y > 0) {
                    passes *= (1 - face_share(-dot(b.direction, down), index, mistake)) * index * index;
                    from.y = level + 1e-4;
                } else {
                    on = reflect(b.direction, down);
                    if (on.y >= 0) on.y = -on.y;
                    from.y = level - 1e-4;
                }
                towards = on;
            }
        }
        float first = 0;
        // So small a chance tells the path that lamps and sky are somebody else's business: they are asked below.
        light = b.weight * passes * limited(f, arriving_light(f, from, towards, 1e-8, 1, p.surface.metallic > MOSTLY_METAL, random, first, gave_up));
        if (in_water && towards.y <= 0) light *= absorbed(clearness, min(first, 2), mistake);
    }

    Lights lights = no_light_yet(has(f, kOneVisibleRay));
    if (f->options.y > 0 && f->paths.sun_light.w > 0) {
        const EnvironmentSample e = environment_sample(f->paths.environment, float2(random_next(random), random_next(random)));
        const float cosine = dot(p.surface.n, e.direction);
        if (e.pdf > 0 && cosine > 0 && dot(p.geometric_normal, e.direction) > 0) {
            promise(f, lights, origin, e.direction, 1e9, brdf(p.surface, v, e.direction) * e.light * (f->paths.sun_light.w * cosine / e.pdf) *
                    straight_down(f, origin, e.direction, in_water, clearness), 0, random, gave_up, kTheSky);
        }
    }
    if (has(f, kLampsInShader) && f->paths.lights.candidates > 0) {
        const ChosenLight lamp = choose_light(lamps_for(f, true), f->paths.scene, p, v, origin, mistake, random);
        if (any(lamp.light > 0)) promise(f, lights, origin, lamp.ray, 1, brdf(p.surface, v, lamp.direction) * lamp.light * straight_down(f, origin, lamp.direction, in_water, clearness),
                                         0, random, gave_up, lamp.instance);
    }
    settle(f, lights, origin, gave_up);
    return light + lights.diffuse + lights.specular;
}

float3 straight_down(Frame f, float3 origin, float3 direction, bool in_water, float3 clearness)
{
    if (!in_water) return 1;
    if (!(direction.y > 0.02)) return 0;
    const float3 left = absorbed(clearness, (f->paths.water.level.x - origin.y) / direction.y, f->paths.options.z);
    return left * (1 - face_share(direction.y, 1 / f->paths.water.clearness.a, 0));
}
// book-end: rest-of-light

// book-begin: trace-clear
void trace_clear(uint3 id)
{
    Frame f = whole_frame;
    uint2 pixel;
    if (!in_area(id, pixel)) return;
    const float marked = hdr_image[pixel].a;
    if (!(marked >= kClearMark)) return;            // clear.slang
    const GSurface g = load_surface(pixel, f->paths.view);
    if (!g.exists) return;
    const uint mistake = f->paths.options.z;
    const float3 eye = f->paths.view.camera.xyz, ray = normalize(g.position - eye), v = -ray, n = g.surface.n;
    const float away = distance(g.position, eye);
    Random random = mirror_random(f, pixel);
    uint gave_up = 0;

    // Foam lies on the water like a sheet with holes: chance decides which of the two a pixel shows.
    if (has_pool(f->paths) && on_pool(f->paths.water, g.geometric_normal, g.position)) {
        const float white = foam_at(f->paths.water, g.position.xz);
        if (white > 0 && random_next(random) < white) {
            PathSurface p = {foam_surface(), g.position, g.geometric_normal, float3(0)};
            const float3 origin = g.position + g.geometric_normal * leaving_offset(g.position, eye), colour = returned(p.surface, v);
            const float2 u = float2(random_next(random), random_next(random));
            const float3 exact = sun_on(f, p, v, origin, false, f->paths.to_sun.w > 0 ? towards_sun(f->paths.to_sun.xyz, f->paths.to_sun.w, u) : f->paths.to_sun.xyz, gave_up);
            const float3 light = rest_of_light(f, p, v, origin, false, float3(1), random, gave_up);
            mirror_place[pixel] = float4(g.position - eye, 1e-4);
            mirror_normals[pixel] = float4(oct_encode(p.surface.n), oct_encode(g.geometric_normal));
            mirror_color[pixel] = float4(colour, 0);
            mirror_direct[pixel] = float4(usable(f, exact), p.surface.roughness);
            if (has(f, kMirrorsMove)) mirror_came[pixel] = 0;
            specular_light[pixel] = float4(usable(f, light / max(colour, 1e-3)), 1e-4);
            diffuse_light[pixel] = float4(float3(0), SKY_DISTANCE);
            if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
            return;
        }
    }

    // What lies behind the face.
    const float2 u = float2(random_next(random), random_next(random));
    const Material m = load_material(f->paths.scene.materials + uint(marked - kClearMark));
    const float share = face_share(dot(n, v), 1 / max(-m.emissive_metallic.a, 1), mistake);
    const Behind b = look_into(f, g.position, ray, n, g.geometric_normal, uint(marked - kClearMark), eye, gave_up);
    const float3 left = b.left * (mistake == kLayersAdded ? 1 : 1 - share);
    PathSurface p = {};
    bool in_water = false;
    float3 exact = 0, colour = 0;
    if (b.hit.found) {
        Cone cone = mirror_cone(f, away, 0);
        p = thing_at(f, b.hit, b.origin, b.direction, cone);
        in_water = b.inside && has_pool(f->paths) && in_pool(f->paths.water, p.position.xz) && p.position.y < f->paths.water.level.x;
        colour = returned(p.surface, -b.direction);
        exact = p.emission + sun_on(f, p, -b.direction, p.position + p.geometric_normal * leaving_offset(p.position, b.origin), in_water,
                                      f->paths.to_sun.w > 0 ? towards_sun(f->paths.to_sun.xyz, f->paths.to_sun.w, u) : f->paths.to_sun.xyz, gave_up);
    } else if (f->paths.sun_light.w > 0) {
        exact = environment_light(f->paths.environment, b.direction) * f->paths.sun_light.w;
    }
    exact *= left;

    // And what it mirrors.
    const float3 origin = g.position + g.geometric_normal * leaving_offset(g.position, eye), mirrored = mirror_direction(v, n, g.geometric_normal);
    bool too_many;
    const Hit hit = trace_closest_checked(scene_world, f->paths.scene, origin, mirrored, 0, 1e9, too_many);
    gave_up += too_many ? 1 : 0;
    PathSurface q = {};
    float3 shown = 0, shown_colour = 0;
    float further = SKY_DISTANCE;
    if (hit.found) {
        Cone cone = mirror_cone(f, away, g.surface.roughness);
        q = thing_at(f, hit, origin, mirrored, cone);
        further = hit.t;
        shown_colour = returned(q.surface, -mirrored);
        shown = q.emission + sun_on(f, q, -mirrored, q.position + q.geometric_normal * leaving_offset(q.position, origin), false, f->paths.to_sun.xyz, gave_up);
    } else if (f->paths.sun_light.w > 0) {
        shown = environment_light(f->paths.environment, mirrored) * f->paths.sun_light.w;
    }
    // The sun itself, as bright as other smooth things show it.
    const Surface white = {float3(1), 1, g.surface.roughness, n};
    const float3 to_sun = f->paths.to_sun.xyz;
    if (any(f->paths.sun_light.rgb > 0) && dot(n, to_sun) > 0 && dot(g.geometric_normal, to_sun) > 0) {
        const float3 glint = brdf(white, v, to_sun) * f->paths.sun_light.rgb * dot(n, to_sun);
        if (any(glint * share > 1e-3)) shown += glint * reaching(f, origin, to_sun, 1e9, gave_up);
    }
    exact += shown * share;

    // One of the two gets the path, as likely as its light will count.
    const float3 bright = float3(0.2126, 0.7152, 0.0722);
    const float counts = dot(colour * left, bright), other = dot(shown_colour * share, bright);
    float chance = counts + other > 0 ? clamp(counts / (counts + other), 0.1, 0.9) : 1;
    if (!hit.found) chance = 1;
    if (!b.hit.found) chance = 0;
    float3 light = 0, light_shown = 0;
    if (random_next(random) < chance) {
        if (b.hit.found) light = rest_of_light(f, p, -b.direction, p.position + p.geometric_normal * leaving_offset(p.position, b.origin), in_water, b.clearness, random, gave_up);
        light /= mistake == kChoiceUnpaid ? 1 : chance;
    } else if (hit.found) {
        light_shown = rest_of_light(f, q, -mirrored, q.position + q.geometric_normal * leaving_offset(q.position, origin), false, float3(1), random, gave_up);
        light_shown *= share / (mistake == kChoiceUnpaid ? 1 : 1 - chance);
    }

    // To a filter, what is behind the face is what others see in a mirror (LightSignals).
    const float way = b.hit.found ? min(b.way, SKY_DISTANCE) : SKY_DISTANCE;
    mirror_place[pixel] = float4(b.hit.found ? p.position - eye : b.direction * SKY_DISTANCE, max(way, 1e-4));
    mirror_normals[pixel] = b.hit.found ? float4(oct_encode(p.surface.n), oct_encode(p.geometric_normal)) : float4(0);
    mirror_color[pixel] = float4(colour * left, b.inside ? 1 : 0);
    mirror_direct[pixel] = float4(usable(f, exact), b.hit.found ? p.surface.roughness : 0);      // the roughness is for the guides alone
    if (has(f, kMirrorsMove)) mirror_came[pixel] = float4(b.hit.found ? way_of(b.hit, f->paths.scene, f->ways) : float3(0), 0);
    specular_light[pixel] = float4(usable(f, light / max(colour, 1e-3)), way);
    diffuse_light[pixel] = float4(usable(f, light_shown), further);
    if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
}
// book-end: trace-clear

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_clear(uint3 id : SV_DispatchThreadID) { trace_clear(id); }
[shader("compute")]
[numthreads(8, 4, 1)]
void cs_clear_small(uint3 id : SV_DispatchThreadID) { trace_clear(id); }
