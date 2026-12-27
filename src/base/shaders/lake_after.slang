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
[[vk::binding(47, 1)]] Texture2D<float4> calm_waves;        // what the network was shown: lake_paths.slang
struct AfterPush { uint2 first, size; };
[[vk::push_constant]] ConstantBuffer<AfterPush> area;

// Deliberate mistakes (--set break=N).
static const uint kNoFineWaves = 1001, kGlitterIsEven = 1002, kNoGlitter = 1005;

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

// Of the four pixels around this place in the small picture those that are water.
bool calm_at(float2 at, out WavesSeen calm)
{
    // That picture was seen shifted by a part of a pixel.
    const float3 off = f.drawn.forward.xyz - f.whole.forward.xyz, right = f.whole.right.xyz, below = f.whole.down.xyz;
    const float2 shift = float2(dot(off, right) / dot(right, right), dot(off, below) / dot(below, below));
    const float2 p = (at - 0.5 * shift) * float2(f.drawn.size.xy) - 0.5, low = floor(p), part = p - low;
    float4 sum = 0;
    float all_of = 0;
    for (uint i = 0; i < 4; ++i) {
        const float2 k = float2(i & 1, i >> 1), weight = lerp(1 - part, part, k);
        const float4 one = calm_waves.Load(int3(clamp(int2(low + k), int2(0), int2(f.drawn.size.xy) - 1), 0));
        const float counts = one.z > 0 ? weight.x * weight.y + 1e-4 : 0;
        sum += counts * one;
        all_of += counts;
    }
    if (!(all_of > 0)) {
        calm = {};
        return false;
    }
    calm.mean = sum.xy / all_of;
    calm.lost = sum.zw / all_of;
    return true;
}
float2 on_picture(float2 pixel) { return pixel / float2(f.whole.size.xy); }
float3 ray_through(float2 at) { return normalize(f.whole.forward.xyz + (at.x * 2 - 1) * f.whole.right.xyz + (at.y * 2 - 1) * f.whole.down.xyz); }
// Whether this pixel shows the water, and not a stone or a boat before it.
bool shows_water(float2 at, Water* w, out uint2 drawn)
{
    drawn = min(uint2(at * float2(f.drawn.size.xy)), f.drawn.size.xy - 1);
    const float metres = distance_at(drawn, f.drawn);
    return metres > 0 && abs(f.whole.camera.y + (view_ray(drawn, f.drawn) * metres).y - w.level.x) <= 0.004 + 2e-4 * metres && normal_at(drawn).y >= 0.9;
}

// book-begin: lay-waves
// The waves are read as if a pixel were smaller than it is. With its real size they were a quarter to a half as strong from row to row as those of the path tracer, 10 to 45 metres away; so it is a half to nine
// tenths. (The waves of the truth without its grain: what two truths of one moment, made with other random numbers, have in common.)
static const float SHARPER = 0.55;
// Two pixels side by side share one look at the waves. From the shore a wave is a slat, one pixel high and three to nine wide: every row counts, but not every column.
[shader("compute")]
[numthreads(4, 8, 1)]
void cs_lake_after(uint3 id : SV_DispatchThreadID)
{
    const uint2 first = area.first + uint2(2 * id.x, id.y);
    if (any(uint2(2 * id.x, id.y) >= area.size) || any(first >= f.whole.size.xy)) return;
    Water* w = the_lake.water;
    const float2 at = on_picture(float2(first) + float2(1, 0.5));
    const float3 ray = ray_through(at), v = -ray;
    if (ray.y > -1e-3) return;
    uint2 drawn[2];
    const bool2 water = bool2(shows_water(on_picture(float2(first) + 0.5), w, drawn[0]), first.x + 1 < f.whole.size.x && shows_water(on_picture(float2(first) + float2(1.5, 0.5)), w, drawn[1]));
    if (!any(water)) return;

    const uint mistake = the_lake.turn.w;
    const float away = (w.level.x - f.whole.camera.y) / ray.y, fine_angle = 2 * length(f.whole.down.xyz) / f.whole.size.y;
    const WavesSeen fine = waves_seen(w, f.whole.camera.xz + ray.xz * away, v, away * fine_angle * SHARPER);
    const Glance all = glance(w, fine, v);
    const float3 with = light_at_a_glance(all);
    float3 without = with;
    WavesSeen calm;
    if (mistake != kNoFineWaves && calm_at(at, calm)) without = light_at_a_glance(glance(w, calm, v));
    float glint = 0;
    if (f.to_sun.y > 0 && mistake != kNoGlitter) glint = glitter(w, fine, all.seen, v, f.to_sun.xyz);
    const float covered = 1e4 * fine_angle * fine_angle * away * away / max(v.y, 1e-3), lost = fine.lost.x + fine.lost.y;

    for (uint i = 0; i < 2; ++i) {
        if (!water[i]) continue;
        const uint2 pixel = first + uint2(i, 0);
        const float4 was = picture[pixel];
        // Less of it where something close is mirrored that is darker than the sky.
        const float3 bright = float3(0.2126, 0.7152, 0.0722);
        const float less = min(1, dot(was.rgb, bright) / max(dot(without, bright), 1e-5));
        float3 light = max(was.rgb + (with - without) * less, 0.25 * was.rgb);
        if (glint > 1e-5 && lit_water.Load(int3(int2(drawn[i]), 0)).a < 0) {
            light += f.sun_light.rgb * glint * (mistake == kGlitterIsEven ? 1 : lerp(1, flashes(covered / ONE_FLASH, uint3(pixel, the_lake.turn.z)), lost / (lost + 0.004)));
        }
        picture[pixel] = float4(min(light, 60000), was.a);
    }
}
// book-end: lay-waves
