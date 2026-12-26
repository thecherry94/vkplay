// The finest waves of a lake and the glitter of the sun in it, laid over the finished picture. Denoiser and upscaler have seen calmer water. A wave that is a pixel high is
// somewhere else in the next picture, and a flash of the sun is gone after a sixtieth of a second: a network that looks for the same thing there can only smear both.
// Here nothing is remembered, and nothing is left to a ray.
import environment;
import gbuffer;
import lake;
import water;

// Must match AfterFrame in base/lake.cpp.
struct AfterFrame {
    ViewRays whole, drawn;          // of the finished picture, and as the G-buffer was drawn
    float4 to_sun, sun_light;
    EnvironmentRef environment;
};
[[vk::binding(44, 1)]] ConstantBuffer<AfterFrame, ScalarDataLayout> f;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> picture;
[[vk::binding(18, 1)]] Texture2D<float4> lit_water;         // a: below 0 where the sun gets to the water
struct AfterPush { uint2 first, size; };
[[vk::push_constant]] ConstantBuffer<AfterPush> area;

// Deliberate mistakes (--set break=N).
static const uint kNoFineWaves = 1001, kGlitterIsEven = 1002;

uint bits(uint3 p)
{
    uint h = p.x * 0x8da6b343u ^ p.y * 0xd8163841u ^ p.z * 0xcb1ab31fu;
    h = (h ^ (h >> 15)) * 0x2c1b3c6du;
    h = (h ^ (h >> 12)) * 0x297a2d39u;
    return h ^ h >> 15;
}
float chance(uint3 p) { return ((bits(p) >> 8) + 0.5) / 16777216; }

// book-begin: flashes
// So many flashes as chance puts into a pixel where `mean` are to be expected, divided by that: seldom one that is bright, or many that together are even.
static const uint MOST_FLASHES = 16;
float flashes(float mean, uint3 seed)
{
    if (mean > 8) return max(0, 1 + sqrt(-2 * log(chance(seed)) / mean) * cos(6.2831853 * chance(seed + 17)));
    const float none = exp(-mean);
    float left = 1;
    uint n = 0;
    for (; n < MOST_FLASHES; ++n) {
        left *= chance(seed + n * 7);
        if (left <= none) break;
    }
    return n / max(mean, 1e-2);
}
// book-end: flashes

static const float ONE_FLASH = 29;          // square centimetres of water in which one wave lies right for the sun: counted in the sum of many waves

// book-begin: lay-waves
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_lake_after(uint3 id : SV_DispatchThreadID)
{
    const uint2 pixel = id.xy + area.first;
    if (any(id.xy >= area.size) || any(pixel >= f.whole.size.xy)) return;
    const float2 at = (float2(pixel) + 0.5) / float2(f.whole.size.xy);
    const float3 ray = normalize(f.whole.forward.xyz + (at.x * 2 - 1) * f.whole.right.xyz + (at.y * 2 - 1) * f.whole.down.xyz);
    if (ray.y > -1e-3) return;
    Water* w = the_lake.water;
    const uint2 drawn = min(uint2(at * float2(f.drawn.size.xy)), f.drawn.size.xy - 1);
    const float metres = distance_at(drawn, f.drawn);
    if (!(metres > 0) || abs(f.whole.camera.y + (view_ray(drawn, f.drawn) * metres).y - w.level.x) > 0.004 + 2e-4 * metres || normal_at(drawn).y < 0.9) return;
    const float away = (w.level.x - f.whole.camera.y) / ray.y;
    const float2 place = f.whole.camera.xz + ray.xz * away;
    const float3 v = -ray;
    const float fine_angle = 2 * length(f.whole.down.xyz) / f.whole.size.y, drawn_angle = 2 * length(f.drawn.down.xyz) / f.drawn.size.y;
    const WavesSeen fine = waves_seen(w, place, v, away * fine_angle), calm = waves_seen(w, place, v, away * drawn_angle * the_lake.more.y);
    const uint mistake = the_lake.turn.w;
    float3 light = picture[pixel].rgb;
    const float2 u = float2(0.5, 0.5);          // the same facets for both, so that only the waves make a difference
    const Mirrored with = mirrored(w, fine, place, v, u, 0.5, f.environment, f.sun_light.w);
    if (mistake != kNoFineWaves) {
        const Mirrored without = mirrored(w, calm, place, v, u, 0.5, f.environment, f.sun_light.w);
        // Less of it where something close is mirrored that is darker than the sky.
        const float3 bright = float3(0.2126, 0.7152, 0.0722);
        const float less = min(1, dot(light, bright) / max(dot(without.light, bright), 1e-5));
        light = max(light + (with.light - without.light) * less, 0.25 * light);
    }
    if (lit_water.Load(int3(int2(drawn), 0)).a < 0 && f.to_sun.y > 0) {
        float glint = glitter(w, fine, with.seen, v, f.to_sun.xyz);
        if (glint > 1e-5) {
            if (mistake != kGlitterIsEven) {
                const float covered = 1e4 * fine_angle * fine_angle * away * away / max(v.y, 1e-3), lost = fine.lost.x + fine.lost.y;
                glint *= lerp(1, flashes(covered / ONE_FLASH, uint3(pixel, the_lake.turn.z)), lost / (lost + 0.004));
            }
            light += f.sun_light.rgb * glint;
        }
    }
    picture[pixel] = float4(min(light, 60000), picture[pixel].a);
}
// book-end: lay-waves
