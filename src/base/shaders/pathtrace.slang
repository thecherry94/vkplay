// The reference path tracer: follows light backwards from the camera, one
// path per pixel and dispatch, and adds each path's light to a sum. Slow and
// right. Driven by base/pathtracer.cpp, which also decides how much is
// traced per dispatch and per frame.
//
// Set 0 is the texture table (declared in raytrace.slang), set 1 what is
// declared here.
import compact;
import environment;
import gbuffer;         // ViewRays only: the G-buffer itself is not bound
import pbr;
import pbr_sample;
import random;
import raytrace;
import scene_data;
import sun_ray;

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
                                // z: 1 = every path through its pixel's centre
    SceneRef scene;
    PathCounters* counters;     // also puts the four-component members of `environment` where Vulkan
    EnvironmentRef environment; //   wants them: at multiples of 16 bytes, 24 bytes into it
    CompactTriangle* triangles; // for pathfast.slang only
    uint* first_triangles;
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

// book-begin: hit-surface
struct PathSurface {
    Surface surface;
    float3 position;
    float3 geometric_normal;    // the triangle's own, on the side the ray came from
    float3 emission;
};

// The material where a ray hit: the same as surface_of in model.slang, which
// draws the G-buffer, but the corners are blended here and textures are read
// at full resolution. Many jittered samples per pixel do the filtering, and
// filter the light rather than the texture.
PathSurface surface_at(SceneRef scene, Hit hit, float3 direction)
{
    const Instance instance = scene.instances[hit.instance];
    const float3x3 linear = (float3x3)instance.world;
    const float3 weights = float3(1 - hit.bary.x - hit.bary.y, hit.bary);
    float3 corners[3];
    float3 normal = 0, tangent = 0, bitangent = 0;
    float2 uv = 0;
    PathSurface p;
    p.position = 0;
    for (uint i = 0; i < 3; ++i) {
        const Vertex v = scene.vertices[instance.geometry.y + scene.indices[instance.geometry.x + 3 * hit.triangle + i]];
        corners[i] = mul(instance.world, float4(v.position_u.xyz, 1)).xyz;
        p.position += weights[i] * corners[i];
        normal += weights[i] * mul((float3x3)instance.normal, v.normal_v.xyz);
        tangent += weights[i] * mul(linear, v.tangent.xyz);
        bitangent += weights[i] * mul(linear, cross(v.normal_v.xyz, v.tangent.xyz) * v.tangent.w);
        uv += weights[i] * float2(v.position_u.w, v.normal_v.w);
    }
    const float3 across = cross(corners[1] - corners[0], corners[2] - corners[0]);
    const float length2 = dot(across, across);
    p.geometric_normal = length2 > 0 ? across * ((dot(across, direction) > 0 ? -1 : 1) / sqrt(length2)) : -direction;

    const Material m = scene.materials[instance.geometry.z];
    float3 n = normalize(normal);
    if (m.textures.z != 0) {
        float3 t = sample_finest(m.textures.z, uv).xyz * 2 - 1;
        t.xy *= m.params.y;
        n = normalize(normalize(tangent) * t.x + normalize(bitangent) * t.y + n * t.z);
    }
    if (!hit.front) n = -n;     // every surface has two sides for light; only the camera looks through some
    const float4 metal_rough = sample_finest(m.textures.y, uv);
    p.surface.base_color = m.base_color.rgb * sample_finest(m.textures.x, uv).rgb;
    p.surface.metallic = saturate(m.emissive_metallic.a * metal_rough.b);
    p.surface.roughness = saturate(m.params.x * metal_rough.g);
    p.surface.n = n;
    p.emission = m.emissive_metallic.rgb * sample_finest(m.more.x, uv).rgb;
    return p;
}
// book-end: hit-surface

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

bool blocked(SceneRef scene, float3 origin, float3 direction, inout uint gave_up)
{
    bool too_many;
    const bool result = ray_blocked_checked(world, scene, origin, direction, 0, 1e9, too_many);
    gave_up += too_many ? 1 : 0;
    return result;
}

// Light that reaches a surface straight from the sun and the surroundings,
// and goes on towards v.
float3 direct_light(PathFrame f, PathSurface p, float3 v, float3 origin, inout Random random, inout uint gave_up)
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
    if (f.options.w == 0 && cosine > 0 && dot(p.geometric_normal, l) > 0 && any(f.sun_light.rgb > 0) &&
        !blocked(f.scene, origin, l, gave_up)) {
        light += brdf(s, v, l) * f.sun_light.rgb * (mistake == kNoCosine ? 1 : cosine) * (mistake == kSunTwice ? 2 : 1);
    }
    // book-end: sun

    // book-begin: surroundings
    // One direction chosen by the surroundings' brightness.
    if (f.sun_light.w > 0) {
        const float2 u = float2(random_next(random), random_next(random));
        const EnvironmentSample e = environment_sample(f.environment, u);
        cosine = dot(s.n, e.direction);
        if (e.pdf > 0 && cosine > 0 && dot(p.geometric_normal, e.direction) > 0 &&
            !blocked(f.scene, origin, e.direction, gave_up)) {
            const float weight = mistake == kNoMisWeight ? 1 : mis_weight(e.pdf, brdf_pdf(s, v, e.direction));
            const float3 arriving = f.options.w != 0 ? surroundings(f, e.direction) : f.sun_light.w * e.light;
            light += brdf(s, v, e.direction) * arriving * ((mistake == kNoCosine ? 1 : cosine) * weight / e.pdf);
        }
    }
    // book-end: surroundings
    return light;
}

// book-begin: path
// The light that one random path brings to a pixel. It touches at most
// `bounces` surfaces.
float3 trace_path(PathFrame f, uint2 pixel, inout Random random, inout uint gave_up)
{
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
    float found_by_bounce = 0;   // probability with which the last bounce chose `direction`

    for (uint i = 0; i <= bounces; ++i) {
        // book-begin: next-hit
        Hit hit = {};
        bool missed;
        if (i == 0) {
            // The camera sees what the rasterizer would draw: nothing before
            // the near plane, no backs of one-sided surfaces.
            hit = trace_drawn(world, f.scene, origin, ray, f.view.camera.w, 1e9);
            missed = !hit.found;
        } else if (i < bounces) {
            // Light is stopped by both sides, as for shadows.
            bool too_many;
            hit = trace_closest_checked(world, f.scene, origin, direction, 0, 1e9, too_many);
            gave_up += too_many ? 1 : 0;
            missed = !hit.found && !too_many;
        } else {
            // Beyond the last surface only the surroundings count.
            missed = !blocked(f.scene, origin, direction, gave_up);
        }
        if (missed) {
            float weight = 1;    // from the camera there was no other way to find it
            if (i > 0 && mistake != kNoMisWeight) weight = mis_weight(found_by_bounce, environment_pdf(f.environment, direction));
            if (f.sun_light.w > 0) light += through * surroundings(f, direction) * weight;
        }
        if (!hit.found) break;
        // book-end: next-hit

        PathSurface p = surface_at(f.scene, hit, direction);
        if (f.options.w != 0) {  // the furnace: every surface a white metal that does not glow
            p.surface.base_color = 1;
            p.surface.metallic = 1;
            p.emission = 0;
        }
        light += through * p.emission;

        const float3 v = -direction;
        const float offset = mistake == kNoOffset ? 0 : leaving_offset(p.position, origin);
        origin = p.position + p.geometric_normal * offset;
        light += through * direct_light(f, p, v, origin, random, gave_up);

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
    float3 light = trace_path(f, pixel, random, gave_up);
    if (gave_up > 0) add_to(&f.counters->gave_up, gave_up);

    float4 total = push.sample == 0 ? float4(0) : sum[pixel];
    if (broken(light)) {
        add_to(&f.counters->dropped, 1);   // one NaN would stay in the sum for ever
    } else {
        const float brightest = max(light.x, max(light.y, light.z));
        if (f.limits.x > 0 && brightest > f.limits.x) light *= f.limits.x / brightest;
        total += float4(light, 1);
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
