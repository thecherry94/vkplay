// What a cloud is made of: where in the air there are droplets, and how many.
// Two pictures of noise with three dimensions (clouds.slang makes them once)
// and a rule for the height, in the manner of Schneider's Nubis (2015 to 2023)
// and of Gran Turismo 7 (2023). Lengths are kilometres.
module cloud_shape;

// Must match CloudField in base/clouds.h.
public struct CloudField {
    public float4 layer;      // height of the lower side, thickness, where the pattern of clouds is cut, light lost per kilometre inside
    public float4 offset;     // xy: how far the wind has carried them; z: how far their heads have risen; w: share of the sky they cover
};

static const float LUMPS = 7.0, WISPS = 0.9;         // after how many kilometres each noise repeats
static const float FIELDS = 27.0;                    // and the pattern of where there are clouds at all

// Where a place lies in the noise. Turned, and away from its corner: all layers of noise are 0 on the planes of
// their grid, and whoever looks along such a plane sees a stripe that reaches to the horizon.
float2 in_the_noise(CloudField field, float2 place)
{
    const float2 p = place + field.offset.xy;
    return float2(0.8290 * p.x - 0.5592 * p.y, 0.5592 * p.x + 0.8290 * p.y) + float2(11.37, 7.73);
}

public float remap(float x, float low, float high) { return saturate((x - low) / max(high - low, 1e-4)); }

// A thread that waits for each read before it asks for the next one takes a thousand times the time of one read, and the whole
// frame waits for the slowest thread. So of a place there are two questions, one after the other: how it lies in a cloud (lumps), and
// what the heads leave of that (wisps). All reads of each are under way at the same time (book, "Clouds in the picture of the sky").
// The cover is asked for by whoever calls: it hardly changes within some hundred metres.

// How much cloud there is above a place: 0 none, 1 a tower.
public float cloud_cover(Texture3D<float4> lumps, SamplerState around, CloudField field, float2 place)
{
    const float2 p = in_the_noise(field, place);
    const float wide = lumps.SampleLevel(around, float3(p / FIELDS, 0.37), 0).g, close = lumps.SampleLevel(around, float3(p.yx / (0.37 * FIELDS), 0.81), 0).g;
    const float pattern = 0.62 * wide + 0.38 * close;                     // around 0.5, seldom outside 0.25 .. 0.75
    const float amount = field.layer.z, edge = lerp(0.78, 0.12, amount);
    return remap(pattern, edge, edge + lerp(0.22, 0.30, amount));
}

// book-begin: shape
// How a place lies in a cloud, before the heads have eaten from its outline.
public struct Inside {
    public float s;        // 0 at the outline, negative outside. It grows inwards by about SLOPE per kilometre, so it also tells how far away the next cloud is
    public float side;     // the same without the lower side,
    public float below;    // and kilometres above that, which is not quite level
    public float up;       // kilometres above the level that all lower sides have in common
    public float top;      // and how high the cloud reaches here
    float bend;            // moves the heads a little, so that they do not stand in rows
    public float slope;    // by how much `side` really grows here in a kilometre, as far as the noise tells it
};
static const float SLOPE = 1.2;
static const float HEADS = 0.18;       // so much of `s` the heads take on average
static const float STEEP = 1.6;        // how much `s` has to grow in a kilometre for them to reach their full depth

// Air that rises has a level at which it becomes a cloud: hence the flat lower side. Above it stand domes, a kilometre and half a
// kilometre wide, the higher the more cloud there is. Small clouds stay flat, large ones become towers.
public Inside inside_at(Texture3D<float4> lumps, SamplerState around, CloudField field, float2 place, float height, float cover)
{
    const float2 p = in_the_noise(field, place);
    const float z = height - field.layer.x;
    const float4 l = lumps.SampleLevel(around, float3(p.x, 0.8 * (z - field.offset.z), p.y) / LUMPS, 0);
    // Where the cover ends no dome is large enough for a cloud, so it is always the domes that end one. (If the cover cut it off its outline would be as smooth as a pebble.)
    const float dome = 0.65 * l.b + 0.35 * l.a - (1 - 0.95 * sqrt(cover));
    // Where nearly all of the sky is covered, clouds are a layer and not towers: the sun does not reach the ground any more that would drive them up.
    const float high = field.layer.y * lerp(0.33, 1.05, cover) * (1 - 0.45 * field.offset.w * field.offset.w);
    Inside i;
    i.up = z;
    i.top = high * pow(max(dome - HEADS, 0) / 0.8, 0.7);
    const float lost_upwards = 0.8 * pow(max(z, 0) / high, 1.43);
    i.side = dome - lost_upwards;
    i.bend = l.r - 0.5;
    i.below = z - 0.1 * i.bend;
    i.s = min(i.side, 6 * i.below);
    // How steep a dome is follows from how high it is here, since its form is known (`balls` in clouds.slang, and the powers there). Nothing has to be read for it, and
    // one division for each size comes within 0.01 of those powers.
    const float2 balls = clamp(l.ba, 0.05, 1);
    const float upwards = 1.43 * lost_upwards / max(z, 1e-3);
    i.slope = sqrt((1 - balls.x) * (0.560 + 0.580 / balls.x) + (1 - balls.y) * (1.448 / balls.y - 0.235) + upwards * upwards);
    return i;
}

// Heads are so many metres deep, and not so much of `s`: on the flat top of a dome `s` hardly grows, and what eats a fixed share of it
// eats half a kilometre deep there and leaves nothing but crumbs that hang in clear air.
float relief_at(Inside i) { return clamp(i.slope / STEEP, 0.15, 1); }

// Round heads in five sizes, from 230 metres to 15, as in a cauliflower: so much they take from `s`. At the lower side, where a cloud dissolves, there are wisps instead.
float heads_at(Texture3D<float4> wisps, SamplerState around, CloudField field, float2 place, float height, Inside i)
{
    const float2 p = in_the_noise(field, place);
    const float3 q = float3(p.x, height - field.offset.z, p.y) / WISPS + 0.35 * i.bend;
    const float4 large = wisps.SampleLevel(around, q, 0), small = wisps.SampleLevel(around, q * 3.71 + 0.31, 0);
    const float heads = 0.02 + 0.165 * (1 - large.r) + 0.110 * (1 - large.g) + 0.070 * (1 - small.r) + 0.050 * (1 - small.g) + 0.034 * (1 - small.b);
    return HEADS + relief_at(i) * (lerp(0.30 * large.a + 0.12 * small.a - 0.06, heads, smoothstep(0.03, 0.20, i.up)) - HEADS);
}

// Air that rises cools down and loses more and more water: a kilometre above the lower side a cloud is almost four times as dense.
public float lost_at(CloudField field, float up) { return field.layer.w * (0.7 + 2.0 * saturate(up)); }

// How full of cloud a step of `wide` kilometres is, when `s` in its middle is known and grows by `slope` per kilometre. The outline itself is `soft`.
// A long step stands for much air: if it were either cloud or none, the outline of each cloud would be stamped onto its own shade, in level terraces.
float filled(float s, float slope, float soft, float wide)
{
    const float more = max(0.5 * slope * wide - soft, 0);
    return (s + 0.5 * more) / (soft + more);
}

// Light lost per kilometre. wide: of the step for which this place has to stand; 0: of the place itself.
public float cloud_at(Texture3D<float4> wisps, SamplerState around, CloudField field, float2 place, float height, Inside i, float wide)
{
    const float soft = lerp(0.12, 0.035 * relief_at(i), smoothstep(0.03, 0.20, i.up)), heads = heads_at(wisps, around, field, place, height, i);
    return saturate(min(filled(i.side - heads, SLOPE, soft, wide), filled(6 * i.below - heads, 6, soft, wide))) * lost_at(field, i.up);
}

// The same without asking for the heads, whose mean is known: a third of the reads.
public float cloud_rough(CloudField field, Inside i, float wide)
{
    return saturate(min(filled(i.side - 0.13, SLOPE, 0.16, wide), filled(6 * i.below - 0.04, 6, 0.12, wide))) * lost_at(field, i.up);
}
// book-end: shape

// How far one can go from here without meeting a cloud, at least: `side` hardly ever grows twice as fast as SLOPE, and nothing is nearer than the lower side.
public float to_the_next(Inside i) { return max(-0.45 * i.side, -0.9 * i.below); }
