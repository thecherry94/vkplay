// The reference path tracer: follows light backwards from the camera, one
// path per pixel and dispatch, and adds each path's light to a sum. Slow and
// right. Driven by base/pathtracer.cpp, which also decides how much is
// traced per dispatch and per frame.
//
// Set 0 is the texture table (declared in raytrace.slang), set 1 what is
// declared here.
import air_near;
import clear;
import cloud_shade;
import compact;
import environment;
import glass;
import free_lamps;
import gbuffer;         // ViewRays only: the G-buffer itself is not bound
__exported import leaves;
__exported import path_surface;
import pbr;
import pbr_sample;
import aged;
import rain_data;
import random;
import raytrace;
import scene_data;
import shore;
import sun_ray;
import water;
__exported import lights;

// Must match PathCounters in pathtracer.cpp.
struct PathCounters {
    uint dropped;               // paths whose light was not a plain number
    uint gave_up;               // rays that met too many masked parts
};
// Must match PathFrame in pathtracer.cpp.
struct PathFrame {
    ViewRays view;
    float4 to_sun;              // xyz: unit vector, w: the sun's apparent radius, as a tangent
    float4 sun_light;           // rgb: light arriving from the sun, w: strength of the environment
    uint4 options;              // x: bounces, y: seed, z: deliberate mistake, w: 1 = furnace
    float4 limits;              // x: most light one path may bring, 0 = no limit; y: for pathfast.slang;
                                // z: 1 = every path through its pixel's centre; w: changes when something has moved
    SceneRef scene;
    PathCounters* counters;     // also puts the four-component members of `environment` where Vulkan
    EnvironmentRef environment; //   wants them: at multiples of 16 bytes, 24 bytes into it
    CompactTriangle* triangles; // for pathfast.slang only
    uint* first_triangles;
    LightListRef lights;        // everything that glows, to choose from
    Rain rain;                  // for the rings on puddles
    AgeRef age;                 // how used things look; `much` is 0 where all is new
    Water* water;               // the pool, if there is one
    uint2 behind_glass;         // x: 1 = behind clear bodies the sun is found by chance, as everything else is; without it the sun shines through them, not bent.
                                //    2 = there is a pool;
                                // y: changes when the water has moved
    AirNear air;                // between things, by day
    CloudShade shade;           // where clouds take the sun away
};
// Must match PathPush in pathtracer.cpp.
struct Push {
    PathFrame* frame;
    uint first_row, row_count;  // cs_trace: this dispatch's band. cs_show: rows from first_row on hold nothing yet
    uint sample;                // number of the sample; 0 starts a new sum
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 1)]] RaytracingAccelerationStructure world;
[[vk::binding(1, 1)]] [[vk::image_format("rgba32f")]] RWTexture2D<float4> sum;     // rgb: light, a: number of samples
[[vk::binding(2, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;

static const uint MAX_BOUNCES = 16;            // kMaxBounces in pathtracer.h
static const uint ROULETTE_FROM = 4;           // the bounce after which paths may be ended early

// Deliberate mistakes (--set break=N), to prove that the tests notice them.
// Each is wrong arithmetic only: none changes what memory is read or how
// long a loop runs.
static const uint kNoCosine = 20, kWrongPdf = 21, kNoMisWeight = 22, kRouletteUnpaid = 23, kSunTwice = 24,
                  kColorlessBounce = 25, kNoOffset = 26;

// Not a plain number? By its bits: a shader compiler may assume that numbers
// are never NaN and drop a comparison that asks.
bool broken(float3 x)
{
    return any((asuint(x) & 0x7f800000) == 0x7f800000);
}

// book-begin: power-heuristic
// How much to trust a direction found one way (probability `used`) when it
// could have been found another way too (`other`). The two weights of a
// direction add up to 1. (Veach 1997, power heuristic.) Divided first:
// the squares of large probabilities would overflow.
float mis_weight(float used, float other)
{
    if (!(used > 0)) return 0;
    const float ratio = other / used;
    return 1 / (1 + ratio * ratio);
}
// book-end: power-heuristic

// Light from the surroundings. In the furnace it is 1 from everywhere.
float3 surroundings(PathFrame f, float3 direction)
{
    return f.sun_light.w * (f.options.w != 0 ? float3(1) : environment_light(f.environment, direction));
}

// What the eye itself sees where nothing stands: the sky, and the sun in it.
float3 sky_behind_all(PathFrame f, float3 direction)
{
    const float4 sky = environment_seen(f.environment, direction);
    const float3 light = f.sun_light.w > 0 ? f.sun_light.w * (f.options.w != 0 ? float3(1) : sky.rgb) : float3(0);
    return light + sun_disc(f.environment, direction, f.to_sun, f.sun_light.rgb, sky.a);
}

bool sun_by_chance_only(PathFrame f) { return (f.behind_glass.x & 1) != 0; }
bool has_pool(PathFrame f) { return (f.behind_glass.x & 2) != 0; }

// The share of light that arrives here from far away in `direction`.
float3 arriving(PathFrame f, float3 origin, float3 direction, inout uint gave_up, bool straight = false)
{
    return light_through(world, f.scene, origin, direction, 0, 1e9, f.options.z, gave_up, straight);
}

// The sun at a place in the pool, going on towards v.
float3 sun_under_water(PathFrame f, PathSurface p, float3 v, float3 origin, float3 l, inout uint gave_up)
{
    Water* w = f.water;
    const uint mistake = f.options.z;
    SunInWater s = sun_in_water(w, p.position, l, mistake);
    const float pattern = with_waves(w, s, w.level.w > 0 ? sample_finest(uint(w.level.w), s.pattern) : float4(1, 0, 0, 0), mistake);
    const float cosine = dot(p.surface.n, s.direction);
    if (!(cosine > 0) || dot(p.geometric_normal, s.direction) <= 0) return 0;
    bool too_many;
    if (ray_blocked_checked(world, f.scene, origin, s.enters - origin, 0, 1, too_many)) return 0;
    const float3 share = light_through(world, f.scene, s.enters, l, 0, 1e9, mistake, gave_up, false, kSolidThings | kPanes);
    if (!any(share > 0)) return 0;
    return brdf(p.surface, v, s.direction) * sunlight_on(f.shade, f.sun_light.rgb, p.position) * s.share * share * (cosine * pattern);
}

// Light that reaches a surface straight from the sun and the surroundings,
// and goes on towards v.
// in_water: p lies in the pool.
float3 direct_light(PathFrame f, PathSurface p, float3 v, float3 origin, inout Random random, inout uint gave_up, bool in_water = false)
{
    const Surface s = p.surface;
    const uint mistake = f.options.z;
    float3 light = 0;

    // book-begin: sun
    // No bounce ever finds the sun, which is not part of the surroundings.
    // So this ray brings all of its light, and needs no weight.
    float3 l = f.to_sun.xyz;
    const float2 at = float2(random_next(random), random_next(random));
    if (f.to_sun.w > 0) l = towards_sun(l, f.to_sun.w, at);
    float cosine = dot(s.n, l);
    if (in_water && !sun_by_chance_only(f)) {
        if (f.options.w == 0 && l.y > 0 && sun_shines(f.shade, f.sun_light.rgb)) light += sun_under_water(f, p, v, origin, l, gave_up);
    } else if (f.options.w == 0 && cosine > 0 && sun_shines(f.shade, f.sun_light.rgb)) {
        const float lifted = lifted_for_sun(f.scene, p, l, origin, mistake);
        const float3 share = lifted > 0 || dot(p.geometric_normal, l) > 0 ? arriving(f, origin + p.geometric_normal * lifted, l, gave_up, !sun_by_chance_only(f)) : float3(0);
        if (any(share > 0)) light += brdf(s, v, l) * sunlight_on(f.shade, f.sun_light.rgb, p.position) * (mistake == kNoCosine ? 1 : cosine) * (mistake == kSunTwice ? 2 : 1) * share;
    }
    // book-end: sun

    // book-begin: surroundings
    // One direction chosen by the surroundings' brightness.
    if (f.sun_light.w > 0) {
        const float2 u = float2(random_next(random), random_next(random));
        const EnvironmentSample e = environment_sample(f.environment, u);
        cosine = dot(s.n, e.direction);
        if (e.pdf > 0 && cosine > 0 && dot(p.geometric_normal, e.direction) > 0) {
            const float3 share = arriving(f, origin, e.direction, gave_up);
            const float weight = mistake == kNoMisWeight ? 1 : mis_weight(e.pdf, brdf_pdf(s, v, e.direction));
            const float3 sky = f.options.w != 0 ? surroundings(f, e.direction) : f.sun_light.w * e.light;
            if (any(share > 0)) light += brdf(s, v, e.direction) * sky * ((mistake == kNoCosine ? 1 : cosine) * weight / e.pdf) * share;
        }
    }
    // book-end: surroundings
    return light;
}

// book-begin: lamps
// Light from a lamp that was chosen on purpose, going on towards v. A bounce
// could have hit the same lamp, so what each of the two brings is weighted:
// here, and in lamp_weight where a bounce did. Whoever calls this must follow
// the bounce as well, or the other half is missing.
float3 lamp_light(PathFrame f, PathSurface p, float3 v, float3 origin, inout Random random, inout uint gave_up)
{
    const ChosenLight chosen = choose_light(f.lights, f.scene, p, v, origin, f.options.z, random);
    if (!any(chosen.light > 0)) return 0;
    const float3 share = light_through(world, f.scene, origin, chosen.ray, 0, 1, f.options.z, gave_up);
    if (!any(share > 0)) return 0;
    return share * chosen.light * brdf(p.surface, v, chosen.direction) *
           (f.options.z == kNoLampWeight ? 1 : mis_weight(chosen.claim, brdf_pdf(p.surface, v, chosen.direction)));
}

// How much of a lamp's light counts that a ray from `origin` found: all of it
// if nobody chooses lamps, or if the ray comes from the camera (`found` = 0).
float lamp_weight(LightListRef lights, Hit hit, PathSurface p, float3 origin, float found, bool bodies, uint mistake)
{
    if ((lights.candidates == 0 && (!bodies || lights.free.bodies == 0)) || !(found > 0) || !any(p.emission > 0) || mistake == kNoLampWeight) return 1;
    return mis_weight(found, light_claim(lights, hit, p, origin, bodies, mistake));
}
// book-end: lamps

// Light from the lamps that travel and vanish. No bounce can hit one of them, so all of it comes from here.
float3 free_lamp_light(PathFrame f, PathSurface p, float3 v, float3 origin, inout Random random, inout uint gave_up)
{
    float counts;
    const uint number = free_any(f.lights.free, p.surface, v, origin, f.options.z, random, counts);
    const float2 u = float2(random_next(random), random_next(random));
    if (number == NO_FREE_LAMP) return 0;
    const FreePoint at = free_point(f.lights.free.lamps[number], origin, u, f.options.z);
    const float cosine = dot(p.surface.n, at.direction);
    if (!(cosine > 0) || dot(p.geometric_normal, at.direction) <= 0 || !any(at.light > 0)) return 0;
    const float3 share = light_through(world, f.scene, origin, at.ray, 0, 1, f.options.z, gave_up);
    const float weight = at.claim > 0 && f.options.z != kBodyTwice ? mis_weight(at.claim, brdf_pdf(p.surface, v, at.direction)) : 1;
    return brdf(p.surface, v, at.direction) * at.light * (cosine * counts * weight) * share;
}

// book-begin: next-thing
// The next thing in a path's way. At a pane chance decides: as often as the
// pane mirrors, the path is thrown back there, and else it goes on as if
// nothing had been. So the shares need no weights, and only the tint is left to
// pay for. To go on is no bounce: the ray stays the one that left `origin`,
// which is what lamps are weighed by. Whoever gets a pane back (`mirrored`)
// treats it as white, smooth metal: then sun, sky and lamps are seen in it as
// in any other mirror. tint: false in the furnace, where all must stay white.
struct Way {
    float3 through;             // times this, whatever is found
    bool mirrored;
    bool lost;                  // too much in the way: nothing found does not mean the sky
};

Hit next_thing(SceneRef scene, bool camera, inout float3 origin, float3 ray, float from, bool tint, uint mistake, inout Random random, out Way way)
{
    way = {float3(1), false, false};
    for (uint panes = 0; panes <= MAX_PANES; ++panes) {
        Hit hit;
        // The camera sees what the rasterizer would draw: nothing before
        // the near plane, no backs of one-sided surfaces.
        // Light is stopped by both sides, as for shadows.
        if (camera) hit = trace_drawn(world, scene, origin, ray, from, 1e9, way.lost, kEverything);
        else hit = trace_closest_checked(world, scene, origin, ray, from, 1e9, way.lost, kEverything);
        if (!hit.found || !is_pane(scene, hit.instance)) return hit;
        const Pane pane = pane_at(scene, hit.instance, hit.triangle, hit.bary, ray, mistake);
        if (random_next(random) < pane.mirrors) {
            way.mirrored = true;
            return hit;
        }
        if (tint) way.through *= pane.passes / max(1 - pane.mirrors, 1e-6);
        from = hit.t + max(1e-4, 1e-5 * hit.t);
        if (mistake == kWeighedFromPane && !camera) {
            origin += ray * from;
            from = 0;
        }
    }
    way.lost = true;            // one pane too many: a wall
    return {};
}
// book-end: next-thing

// The sun's own light, for a ray that nobody has aimed. The same sun as in towards_sun:
// a disc that is as bright everywhere, at distance 1 as large as its tangent says.
float3 sun_by_chance(PathFrame f, float3 direction)
{
    const float ahead = dot(direction, f.to_sun.xyz), size = f.to_sun.w;
    if (f.options.w != 0 || !(size > 0) || ahead <= 0 || length(direction - ahead * f.to_sun.xyz) >= size * ahead) return 0;
    return f.sun_light.rgb / (kPi * size * size * ahead * ahead * ahead);
}

// book-begin: cross-face
// A path meets a face of a clear body. As with a pane, chance decides whether it is thrown
// back or goes on, as often as the face does either, so the shares need no weights. But
// here the way on is another one, and light that enters gets denser: what came from the
// whole sky is squeezed into a cone, and what one sees is light per angle. Hence n * n; on the
// way out it gets as thin again.
// medium: what a centimetre of what the path is in leaves of the light; 1: air.
// So nobody can aim at anything from in there, or from behind a face: which way light
// would have to go, nobody knows. Whatever such a path finds, it finds by chance,
// and all of it counts.
void cross_face(SceneRef scene, Hit hit, PathSurface p, uint mistake, inout float3 origin, inout float3 direction, inout float3 through, inout float3 medium, inout Random random)
{
    const Material m = load_material(scene.materials + material_of(scene.instances[hit.instance].material_flags));
    const float index = max(-m.emissive_metallic.a, 1), ratio = hit.front ? 1 / index : index;
    const float share = face_share(dot(p.surface.n, -direction), ratio, mistake);
    float3 on;
    const bool passes = bend(direction, p.surface.n, ratio, mistake, on) && random_next(random) >= share;
    float3 side = -p.geometric_normal;          // where the path goes on
    if (!passes || dot(on, side) <= 0) {        // the shading normal may lean so far that the way on is none
        on = reflect(direction, p.surface.n);
        if (dot(on, p.geometric_normal) <= 0) on = reflect(direction, p.geometric_normal);
        side = p.geometric_normal;
    } else {
        medium = hit.front ? m.base_color.rgb : float3(1);
        if (mistake != kRadianceKept) through *= ratio * ratio;
    }
    origin = p.position + side * leaving_offset(p.position, origin);
    direction = on;
}
// book-end: cross-face

// book-begin: lake-reference
// A lake for the reference. Its surface is level, and its normals lean as the waves do. A pixel shows each piece of it as large as it is turned to the
// eye (the rest hides behind it), so that is what a sample counts for. Lights: daylight for the water's own colour, and the sun.
float3 lake_daylight(PathFrame f, float3 position, float2 u)
{
    const float flat = sqrt(u.x), turn = 6.2831853 * u.y;
    return environment_light(f.environment, float3(flat * cos(turn), sqrt(1 - u.x), flat * sin(turn))) * f.sun_light.w * kPi + sunlight_on(f.shade, f.sun_light.rgb, position) * max(f.to_sun.y, 0);
}
float3 lake_deep(Water* w, float3 daylight, float metres) { return any(daylight > 0) ? lake_body(w, daylight, metres) * (w.clearness.a * w.clearness.a) : float3(0); }
// The sun in a wave, from a hundredth of what the pixel covers around this place: by chance nobody would find it. How much the slopes differ in it follows from three of them.
float lake_glint(Water* w, float2 at, float3 v, float3 l, float wide, float counts)
{
    const float3 h = normalize(v + l);
    if (h.y < 0.05) return 0;
    const float2 along = v.xz / max(length(v.xz), 1e-5), here = lake_slope(w, at);
    const float2 a = lake_slope(w, at + along * (wide / max(v.y, 1e-3))) - here, b = lake_slope(w, at + float2(-along.y, along.x) * wide) - here, off = -h.xz / h.y - here;
    const float still = w.body.w + w.lake.y, xx = a.x * a.x + b.x * b.x + still, zz = a.y * a.y + b.y * b.y + still, xz = a.x * a.y + b.x * b.y, det = max(xx * zz - xz * xz, 1e-14);
    const float q = (zz * off.x * off.x + xx * off.y * off.y - 2 * xz * off.x * off.y) / det;
    if (q > 40) return 0;
    return face_share(dot(h, v), 1 / w.clearness.a, 0) * exp(-0.5 * q) / (6.2831853 * sqrt(det)) / (4 * h.y * h.y * h.y * h.y * max(counts, 1e-4));
}
float3 lake_sun(PathFrame f, float3 position, float3 direction, float away, float counts, inout uint gave_up)
{
    const float3 l = f.to_sun.xyz;
    if (!(l.y > 0)) return 0;
    const float glint = lake_glint(f.water, position.xz, -direction, l, 0.029 * 2 * length(f.view.down.xyz) / f.view.size.y * away, counts);
    if (!(glint > 0)) return 0;
    return glint * sunlight_on(f.shade, f.sun_light.rgb, position) * arriving(f, position + float3(0, 1e-3, 0), l, gave_up);
}
// book-end: lake-reference

// book-begin: path
// The light that one random path brings to a pixel. At most `bounces`
// surfaces scatter it.
float3 trace_path(PathFrame f, uint2 pixel, inout Random random, inout uint gave_up, out float counts)
{
    counts = 1;
    bool glitters = false;
    float3 deep = 0;            // daylight on the lake, for what is in it
    const uint mistake = f.options.z;
    const uint bounces = clamp(f.options.x, 1, MAX_BOUNCES);

    // Anywhere within the pixel, not just its centre: this smooths edges.
    // Unless the picture as a whole is shifted instead, from frame to frame.
    float2 jitter = float2(random_next(random), random_next(random));
    if (f.limits.z != 0) jitter = 0.5;
    const float2 at = (float2(pixel) + jitter) / float2(f.view.size.xy) * 2 - 1;
    const float3 ray = f.view.forward.xyz + at.x * f.view.right.xyz + at.y * f.view.down.xyz;

    float3 light = 0;            // collected so far
    float3 through = 1;          // the share of any further light that reaches the camera
    float3 origin = f.view.camera.xyz, direction = normalize(ray);
    float found_by_bounce = 0;   // probability with which the last bounce chose `direction`; 0: nobody has aimed at what it finds
    float3 medium = 1;           // what a centimetre of the glass or water around leaves of the light
    uint faces = 0;              // of clear bodies, met so far
    bool bent = false;           // since the last bounce, or on the way from the camera

    for (uint i = 0; i <= bounces; ++i) {
        // book-begin: next-hit
        Way way;
        const bool camera = i == 0 && !bent;
        const Hit hit = next_thing(f.scene, camera, origin, camera ? ray : direction, camera ? f.view.camera.w : 0, f.options.w == 0, mistake, random, way);
        gave_up += way.lost ? 1 : 0;
        through *= way.through;
        if (hit.found && any(medium < 1)) {
            light += through * lake_deep(f.water, deep, hit.t);
            deep = 0;
            through *= absorbed(medium, hit.t, mistake);
        }
        else if (hit.found && f.air.lost.w > 0) {
            const float metres = hit.t * (camera ? length(ray) : 1);
            light += through * air_adds(f.air, direction, metres, f.to_sun.xyz, mistake);
            through *= air_leaves(f.air, metres);
        }
        if (!hit.found && !way.lost) {
            float weight = 1;    // from the camera there was no other way to find it
            if (i > 0 && !bent && mistake != kNoMisWeight) weight = mis_weight(found_by_bounce, environment_pdf(f.environment, direction));
            if (camera) light += through * sky_behind_all(f, direction);
            else if (f.sun_light.w > 0) light += through * surroundings(f, direction) * weight;
            if (bent && !glitters && (i == 0 || sun_by_chance_only(f))) light += through * sun_by_chance(f, direction);     // else the last surface has asked
        }
        if (!hit.found) break;
        bool foamy = false;
        if (is_clear(f.scene, hit.instance)) {
            if (++faces > MAX_FACES) break;     // for ever around in a ball: its triangles only pretend to be round
            PathSurface face = surface_at(f.scene, hit, direction);
            if (has_pool(f)) {
                const float white = hit.front && on_pool(f.water, face.surface.n, face.position) ? foam_at(f.water, face.position.xz) : 0;
                foamy = white > 0 && random_next(random) < white;
                face.surface.n = waved(f.water, face.surface.n, face.position, 0, mistake);
                if (is_lake(f.water) && on_pool(f.water, face.geometric_normal, face.position)) {
                    const float2 slope = lake_slope(f.water, face.position.xz);
                    face.surface.n = normalize(float3(-slope.x, 1, -slope.y)) * (face.geometric_normal.y > 0 ? 1 : -1);
                    if (camera && hit.front) {
                        counts = max(-dot(direction, face.surface.n) / face.surface.n.y, 0);
                        if (counts <= 0) return 0;
                        deep = lake_daylight(f, face.position, float2(random_next(random), random_next(random)));
                        light += through * lake_sun(f, face.position, direction, hit.t * length(ray), counts, gave_up);
                        glitters = true;
                    }
                }
            }
            if (!foamy) {
                cross_face(f.scene, hit, face, mistake, origin, direction, through, medium, random);
                bent = true;
                found_by_bounce = 0;
                --i;                // that was no bounce
                continue;
            }
        }
        // book-end: next-hit

        const bool old = f.age.much > 0;
        PathSurface p = surface_at(f.scene, hit, direction, f.rain.wet > 0 || old ? kWetCloseBy : kDry);
        if (old) age_on(p, f.age, hit.instance, direction);
        if (!way.mirrored) rain_on(p, f.rain, direction, 0, f.rain.wet > 0);       // panes stay dry
        if (has_pool(f) && is_lake(f.water)) shore_on(p.surface, f.water, p.position, p.wet.porosity, mistake);
        if (f.options.w != 0 || way.mirrored) {  // the furnace: every surface a white metal that does not glow
            p.surface.base_color = 1;
            p.surface.metallic = 1;
            p.emission = 0;
        }
        if (foamy) p.surface = foam_surface();
        if (f.options.w != 0 || way.mirrored || foamy) p.leaf.share = 0, p.surface.finish = kSkin;
        light += through * p.emission * lamp_weight(f.lights, hit, p, origin, found_by_bounce, true, mistake);
        // The last surface scattered this ray to where only light counts that
        // starts there: the surroundings, or something that glows.
        if (i == bounces) break;

        float3 v = -direction;
        const Leaf leaf = leaf_or_wrong(p.leaf, p.surface, mistake);
        if (leaf.share > 0) {           // one side by chance, for both
            leaf_side(p.surface, p.geometric_normal, v, leaf, random_next(random) < 0.5);
            through *= 2;
        }
        const float offset = mistake == kNoOffset ? 0 : leaving_offset(p.position, origin);
        origin = p.position + p.geometric_normal * offset;
        const bool in_water = has_pool(f) && any(medium < 1) && in_pool(f.water, p.position.xz) && p.position.y < f.water.level.x;
        light += through * direct_light(f, p, v, origin, random, gave_up, in_water);
        if (f.lights.candidates > 0) light += through * lamp_light(f, p, v, origin, random, gave_up);
        if (f.lights.free.count > 0) light += through * free_lamp_light(f, p, v, origin, random, gave_up);

        // book-begin: bounce
        Surface s = p.surface;
        if (mistake == kColorlessBounce) s.base_color = 1;
        const float3 u = float3(random_next(random), random_next(random), random_next(random));
        BrdfSample b = brdf_sample(s, v, u);
        if (!(b.pdf > 0) || dot(p.geometric_normal, b.direction) <= 0) break;   // into the surface
        const float cosine = max(dot(s.n, b.direction), 1e-3);
        if (mistake == kNoCosine) b.weight /= cosine;
        if (mistake == kWrongPdf) b.weight *= b.pdf * kPi / cosine;   // as if chosen by the cosine alone
        through *= b.weight;
        found_by_bounce = b.pdf;
        direction = b.direction;
        bent = false;
        // book-end: bounce

        // book-begin: roulette
        // Paths that carry little are ended by chance; the survivors carry
        // more in return, so the mean stays right.
        if (i + 1 >= ROULETTE_FROM) {
            const float survive = min(max(through.x, max(through.y, through.z)), 0.95);
            if (!(random_next(random) < survive)) break;
            if (mistake != kRouletteUnpaid) through /= survive;
        }
        // book-end: roulette
    }
    return light;
}
// book-end: path

// Many invocations at a time, except where a test runs this file on the CPU.
void add_to(uint* counter, uint amount)
{
    __target_switch
    {
    case cpp: *counter += amount;
    default: InterlockedAdd(*counter, amount);
    }
}

// book-begin: accumulate
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_trace(uint3 id : SV_DispatchThreadID)
{
    const PathFrame f = *push.frame;
    const uint2 pixel = uint2(id.x, id.y + push.first_row);
    if (any(pixel >= f.view.size.xy) || id.y >= push.row_count) return;

    Random random = random_start(pixel, push.sample + f.options.y * 0x9E3779B9u);
    uint gave_up = 0;
    float counts;
    float3 light = trace_path(f, pixel, random, gave_up, counts);
    if (gave_up > 0) add_to(&f.counters->gave_up, gave_up);

    float4 total = push.sample == 0 ? float4(0) : sum[pixel];
    if (broken(light)) {
        add_to(&f.counters->dropped, 1);   // one NaN would stay in the sum for ever
    } else {
        const float brightest = max(light.x, max(light.y, light.z));
        if (f.limits.x > 0 && brightest > f.limits.x) light *= f.limits.x / brightest;
        total += float4(light * counts, counts);
    }
    sum[pixel] = total;
}

// The mean so far, for the tone mapper.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_show(uint3 id : SV_DispatchThreadID)
{
    const uint2 pixel = id.xy;
    if (any(pixel >= push.frame->view.size.xy)) return;
    const float4 total = pixel.y < push.first_row ? sum[pixel] : float4(0);
    hdr[pixel] = float4(total.a > 0 ? min(total.rgb / total.a, 65000) : float3(0), 1);
}
// book-end: accumulate
