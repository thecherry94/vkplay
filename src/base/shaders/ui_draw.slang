// Dear ImGui's triangles, drawn into two images at once: into the picture as its own shaders do it, and what shines of them into
// a layer of its own, from which the glow is made (ui_light.slang). Vertices and bindings are those of ImGui's Vulkan backend.

// What this pipeline can do, one bit each: nothing shines (the picture out of focus behind a screen: it is no lamp);
// a deliberate mistake: everything shines, however dark.
[[vk::constant_id(0)]] const uint kHow = 0;
static const uint kDull = 1, kAllShines = 2;

struct Place {
    float2 scale, translate;
};
[[vk::push_constant]] ConstantBuffer<Place> place;
[[vk::binding(0, 0)]] Texture2D<float4> picture;
[[vk::binding(0, 1)]] SamplerState between;

struct Corner {
    [[vk::location(0)]] float2 position : POSITION;
    [[vk::location(1)]] float2 uv : TEXCOORD0;
    [[vk::location(2)]] float4 color : COLOR0;
};
struct Inside {
    float4 position : SV_Position;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
};
struct Drawn {
    float4 seen : SV_Target0;
    float4 shines : SV_Target1;
};

[shader("vertex")]
Inside vs_ui(Corner corner)
{
    return {float4(corner.position * place.scale + place.translate, 0, 1), corner.color, corner.uv};
}

// book-begin: shines
// How much light a colour gives off. It is asked before blending, when a letter's colour is still that of the letter and only its
// alpha says how much of the pixel it covers. So a thin line that lies between two pixels shines as much as one that fills one.
float3 light_of(float3 color, float opaque)
{
    const float brightest = max(color.r, max(color.g, color.b));
    if ((kHow & kAllShines) != 0) return color;
    // Dark panels give none; nor does the ground of a row, ten percent of a bright blue.
    return color * smoothstep(0.35, 0.75, brightest) * smoothstep(0.2, 0.6, opaque);
}

[shader("fragment")]
Drawn fs_ui(Inside at)
{
    const float4 color = at.color * picture.Sample(between, at.uv);
    // With the same alpha as in the picture: a dark panel over a bright line hides its light as well.
    return {color, float4((kHow & kDull) != 0 ? float3(0) : light_of(color.rgb, at.color.a), color.a)};
}
// book-end: shines
