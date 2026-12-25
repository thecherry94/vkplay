// Clouds under the magnifying glass, on the processor (test_clouds.cpp).
//   cs_walk     the truth about the light at places in clouds: light that wanders by chance through the very same droplets, as often as it likes and never swallowed.
//               Beside it what the picture makes of it with its few reads (cloud_light.slang)
//   cs_columns  the lowest and the highest cloud above each place
//   cs_seen     what an eye finds on the maps of the clouds
import cloud_light;
import cloud_shape;
import sky_seen;

static const float PI = 3.14159265358979;
static const float DARKER = 0.14;             // 1 less the mean cosine: so much light loses its way at each droplet
static const uint REMEMBERS = 12;             // turns after which light has forgotten where it came from. From then on fewer droplets that send it anywhere do the same

// Must match WalkFrame in test_clouds.cpp.
struct WalkFrame {
    CloudField field;
    float4* from;                // cs_walk: directions as seen from the ground; cs_columns: places
    float4* found;
    float4 to_light;             // w: height of the eye, kilometres
    uint4 count;                 // of `from`; walks for each; what chance begins with; mistake: 751
    DayFrame* day;               // cs_seen
};
struct Push { WalkFrame* frame; };
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Texture3D<float4> lumps;
[[vk::binding(1, 0)]] Texture3D<float4> wisps;
[[vk::binding(2, 0)]] SamplerState around;

struct Dice { uint3 state; };
float roll(inout Dice d)         // Jarzynski and Olano 2020, "pcg3d"
{
    uint3 v = (d.state + uint3(1, 0, 0)) * 1664525u + 1013904223u;
    v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
    v ^= v >> 16u;
    v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
    d.state = v;
    return float(v.x >> 8) / 16777216.0;
}

Inside inside_here(CloudField field, float3 p) { return inside_at(lumps, around, field, p.xz, p.y, cloud_cover(lumps, around, field, p.xz)); }
bool in_the_layer(CloudField field, float3 p) { return p.y > field.layer.x - 0.08 && p.y < field.layer.x + field.layer.y; }

// To the next droplet that light meets, by chance and without error, however thick or thin the cloud is on the way (Woodcock 1965).
// false: it leaves the clouds. thin: as if there were fewer droplets by that factor.
bool to_a_droplet(CloudField field, inout float3 p, float3 d, float thin, inout Dice dice)
{
    const float most = 2.7 * field.layer.w * thin;
    float t = 0;
    for (uint i = 0; i < 4096 && t < 30; ++i) {
        const float3 here = p + d * t;
        if (!in_the_layer(field, here)) return false;
        const Inside at = inside_here(field, here);
        if (at.s < -0.02) {
            t += max(min(to_the_next(at), 1), 0.004);
            continue;
        }
        t += -log(max(1 - roll(dice), 1e-7)) / most;
        const float3 next = p + d * t;
        if (!in_the_layer(field, next)) return false;
        if (roll(dice) * most < thin * cloud_at(wisps, around, field, next.xz, next.y, inside_here(field, next), 0)) {
            p = next;
            return true;
        }
    }
    return false;
}

float3 turned(float3 d, float g, inout Dice dice)
{
    const float u = roll(dice), a = 2 * PI * roll(dice), s = (1 - g * g) / (1 - g + 2 * g * u);
    const float c = abs(g) < 0.01 ? 1 - 2 * u : (1 + g * g - s * s) / (2 * g), n = sqrt(max(1 - c * c, 0));
    const float3 side = normalize(cross(d, abs(d.y) > 0.9 ? float3(1, 0, 0) : float3(0, 1, 0))), over = cross(d, side);
    return normalize(c * d + n * (cos(a) * side + sin(a) * over));
}

// book-begin: walk
[shader("compute")]
[numthreads(16, 1, 1)]
void cs_walk(uint3 id : SV_DispatchThreadID)
{
    WalkFrame* f = push.frame;
    if (id.x >= f->count.x) return;
    const CloudField field = f->field;
    const float3 sight = f->from[id.x].xyz, sun = f->to_light.xyz;
    float4* found = f->found + 4 * id.x;
    for (uint i = 0; i < 4; ++i) found[i] = 0;
    // Where the eye meets the cloud: at the first droplet on its way.
    Dice dice = { uint3(id.x, 1234, f->count.z) };
    float3 place = float3(0, f->to_light.w, 0) + sight * ((field.layer.x - 0.07 - f->to_light.w) / sight.y);
    if (!to_a_droplet(field, place, sight, 1, dice)) return;
    float3 sum = 0;              // of the sun's light: turned once, a few times, many times
    float above = 0;
    for (uint n = 0; n < f->count.y; ++n) {
        float3 p = place, d = sight;
        for (uint i = 0; i < 400; ++i) {
            const bool forgotten = i >= REMEMBERS;
            const float thin = forgotten ? DARKER : 1;
            float3 seen = p;
            if (!to_a_droplet(field, seen, sun, thin, dice)) {
                const float light = forgotten ? 1 / (4 * PI) : droplet(dot(d, sun));
                sum += i == 0 ? float3(light, 0, 0) : forgotten ? float3(0, 0, light) : float3(0, light, 0);
            }
            d = turned(d, forgotten ? 0 : roll(dice) < 0.93 ? 0.947 : -0.3, dice);
            if (!to_a_droplet(field, p, d, thin, dice)) {
                above += d.y > 0 ? 1 : 0;
                break;
            }
        }
    }
    found[0] = float4(sum, above) / f->count.y;
    // And now as the picture does it.
    const float cover = cloud_cover(lumps, around, field, place.xz), steep = steepness(sun.y);
    const Inside at = inside_here(field, place);
    const float before = cloud_towards<6, 4>(lumps, wisps, around, field, place.xz, place.y, cover, sun, 0.015), behind = cloud_towards<4, 0>(lumps, wisps, around, field, place.xz, place.y, cover, -sun, 0.08);
    const float2 others = f->count.w == 751 ? float2(1, 0) : others_before(lumps, around, field, place.xz, place.y, sun);
    const float over = max(at.top - at.up, 0) * lost_at(field, 0.5 * (at.top + at.up)), under = max(at.up, 0) * lost_at(field, 0.5 * at.up);
    found[1] = float4(light_through(before, behind, others, dot(sight, sun), steep, field.offset.w), share_from_above(over, under), 1, dot(sight, sun));
    // For the fit (tools/sky/cloud_light.py): how much cloud there really is before it, behind it, above and below.
    found[2] = float4(before, behind, others);
    found[3] = float4(over, under, at.up, at.s);
}
// book-end: walk

// How much cloud there really is, up to a kilometre and beyond: in steps of five metres and more.
float2 really_towards(CloudField field, float3 p, float3 d)
{
    float2 depth = 0;
    float t = 0;
    for (uint i = 0; i < 4000 && t < 40; ++i) {
        const float3 q = p + d * (t + 0.0025);
        if (!in_the_layer(field, q)) break;
        const Inside at = inside_here(field, q);
        if (at.s < 0) {
            t += max(min(to_the_next(at), 1), 0.005);
            continue;
        }
        const float step = 0.005 + 0.01 * t, more = step * cloud_at(wisps, around, field, q.xz, q.y, at, 0);
        depth += t < 0.945 ? float2(more, 0) : float2(0, more);
        t += step;
    }
    return depth;
}
// For the fit alone: at the same places as cs_walk.
[shader("compute")]
[numthreads(16, 1, 1)]
void cs_really(uint3 id : SV_DispatchThreadID)
{
    WalkFrame* f = push.frame;
    if (id.x >= f->count.x) return;
    const CloudField field = f->field;
    const float3 sight = f->from[id.x].xyz, sun = f->to_light.xyz;
    f->found[2 * id.x] = f->found[2 * id.x + 1] = 0;
    Dice dice = { uint3(id.x, 1234, f->count.z) };
    float3 place = float3(0, f->to_light.w, 0) + sight * ((field.layer.x - 0.07 - f->to_light.w) / sight.y);
    if (!to_a_droplet(field, place, sight, 1, dice)) return;
    const float2 behind = really_towards(field, place, -sun), over = really_towards(field, place, float3(0, 1, 0)), under = really_towards(field, place, float3(0, -1, 0));
    f->found[2 * id.x] = float4(really_towards(field, place, sun), behind.x + behind.y, 1);
    f->found[2 * id.x + 1] = float4(over.x + over.y, under.x + under.y, 0, 0);
}

[shader("compute")]
[numthreads(16, 1, 1)]
void cs_columns(uint3 id : SV_DispatchThreadID)
{
    WalkFrame* f = push.frame;
    if (id.x >= f->count.x) return;
    const CloudField field = f->field;
    const float2 place = f->from[id.x].xy;
    const float cover = cloud_cover(lumps, around, field, place);
    float low = 0, high = 0;
    for (uint i = 0; i < 160; ++i) {
        const float height = field.layer.x - 0.1 + 0.015 * float(i);
        const Inside at = inside_at(lumps, around, field, place, height, cover);
        if (at.s < 0 || cloud_at(wisps, around, field, place, height, at, 0) < 0.5 * lost_at(field, at.up)) continue;
        if (low == 0) low = height;
        high = height;
    }
    f->found[id.x] = float4(low, high, 0, 0);
}

[shader("compute")]
[numthreads(16, 1, 1)]
void cs_seen(uint3 id : SV_DispatchThreadID)
{
    WalkFrame* f = push.frame;
    if (id.x < f->count.x) f->found[id.x] = clouds_seen(f->day, f->from[id.x].xyz);
}
