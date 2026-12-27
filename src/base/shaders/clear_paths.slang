// Light for the pixels in which the camera sees a clear body: solid glass, or water. In the
// G-buffer stands its front. Two pictures meet there, that of what lies behind it, bent, and
// that of what it mirrors. Everything that chance has no part in is found first: both
// surfaces, their colours, their glow. What is left, light that lamps, the sky and
// other surfaces send there, is noisy, and one path per pixel looks for it, at one of the two.
// cs_paths leaves these pixels alone. The reference is cross_face in pathtrace.slang.
//
// Set 0 is the texture table, set 1 that of realtime_paths.slang.
import air_near;
import cloud_shade;
import clear;
import surface_mark;
import environment;
import free_lamps;
import gbuffer;
import glass;
import guides_core;
import material_split;
import mirrors;
import path_features;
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

// book-begin: pool-alone
// The pool fills much of a picture, and behind its surface lies its ground: one ray, no further faces. Whoever has
// that alone to do is a tenth of a millisecond faster (RTX 3080), so the pool's pixels have a program of
// their own, made of this same source, and bottles and streams another. On the processor one does both.
bool pool_alone(Frame f)
{
    __target_switch
    {
    case cpp: return false;
    default: return has(f, kPoolAlone);
    }
}
bool never()        // on the processor the features are not here but in the frame's data
{
    __target_switch
    {
    case cpp: return false;
    default: return pipeline_features == 0;
    }
}
bool somebody_elses(Frame f, SurfaceMark mark, GSurface g)
{
    __target_switch
    {
    case cpp: return false;
    default:
        // Asked for the material, a whole number, and not for the place: in the joints between its tiles the water of the
        // court reaches 5 mm further than its walls, and a pixel that is in the pool for one and not for the other is lit by nobody.
        if (!has_pool(f->paths)) return pool_alone(f);
        if (f->paths.options.z == kOwnedByPlace) return on_pool(f->paths.water, g.geometric_normal, g.position) != pool_alone(f);
        return (f->paths.water.churn.z == mark.material + 1) != pool_alone(f);
    }
}
// book-end: pool-alone

// So many faces the eye is followed through; after that it goes straight on. A bottle has
// four, and a glass behind it as many.
static const uint EYE_FACES = 8;

// Deliberate mistakes (--set break=N).
static const uint kSunThroughStone = 508,       // nothing throws a shadow into the water
                  kLayersAdded = 509,           // what the face mirrors is added, and nothing taken from what is behind
                  kChoiceUnpaid = 510,          // one of the two pictures gets the path, and it counts once
                  kOwnedByPlace = 515;          // which of the two programs lights a pixel is asked for its place

// book-begin: look-into
// Where the eye's ray ends that enters a clear body, and what is left of its light.
struct Behind {
    Hit hit;                    // of something solid; not found: the sky
    float3 origin, direction;   // of the last piece of the way
    float3 left;                // of the light, on the way back to the first face
    float way;                  // how far behind the face it seems to be: glass and water make things look closer
    bool inside;                // it lies in the body, as the ground of a pool does
    float3 clearness;           // of that body
    bool foam;                  // it is no thing but the foam on the pool, in which the foot of the stream stands
};

Behind look_into(Frame f, float3 origin, float3 direction, float3 n, float3 geometric_normal, uint material, float3 eye, inout Random random, inout uint gave_up)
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
        b.hit = trace_closest_checked(scene_world, scene, b.origin, b.direction, 0, 1e9, too_many, faces < EYE_FACES && !pool_alone(f) ? kSolidThings | kClearThings : kSolidThings);
        gave_up += too_many ? 1 : 0;
        if (!b.hit.found) return b;
        b.way += b.hit.t / (b.inside ? index : 1);
        if (b.inside) b.left *= absorbed(b.clearness, b.hit.t, mistake);
        if (pool_alone(f) || !is_clear(scene, b.hit.instance)) return b;

        // Another face. What it throws back is not followed, and not missed either: it is taken to be as
        // bright as what it keeps out. Only where all light is thrown back the ray goes that way.
        const PathSurface p = surface_at(scene, b.hit, b.direction);
        if (b.hit.front) {
            m = load_material(scene.materials + material_of(scene.instances[b.hit.instance].material_flags));
            index = max(-m.emissive_metallic.a, 1);
        }
        const float ratio = b.hit.front ? 1 / index : index;
        float3 normal = p.surface.n;
        if (has_pool(f->paths)) {
            b.foam = b.hit.front && on_pool(f->paths.water, p.geometric_normal, p.position) && foam_at(f->paths.water, p.position.xz) > 0.4;
            if (b.foam) return b;
            normal = waved(f->paths.water, normal, p.position, 0, mistake);
        }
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

// What this pass has to remember of a thing it has found; less than others do, because it has two of them.
struct Thing {
    Surface surface;
    float3 position, geometric_normal;
    float3 origin, back;        // where rays leave it, and the way to the viewer
    bool in_water;
};

Thing thing_at(Frame f, Hit hit, float3 origin, float3 direction, Cone cone, out float3 emission)
{
    const SceneRef scene = f->paths.scene;
    PathSurface p;
    if (has(f, kCompactHits)) {
        p = compact_surface(scene, f->paths.triangles, f->paths.first_triangles, hit, origin, direction, has(f, kTextureCones),
                            has(f, kMovingHits), has(f, kDeformingHits), cone, has(f, kWetInShader) || has(f, kAgedInShader) ? kWetCloseBy : kDry);
    } else {
        p = surface_in_cone(scene, hit, origin, direction, has(f, kTextureCones), cone, has(f, kWetInShader) || has(f, kAgedInShader) ? kWetCloseBy : kDry);
    }
    if (has(f, kAgedInShader)) age_on(p, f->paths.age, hit.instance, direction);
    if (has(f, kWetInShader)) rain_on_later(p, f->paths.rain, direction, true);
    emission = p.emission;
    // A leaf behind glass that bends light is seen by what it throws back alone.
    if (has(f, kLeavesInShader)) p.surface.base_color *= 1 - p.leaf.share;
    else if (!has(f, kBareInShader)) p.surface.finish = kSkin;
    return {p.surface, p.position, p.geometric_normal, p.position + p.geometric_normal * leaving_offset(p.position, origin), -direction, false};
}

// book-begin: sun-on-thing
// The sun on what is seen, coarse things as their triangles are: to ask for the smooth surface (roundness.slang) would take 68 bytes more than this pass
// has room for. in_water: it lies in the pool, and the light has come down through waves.
float3 sun_on(Frame f, Thing t, float3 to_sun, inout uint gave_up)
{
    if (!sun_shines(f->paths.shade, f->paths.sun_light.rgb) || to_sun.y <= 0) return 0;
    float3 from = t.origin, towards = to_sun, passes = 1;
    if (t.in_water) {
        // Only above the surface something can be in the way: a leaf that floats, a wall. In the water of
        // ours there is nothing, and it would be one ray more.
        Water* w = f->paths.water;
        SunInWater s = sun_in_water(w, t.position, f->paths.to_sun.xyz, f->paths.options.z);
        const float pattern = with_waves(w, s, w.level.w > 0 ? sample_finest(uint(w.level.w), s.pattern) : float4(1, 0, 0, 0), f->paths.options.z);
        from = s.enters;
        towards = s.direction;
        passes = s.share * pattern;
    }
    const float height = dot(t.surface.n, towards);
    if (!(height > 0) || dot(t.geometric_normal, towards) <= 0) return 0;
    const float3 light = brdf(t.surface, t.back, towards) * sunlight_on(f->paths.shade, f->paths.sun_light.rgb, t.position) * passes * height;
    if (t.in_water && f->paths.options.z == kSunThroughStone) return light;
    return light * reaching(f, from, to_sun, 1e9, gave_up);
}
// book-end: sun-on-thing

float3 straight_down(Frame f, float3 origin, float3 direction, bool in_water, float3 clearness)
{
    if (!in_water) return 1;
    if (!(direction.y > 0.02)) return 0;
    const float3 left = absorbed(clearness, (f->paths.water.level.x - origin.y) / direction.y, f->paths.options.z);
    return left * (1 - face_share(direction.y, 1 / f->paths.water.clearness.a, 0));
}

// book-begin: rest-of-light
// All other light on it, by chance: a lamp and the sky, which share a ray, and one path. In water light
// from a lamp or from the sky is taken to come straight down, only weakened; the path is bent as it
// should be, and from below the surface throws back whatever comes too flat.
// The path comes last, and all that follows from the surface is worked out before it: then nothing of the
// surface has to be remembered while the path is under way. `times`: what the light counts for.
float3 rest_of_light(Frame f, Thing t, float3 clearness, float3 times, inout Random random, inout uint gave_up)
{
    const uint mistake = f->paths.options.z;
    const float3 u = float3(random_next(random), random_next(random), random_next(random));
    const BrdfSample b = brdf_sample(t.surface, t.back, u);
    const bool goes_on = f->paths.options.x > 1 && b.pdf > 0 && dot(t.geometric_normal, b.direction) > 0;
    const bool in_water = t.in_water, from_metal = t.surface.metallic > MOSTLY_METAL;
    const float3 origin = t.origin;

    Lights lights = no_light_yet(has(f, kOneVisibleRay));
    if (f->options.y > 0 && f->paths.sun_light.w > 0) {
        const EnvironmentSample e = environment_sample(f->paths.environment, float2(random_next(random), random_next(random)));
        const float cosine = dot(t.surface.n, e.direction);
        if (e.pdf > 0 && cosine > 0 && dot(t.geometric_normal, e.direction) > 0) {
            promise(f, lights, origin, e.direction, 1e9, brdf(t.surface, t.back, e.direction) * e.light * (f->paths.sun_light.w * cosine / e.pdf) *
                    straight_down(f, origin, e.direction, in_water, clearness), 0, random, gave_up, kTheSky);
        }
    }
    if (has(f, kLampsInShader) && f->paths.lights.candidates > 0) {
        const PathSurface here = {t.surface, t.position, t.geometric_normal, float3(0)};
        const ChosenLight lamp = choose_light(lamps_for(f, true), f->paths.scene, here, t.back, origin, mistake, random);
        if (any(lamp.light > 0)) promise(f, lights, origin, lamp.ray, 1, brdf(t.surface, t.back, lamp.direction) * lamp.light * straight_down(f, origin, lamp.direction, in_water, clearness),
                                         0, random, gave_up, lamp.instance);
    }
    if (has(f, kFreeInShader)) {
        const FreeLampsRef lamps = f->paths.lights.free;
        const FreeOne one = free_one(lamps, t.surface.n, t.geometric_normal, origin, mistake, random);
        const float2 where = float2(random_next(random), random_next(random));
        if (one.lamp != NO_FREE_LAMP) promise(f, lights, origin, ray_to_ball(lamps.lamps[one.lamp], origin, where), 1, of_one_lamp(one, t.surface, t.back, mistake) *
                                              straight_down(f, origin, one.direction, in_water, clearness), 0, random, gave_up);
    }
    settle(f, lights, origin, gave_up);
    float3 light = (lights.diffuse + lights.specular) * times;
    if (!goes_on) return light;

    float3 from = origin, towards = b.direction, passes = b.weight * times;
    bool stays = in_water;                          // it meets the next thing in the water
    if (in_water && towards.y > 0) {
        // First to the surface, unless a wall of the pool is nearer: outside of the walls there is no surface.
        const float level = f->paths.water.level.x, index = f->paths.water.clearness.a, up = (level - origin.y) / towards.y;
        if (in_pool(f->paths.water, origin.xz + towards.xz * up)) {
            from = origin + towards * up;
            const float3 down = waved(f->paths.water, float3(0, -1, 0), float3(from.x, level, from.z), 0, mistake);
            float3 on;
            passes *= absorbed(clearness, up, mistake);
            if (bend(b.direction, down, index, mistake, on) && on.y > 0) {
                passes *= (1 - face_share(-dot(b.direction, down), index, mistake)) * index * index;
                from.y = level + 1e-4;
                stays = false;
            } else {
                on = reflect(b.direction, down);
                on.y = -abs(on.y);
                from.y = level - 1e-4;
            }
            towards = on;
        }
    }
    // So small a chance tells the path that lamps and sky are somebody else's business: they were asked above.
    // What water leaves of light that has bounced twice in it is little; the path is shorter by one surface.
    float first;
    const float3 arrives = limited(f, arriving_light(f, from, towards, 1e-8, in_water ? 2 : 1, from_metal, random, first, gave_up));
    if (stays) passes *= absorbed(f->paths.water.clearness.rgb, min(first, 3), mistake);
    return light + passes * arrives;
}
// book-end: rest-of-light

// book-begin: trace-clear
void trace_clear(uint3 id)
{
    Frame f = whole_frame;
    uint2 pixel;
    if (!in_area(id, pixel)) return;
    const SurfaceMark mark = read_mark(hdr_image[pixel].a);
    if (mark.kind != kClearBody) return;
    const GSurface g = load_surface(pixel, f->paths.view);
    if (!g.exists || somebody_elses(f, mark, g)) return;
    // Never done: this program is only made with features. But the validation layers judge by file, not by entry point, whether an
    // image is written: realtime_paths.slang has a line that marks window panes in this one, so they took cs_paths, which only
    // reads it, for a writer and this for a reader who does not wait. With a line like this here as well they are content.
    if (never()) hdr_image[pixel] = 0;
    const uint mistake = f->paths.options.z;
    const float3 eye = f->paths.view.camera.xyz, ray = normalize(g.position - eye), v = -ray, n = g.surface.n;
    const float3 origin = g.position + g.geometric_normal * leaving_offset(g.position, eye), to_sun = f->paths.to_sun.xyz;
    const float away = distance(g.position, eye);
    // Behind a window pane the images for mirrors belong to what the pane shows. All light goes into one then.
    const bool behind_window = mark.behind_window;
    Random random = mirror_random(f, pixel);
    uint gave_up = 0;

    // Foam lies on the water like a thin cloth: so much of it is white, and the rest is water. If chance decided which of
    // both a pixel shows, foam would look like salt.
    const float white = has_pool(f->paths) && on_pool(f->paths.water, g.geometric_normal, g.position) ? foam_at(f->paths.water, g.position.xz, mistake) : 0;
    const float index = max(-load_material(f->paths.scene.materials + mark.material).emissive_metallic.a, 1);
    const float thrown = face_share(dot(n, v), 1 / index, mistake), share = thrown * (1 - white);

    // First the thing behind the face, then the one it mirrors, then the foam on it. As a program they are one thing, a
    // loop: all that follows is long, and each copy of it would cost registers in every pixel.
    // What chance has no part in comes from all: glow, and the sky. The thing behind and the foam always
    // get their sun as well: its pattern on the ground is half of the picture. All else goes to one of
    // them, as likely as its light will count, and counts for more in return.
    const Thing foam = {foam_surface(), g.position, g.geometric_normal, origin, v, false};
    Thing it = foam;
    float3 exact = 0, clearness = 1, light = 0, times = 1;
    float way = 1e-4, further = SKY_DISTANCE, counted = 0, rough = 0;
    bool found = false, picks_behind = false;
    for (uint i = 0; i < (white > 0 ? 3 : 2); ++i) {
        Hit hit = {};
        float3 from = origin, towards = 0, left = share, emission = 0;
        bool in_foam = i == 2, inside = false;
        if (i == 0) {
            const Behind b = look_into(f, g.position, ray, n, g.geometric_normal, mark.material, eye, random, gave_up);
            hit = b.hit;
            from = b.origin;
            towards = b.direction;
            left = b.left * ((mistake == kLayersAdded ? 1 : 1 - thrown) * (1 - white));
            in_foam = b.foam;
            inside = b.inside;
            clearness = b.clearness;
            way = hit.found ? min(b.way, SKY_DISTANCE) : SKY_DISTANCE;
        } else if (i == 1) {
            if (!(share > 0)) continue;
            towards = mirror_direction(v, n, g.geometric_normal);
            bool too_many;
            hit = trace_closest_checked(scene_world, f->paths.scene, origin, towards, 0, 1e9, too_many);
            gave_up += too_many ? 1 : 0;
            if (hit.found) further = hit.t;
        } else {
            left = white;
        }
        if (!hit.found && i < 2) {
            if (f->paths.sun_light.w > 0) exact += environment_light(f->paths.environment, towards) * f->paths.sun_light.w * left;
            if (i == 0 && !behind_window) {
                mirror_place[pixel] = float4(towards * SKY_DISTANCE, way);
                mirror_normals[pixel] = mirror_color[pixel] = 0;
                if (has(f, kMirrorsMove)) mirror_came[pixel] = 0;
            }
            continue;
        }

        if (i == 1 && hit.found && f->paths.air.lost.w > 0 && mistake != kNoAirInMirrors) {       // as in show_in_mirror
            exact += air_adds(f->paths.air, towards, hit.t, to_sun, mistake) * left;
            left *= air_leaves(f->paths.air, hit.t);
        }
        Thing next = foam;
        if (hit.found) next = thing_at(f, hit, from, towards, mirror_cone(f, away, i == 0 ? 0 : g.surface.roughness), emission);
        if (in_foam) next.surface = foam_surface();
        exact += emission * left;
        const float3 returns = returned(next.surface, next.back), bright = float3(0.2126, 0.7152, 0.0722);
        if (i == 0) {
            next.in_water = inside && has_pool(f->paths) && in_pool(f->paths.water, next.position.xz) && next.position.y < f->paths.water.level.x;
            const float3 colour = returns * left;
            rough = next.surface.roughness;
            times = behind_window ? left : left / max(colour, 1e-3);
            // To a filter it is what others see in a mirror (LightSignals). The roughness is for the guides alone.
            if (!behind_window) {
                mirror_place[pixel] = float4(next.position - eye, max(way, 1e-4));
                mirror_normals[pixel] = float4(oct_encode(next.surface.n), oct_encode(next.geometric_normal));
                mirror_color[pixel] = float4(colour, inside ? 1 : 0);
                if (has(f, kMirrorsMove)) mirror_came[pixel] = float4(in_foam ? float3(0) : way_of(hit, f->paths.scene, f->ways), 0);
            }
            picks_behind = true;
        } else {
            const float counts = dot(returns * left, bright), chance = found ? clamp(counts / max(counted + counts, 1e-6), 0.12, 0.88) : 1;
            const bool picks = random_next(random) < chance;
            if (picks) light = 0, times = left / (mistake == kChoiceUnpaid ? 1 : chance), picks_behind = false;
            else if (mistake != kChoiceUnpaid) light /= 1 - chance, times /= 1 - chance;
            counted += counts;
            if (!picks) {
                if (i == 1) continue;
                exact += sun_on(f, next, f->paths.to_sun.w > 0 ? towards_sun(to_sun, f->paths.to_sun.w, float2(random_next(random), random_next(random))) : to_sun, gave_up) * left;
                break;
            }
        }
        if (i == 0) counted = dot(returns * left, bright);
        found = true;
        it = next;
        // Behind the face and on foam any point of the sun, as on surfaces seen directly, so that shadows have soft edges; in
        // the mirror its middle, whose edge is no source of noise.
        const float2 u = float2(random_next(random), random_next(random));
        const float3 sun = sun_on(f, it, i != 1 && f->paths.to_sun.w > 0 ? towards_sun(to_sun, f->paths.to_sun.w, u) : to_sun, gave_up);
        if (i == 1) light = sun * times;
        else exact += sun * left;
    }
    // The sun itself, as bright as other smooth things show it.
    if (sun_shines(f->paths.shade, f->paths.sun_light.rgb) && share > 0 && dot(n, to_sun) > 0 && dot(g.geometric_normal, to_sun) > 0) {
        const Surface smooth = {float3(1), 1, g.surface.roughness, n};
        const float3 glint = brdf(smooth, v, to_sun) * sunlight_on(f->paths.shade, f->paths.sun_light.rgb, g.position) * (dot(n, to_sun) * share);
        if (any(glint > 0.01)) exact += glint * reaching(f, origin, to_sun, 1e9, gave_up);
    }
    if (!behind_window) mirror_direct[pixel] = float4(usable(f, exact), rough);

    if (found) light += rest_of_light(f, it, clearness, times, random, gave_up);
    if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
    if (behind_window) {
        diffuse_light[pixel] = float4(usable(f, exact + light), -1);       // below 0: the guides stay those of the glass itself
        return;
    }
    // The two pictures stay apart, for a filter that follows each its own way.
    specular_light[pixel] = float4(picks_behind ? usable(f, light) : float3(0), way);
    diffuse_light[pixel] = float4(picks_behind ? float3(0) : usable(f, light), further);
}
// book-end: trace-clear

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_clear(uint3 id : SV_DispatchThreadID) { trace_clear(id); }
[shader("compute")]
[numthreads(8, 4, 1)]
void cs_clear_small(uint3 id : SV_DispatchThreadID) { trace_clear(id); }
