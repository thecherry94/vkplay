// What a cloud is made of: where in the air there are droplets, and how many.
// Two pictures of noise with three dimensions (clouds.slang makes them once)
// and a rule for the height, in the manner of Schneider's Nubis (2015 to 2023)
// and of Gran Turismo 7 (2023). Lengths are kilometres.
module cloud_shape;

// Must match CloudField in base/clouds.h.
public struct CloudField {
    public float4 layer;      // height of the lower side, thickness, where the pattern of clouds is cut, light lost per kilometre inside
    public float4 offset;     // xy: how far the wind has carried them; z: how far their shapes have changed; w: share of the sky they cover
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

// Nothing below asks a question before all of its reads are on their way. A thread that waits for each read
// before it asks for the next one takes a thousand times the time of one read, and the whole frame waits for
// the slowest thread. With branches in here clouds cost a third more (book, "Clouds in the picture of the sky").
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

// Light lost per kilometre at `place`, `height` kilometres above the ground. Clouds that belong together
// have one lower side, where the rising air has cooled down enough; above it they
// bulge the higher the more there is of them.
// book-begin: shape
struct Lump {
    float up;          // height within the layer, 0 to 1; undersides are not quite level
    float thick;       // 0 at the outline of the cloud, 1 deep inside
};
// larger: by how much the lump is made larger, for wide steps, which must not miss a thin edge.
Lump lump_at(Texture3D<float4> lumps, SamplerState around, CloudField field, float3 p, float cover, float larger)
{
    const float lump = lumps.SampleLevel(around, p.xzy / LUMPS + float3(0, 0.13 * field.offset.z, 0), 0).r;
    Lump l;
    l.up = (p.z - field.layer.x) / field.layer.y - 0.09 * (lump - 0.5);
    l.thick = remap(lump, edge_at(l.up, cover) - larger, 1);
    return l;
}

// How large a lump has to be for a cloud to be there. Where the cover ends none is large enough, so it is always
// the lumps that end a cloud. (If the cover cut it off its outline would be as smooth as a pebble.)
float edge_at(float up, float cover)
{
    const float top = lerp(0.18, 1.0, cover);
    return 1 - 0.95 * sqrt(cover) * remap(up, 0, 0.07) * (1 - remap(up, 0.45 * top, top));
}

// Round heads in five sizes, from 300 metres to 20. What they leave: 0 where a cloud stays whole, 1 where it is eaten away.
// Above they stick out like those of a cauliflower; below, where a cloud dissolves, wisps are left between them.
float eaten_at(Texture3D<float4> wisps, SamplerState around, CloudField field, float3 p, float up)
{
    const float3 q = p.xzy / WISPS + float3(0, field.offset.z, 0);
    const float large = wisps.SampleLevel(around, q, 0).r, small = wisps.SampleLevel(around, q * 3.7 + 0.31, 0).r;
    const float heads = remap(0.65 * large + 0.35 * small, 0.25, 0.72);
    return lerp(heads, 1 - heads, remap(up, 0.05, 0.20));
}

// Air that rises cools down and loses more and more water: a kilometre above the lower side a cloud is almost five times as dense.
float lost_at(CloudField field, float up) { return field.layer.w * (0.7 + 2.6 * saturate(up * field.layer.y)); }

public float cloud_at(Texture3D<float4> lumps, Texture3D<float4> wisps, SamplerState around, CloudField field, float2 place, float height, float cover)
{
    const float3 p = float3(in_the_noise(field, place), height);
    const Lump l = lump_at(lumps, around, field, p, cover, 0);
    return saturate(2.5 * remap(l.thick, 0.55 * eaten_at(wisps, around, field, p, l.up), 1)) * lost_at(field, l.up);
}
// book-end: shape

// Without heads: a third of the reads.
public float cloud_rough(Texture3D<float4> lumps, SamplerState around, CloudField field, float2 place, float height, float cover, float larger)
{
    const Lump l = lump_at(lumps, around, field, float3(in_the_noise(field, place), height), cover, larger);
    return saturate(1.4 * l.thick) * lost_at(field, l.up);
}

// The mean around a place, for steps of kilometres: a single point of a lump says nothing about them, and
// the outline of a far cloud would be stamped onto a near one.
public float cloud_far(CloudField field, float height, float cover)
{
    const float up = (height - field.layer.x) / field.layer.y;
    return 0.6 * remap(0.62, edge_at(up, cover), 1) * lost_at(field, up);
}
