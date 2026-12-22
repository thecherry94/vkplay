// The path tracer once more, made fast. pathtrace.slang stays the reference:
// everything here must give the same mean. Each idea can be switched on by
// itself (--set rays=N, the numbers are PathFeature in base/pathtracer.h),
// so that each can be measured by itself.
//
// `f` is an address here, not a copy: what a shader holds in registers while a
// ray is under way slows it down, and the frame's data are 256 bytes.
//
// Compiled three times: as a compute shader that traces rays inline, like the
// reference, and with RAY_PIPELINE for ray tracing pipelines, whose
// invocations the hardware can sort between two rays; that once for each of
// the two extensions that offer it.
import compact;
import environment;
import pathtrace;       // PathFrame, the bindings, and whatever is the same
import pbr;
import pbr_sample;
import random;
import raytrace;
import scene_data;
import sun_ray;

// Must match PathFeature in pathtracer.h. The others concern the C++ side.
static const uint kQuickCamera = 2, kCompactHits = 4, kLateLight = 8, kTextureCones = 16, kOneLight = 32,
                  kEarlyRoulette = 64, kReorder = 256;

// book-begin: features
// Fixed when the pipeline is created, so the compiler removes what is
// switched off. Only a test on the CPU asks at run time.
[[vk::constant_id(0)]] const uint pipeline_features = 0;

bool has(PathFrame* f, uint feature)
{
    __target_switch
    {
    case cpp: return (uint(f->limits.y) & feature) != 0;
    default: return (pipeline_features & feature) != 0;
    }
}
// book-end: features

// ---- Following a ray --------------------------------------------------------

#ifdef RAY_PIPELINE

struct RayPayload {
    uint candidates;            // masked triangles met so far
};

RayDesc ray_from(float3 origin, float3 direction, float t_min)
{
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = direction;
    ray.TMin = t_min;
    ray.TMax = 1e9;
    return ray;
}

// book-begin: any-hit
// The one shader the hardware calls by itself: for triangles that are not
// known to be solid. It plays the part of the loop in raytrace.slang, with
// the same limit.
[shader("anyhit")]
void ah_solid(inout RayPayload payload, BuiltInTriangleIntersectionAttributes at)
{
    if (++payload.candidates > MAX_CANDIDATES) AcceptHitAndEndSearch();
    const SceneRef scene = push.frame->scene;
    const uint instance = InstanceID() + GeometryIndex();
    if ((RayFlags() & RAY_FLAG_FORCE_NON_OPAQUE) != 0) {
        // A camera ray that has to look through the backs of one-sided parts.
        const uint flags = instance_flags(scene, instance);   // 1 masked, 2 double-sided
        if (HitKind() != HIT_KIND_TRIANGLE_FRONT_FACE && (flags & 2) == 0) IgnoreHit();
        if ((flags & 1) == 0) return;
    }
    if (!solid_at(scene, instance, PrimitiveIndex(), at.barycentrics)) IgnoreHit();
}
// book-end: any-hit

// Never called: the ray generation shader looks at the result itself. The
// table still has a row for it, so that no number in it leads nowhere.
[shader("miss")]
void ms_nothing(inout RayPayload payload)
{
}

bool fast_blocked(PathFrame* f, float3 origin, float3 direction, inout uint gave_up)
{
    RayPayload payload = {0};
    const HitObject h = HitObject::TraceRay(world, RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH, 0xff, 0, 0, 0, ray_from(origin, direction, 0), payload);
    gave_up += payload.candidates > MAX_CANDIDATES ? 1 : 0;
    return h.IsHit();
}

// book-begin: reorder
// The nearest hit. With `sort`, invocations then change places, so that those
// which hit the same thing go on side by side and read the same textures.
Hit follow(PathFrame* f, float3 origin, float3 direction, float t_min, uint flags, bool sort, out bool too_many)
{
    RayPayload payload = {0};
    const HitObject h = HitObject::TraceRay(world, flags, 0xff, 0, 0, 0,
                                            ray_from(origin, direction, t_min), payload);
    if (sort && has(f, kReorder)) {
        const uint part = h.IsHit() ? h.GetInstanceID() + h.GetGeometryIndex() : 0;
        ReorderThread(h, part & 31, 5);
    }
    Hit hit = {};
    too_many = payload.candidates > MAX_CANDIDATES;
    if (h.IsHit() && !too_many) {
        hit.found = true;
        hit.instance = h.GetInstanceID() + h.GetGeometryIndex();
        hit.triangle = h.GetPrimitiveIndex();
        hit.bary = h.GetAttributes<BuiltInTriangleIntersectionAttributes>().barycentrics;
        hit.front = h.GetHitKind() == HIT_KIND_TRIANGLE_FRONT_FACE;
    }
    return hit;
}
// book-end: reorder

Hit fast_closest(PathFrame* f, float3 origin, float3 direction, out bool too_many)
{
    return follow(f, origin, direction, 0, RAY_FLAG_NONE, true, too_many);
}

Hit camera_guess(PathFrame* f, float3 origin, float3 ray)
{
    bool too_many;
    return follow(f, origin, ray, f->view.camera.w, RAY_FLAG_NONE, false, too_many);
}

Hit camera_exact(PathFrame* f, float3 origin, float3 ray)
{
    bool too_many;
    return follow(f, origin, ray, f->view.camera.w, RAY_FLAG_FORCE_NON_OPAQUE, false, too_many);
}

#else

bool fast_blocked(PathFrame* f, float3 origin, float3 direction, inout uint gave_up)
{
    return blocked(f->scene, origin, direction, gave_up);
}

Hit fast_closest(PathFrame* f, float3 origin, float3 direction, out bool too_many)
{
    return trace_closest_checked(world, f->scene, origin, direction, 0, 1e9, too_many);
}

Hit camera_guess(PathFrame* f, float3 origin, float3 ray)
{
    bool too_many;
    return trace_closest_checked(world, f->scene, origin, ray, f->view.camera.w, 1e9, too_many);
}

Hit camera_exact(PathFrame* f, float3 origin, float3 ray)
{
    return trace_drawn(world, f->scene, origin, ray, f->view.camera.w, 1e9);
}

#endif

// book-begin: quick-camera
// What the rasterizer would draw. The exact search stops at every triangle to
// ask whether its back may be seen. Nearly always the nearest triangle of all
// may, and that one the hardware finds alone. If not, search again.
Hit fast_drawn(PathFrame* f, float3 origin, float3 ray)
{
    if (has(f, kQuickCamera)) {
        const Hit hit = camera_guess(f, origin, ray);
        if (!hit.found || hit.front || (instance_flags(f->scene, hit.instance) & kDoubleSided) != 0) return hit;
    }
    return camera_exact(f, origin, ray);
}
// book-end: quick-camera

// ---- The surface at a hit ---------------------------------------------------

// book-begin: cones
// A path stands for its neighbours too: a cone, not a line. Where the cone is
// wide, a coarse mip level holds the mean of what they would all read.
// (Akenine-Moeller et al., "Improved Shader and Texture Level of Detail Using
// Ray Cones", 2021.)
struct Cone {
    float width;                // where the ray starts, in metres
    float spread;               // how much it grows per metre
};

// A direction chosen with density `pdf` stands for a solid angle of about
// 1 / pdf. Claiming all of it would blur away what light depends on; a
// twentieth of its diameter is a cautious guess.
static const float CONE_SHARE = 0.05;

float cone_from(float pdf)
{
    return CONE_SHARE * 2 / sqrt(kPi * max(pdf, 1e-6));
}

// `log_size`: log2 of the texture's side in sixteenths, 8 bits per texture.
// At least 16 texels a side remain: coarser ones mix unrelated parts of
// textures that hold several pictures.
float cone_level(float level_at_size_1, uint log_sizes, uint which)
{
    const float log_size = ((log_sizes >> (8 * which)) & 0xff) / 16.0;
    return clamp(level_at_size_1 + log_size, 0, max(log_size - 4, 0));
}
// book-end: cones

// book-begin: compact-hit
// The same as surface_at in pathtrace.slang, from one read of 96 bytes
// instead of an object, three indices and three vertices one after the other.
PathSurface compact_surface(PathFrame* f, Hit hit, float3 origin, float3 direction, inout Cone cone)
{
    const CompactPoint c = compact_point(f->triangles[f->first_triangles[hit.instance] + hit.triangle], hit.bary);
    PathSurface p;
    p.position = c.position;
    const float length2 = dot(c.across, c.across);
    p.geometric_normal = length2 > 0 ? c.across * ((dot(c.across, direction) > 0 ? -1 : 1) / sqrt(length2)) : -direction;

    const Material m = load_material(f->scene.materials + c.material);
    float level = -100;
    if (has(f, kTextureCones)) {
        cone.width += cone.spread * distance(c.position, origin);
        level = c.density + log2(max(cone.width, 1e-9) / max(abs(dot(p.geometric_normal, direction)), 0.1));
    }
    const uint sizes = m.more.y;

    float3 n = normalize(c.normal);
    if (m.textures.z != 0) {
        float3 t = normal_from_map(sample_level(m.textures.z, c.uv, cone_level(level, sizes, 2)).xy);
        t.xy *= m.params.y;
        n = normalize(normalize(c.tangent) * t.x + normalize(c.bitangent) * t.y + n * t.z);
    }
    if (!hit.front) n = -n;
    const float4 metal_rough = sample_level(m.textures.y, c.uv, cone_level(level, sizes, 1));
    p.surface.base_color = m.base_color.rgb * sample_level(m.textures.x, c.uv, cone_level(level, sizes, 0)).rgb;
    p.surface.metallic = saturate(m.emissive_metallic.a * metal_rough.b);
    p.surface.roughness = saturate(m.params.x * metal_rough.g);
    p.surface.n = n;
    p.emission = 0;
    if (any(m.emissive_metallic.rgb > 0)) {
        p.emission = m.emissive_metallic.rgb * sample_level(m.more.x, c.uv, cone_level(level, sizes, 3)).rgb;
    }
    return p;
}
// book-end: compact-hit

// ---- Light ------------------------------------------------------------------

float brightness(float3 light)
{
    return dot(light, float3(0.2126, 0.7152, 0.0722));
}

// book-begin: late-light
// The same two lights as direct_light in pathtrace.slang, but first
// everything that needs the material, then the rays. Less has to be kept
// while a ray is under way, no ray is sent whose light would not count, and
// the sky is looked up only when it is seen.
float3 fast_direct_light(PathFrame* f, PathSurface p, float3 v, float3 origin, inout Random random, inout uint gave_up)
{
    const Surface s = p.surface;
    const uint mistake = f->options.z;

    float3 to_sun = f->to_sun.xyz, from_sun = 0;
    const float2 at = float2(random_next(random), random_next(random));
    if (f->to_sun.w > 0) to_sun = towards_sun(to_sun, f->to_sun.w, at);
    float cosine = dot(s.n, to_sun);
    if (f->options.w == 0 && cosine > 0 && dot(p.geometric_normal, to_sun) > 0) {
        from_sun = brdf(s, v, to_sun) * f->sun_light.rgb * (mistake == kNoCosine ? 1 : cosine) * (mistake == kSunTwice ? 2 : 1);
    }

    float3 to_sky = 0, from_sky = 0;        // still without the sky's own light
    if (f->sun_light.w > 0) {
        const float2 u = float2(random_next(random), random_next(random));
        const EnvironmentSample e = environment_choose(f->environment, u);
        to_sky = e.direction;
        cosine = dot(s.n, to_sky);
        if (e.pdf > 0 && cosine > 0 && dot(p.geometric_normal, to_sky) > 0) {
            const float weight = mistake == kNoMisWeight ? 1 : mis_weight(e.pdf, brdf_pdf(s, v, to_sky));
            from_sky = brdf(s, v, to_sky) * ((mistake == kNoCosine ? 1 : cosine) * weight / e.pdf);
        }
    }
    // book-end: late-light

    // book-begin: one-light
    // One ray instead of two, to the light that promises more, by chance and
    // in proportion. It counts for both: divided by how often it is chosen.
    // params.x is all light of the sky, and the sky is chosen by brightness,
    // so what one sample of it brings is about the same everywhere.
    if (has(f, kOneLight)) {
        const float sun = brightness(from_sun), sky = brightness(from_sky) * f->sun_light.w * max(f->environment.params.x, 1e-3);
        if (sun > 0 && sky > 0) {
            const float share = clamp(sun / (sun + sky), 0.1, 0.9);
            if (random_next(random) < share) {
                from_sun /= share;
                from_sky = 0;
            } else {
                from_sky /= 1 - share;
                from_sun = 0;
            }
        }
    }
    // book-end: one-light

    float3 light = 0;
    if (any(from_sun > 0) && !fast_blocked(f, origin, to_sun, gave_up)) light += from_sun;
    if (any(from_sky > 0) && !fast_blocked(f, origin, to_sky, gave_up)) light += from_sky * surroundings(*f, to_sky);
    return light;
}

// ---- The path ---------------------------------------------------------------

// trace_path in pathtrace.slang, step by step, with the faster parts put in.
float3 fast_path(PathFrame* f, uint2 pixel, inout Random random, inout uint gave_up)
{
    const uint mistake = f->options.z;
    const uint bounces = clamp(f->options.x, 1, MAX_BOUNCES);
    // book-begin: early-roulette
    // In a building most of what a path finds is found early, and most walls
    // swallow half of the light. So let chance end paths from the second
    // surface on. More noise per path, but many more paths in the same time.
    const uint roulette_from = has(f, kEarlyRoulette) ? 2 : ROULETTE_FROM;
    // book-end: early-roulette

    float2 jitter = float2(random_next(random), random_next(random));
    if (f->limits.z != 0) jitter = 0.5;   // the picture as a whole is shifted instead
    const float2 at = (float2(pixel) + jitter) / float2(f->view.size.xy) * 2 - 1;
    const float3 ray = f->view.forward.xyz + at.x * f->view.right.xyz + at.y * f->view.down.xyz;

    float3 light = 0;
    float3 through = 1;
    float3 origin = f->view.camera.xyz, direction = normalize(ray);
    float found_by_bounce = 0;
    // What the camera sees is read at full resolution, as in the reference:
    // the cone opens at the first bounce.
    Cone cone = {0, 0};

    for (uint i = 0; i <= bounces; ++i) {
        Hit hit = {};
        bool missed;
        if (i == 0) {
            hit = fast_drawn(f, origin, ray);
            missed = !hit.found;
        } else if (i < bounces) {
            bool too_many;
            hit = fast_closest(f, origin, direction, too_many);
            gave_up += too_many ? 1 : 0;
            missed = !hit.found && !too_many;
        } else {
            missed = !fast_blocked(f, origin, direction, gave_up);
        }
        if (missed && f->sun_light.w > 0) {
            float weight = 1;
            if (i > 0 && mistake != kNoMisWeight) weight = mis_weight(found_by_bounce, environment_pdf(f->environment, direction));
            light += through * surroundings(*f, direction) * weight;
        }
        if (!hit.found) break;

        PathSurface p;
        if (has(f, kCompactHits)) p = compact_surface(f, hit, origin, direction, cone);
        else p = surface_at(f->scene, hit, direction);
        if (f->options.w != 0) {
            p.surface.base_color = 1;
            p.surface.metallic = 1;
            p.emission = 0;
        }
        light += through * p.emission;

        const float3 v = -direction;
        const float offset = mistake == kNoOffset ? 0 : leaving_offset(p.position, origin);
        origin = p.position + p.geometric_normal * offset;

#ifdef RAY_PIPELINE
        light += through * fast_direct_light(f, p, v, origin, random, gave_up);
#else
        if (has(f, kLateLight)) light += through * fast_direct_light(f, p, v, origin, random, gave_up);
        else light += through * direct_light(*f, p, v, origin, random, gave_up);
#endif

        Surface s = p.surface;
        if (mistake == kColorlessBounce) s.base_color = 1;
        const float3 u = float3(random_next(random), random_next(random), random_next(random));
        BrdfSample b = brdf_sample(s, v, u);
        if (!(b.pdf > 0) || dot(p.geometric_normal, b.direction) <= 0) break;
        const float cosine = max(dot(s.n, b.direction), 1e-3);
        if (mistake == kNoCosine) b.weight /= cosine;
        if (mistake == kWrongPdf) b.weight *= b.pdf * kPi / cosine;
        through *= b.weight;
        found_by_bounce = b.pdf;
        direction = b.direction;
        cone.spread += cone_from(b.pdf);

        if (i + 1 >= roulette_from) {
            const float survive = min(max(through.x, max(through.y, through.z)), 0.95);
            if (!(random_next(random) < survive)) break;
            if (mistake != kRouletteUnpaid) through /= survive;
        }
    }
    return light;
}

// As cs_trace in pathtrace.slang.
void fast_pixel(uint2 id)
{
    PathFrame* f = push.frame;
    const uint2 pixel = uint2(id.x, id.y + push.first_row);
    if (any(pixel >= f->view.size.xy) || id.y >= push.row_count) return;

    Random random = random_start(pixel, push.sample + f->options.y * 0x9E3779B9u);
    uint gave_up = 0;
    float3 light = fast_path(f, pixel, random, gave_up);
    if (gave_up > 0) add_to(&f->counters->gave_up, gave_up);

    float4 total = push.sample == 0 ? float4(0) : sum[pixel];
    if (broken(light)) {
        add_to(&f->counters->dropped, 1);
    } else {
        const float brightest = max(light.x, max(light.y, light.z));
        if (f->limits.x > 0 && brightest > f->limits.x) light *= f->limits.x / brightest;
        total += float4(light, 1);
    }
    sum[pixel] = total;
}

#ifdef RAY_PIPELINE
[shader("raygeneration")]
void rg_fast()
{
    fast_pixel(DispatchRaysIndex().xy);
}
#else
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_fast(uint3 id : SV_DispatchThreadID)
{
    fast_pixel(id.xy);
}
#endif
