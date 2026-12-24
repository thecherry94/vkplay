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
// the slowest thread. With branches in here clouds cost a third more (docs/book/08-sky/03).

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
// have one flat lower side, where the rising air has cooled down enough; above it they
// bulge the higher the more there is of them.
// rough: without wisps, and `larger` by so much: for looking far, and for wide steps, which must not miss a thin edge.
// book-begin: shape
float lump_at(Texture3D<float4> lumps, SamplerState around, CloudField field, float3 p) { return lumps.SampleLevel(around, p.xzy / LUMPS + float3(0, 0.13 * field.offset.z, 0), 0).r; }

float cloud_edge(CloudField field, float up, float cover)
{
    const float top = lerp(0.18, 1.0, cover), body = remap(up, 0, 0.07) * (1 - remap(up, 0.45 * top, top)) * (cover > 0 ? 1 : 0);
    return 1 - body * lerp(0.55, 0.95, cover);
}

public float cloud_rough(Texture3D<float4> lumps, SamplerState around, CloudField field, float2 place, float height, float larger)
{
    return cloud_rough_under(lumps, around, field, place, height, larger, cloud_cover(lumps, around, field, place));
}

// The same where the cover is known: it hardly changes within some hundred metres, and is two of three reads.
public float cloud_rough_under(Texture3D<float4> lumps, SamplerState around, CloudField field, float2 place, float height, float larger, float cover)
{
    const float lump = lump_at(lumps, around, field, float3(in_the_noise(field, place), height));
    const float up = (height - field.layer.x) / field.layer.y, edge = cloud_edge(field, up, cover);
    return edge < 1 ? remap(lump, edge - larger, 1) * field.layer.w : 0;
}

public float cloud_at(Texture3D<float4> lumps, Texture3D<float4> wisps, SamplerState around, CloudField field, float2 place, float height)
{
    const float3 p = float3(in_the_noise(field, place), height);
    const float cover = cloud_cover(lumps, around, field, place), lump = lump_at(lumps, around, field, p);
    const float wisp = wisps.SampleLevel(around, p.xzy / WISPS + float3(0, field.offset.z, 0), 0).r;
    const float up = (height - field.layer.x) / field.layer.y, thick = remap(lump, cloud_edge(field, up, cover), 1);
    // Eaten away at the edges: in wisps below, in round billows above.
    const float eaten = lerp(1 - wisp, wisp, remap(up, 0.05, 0.25));
    return saturate(1.6 * remap(thick, 0.7 * eaten * (1 - 0.6 * thick), 1)) * field.layer.w;
}
// book-end: shape
