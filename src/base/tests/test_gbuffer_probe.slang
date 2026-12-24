// Fills a G-buffer with known values and reads it back, for test_gbuffer.cpp.
import gbuffer;
import pbr;

struct Params {
    float4x4 view_proj;
    ViewRays view;
};
struct Texel {
    float4 normal_roughness;
    float4 geometric_occlusion;
    float4 base_metal;
    float4 emission;
};
struct Result {
    Texel texel;
    float4 position;        // w: 1 if there is a surface
};
struct Push {
    Params* params;
    float4* corners;        // of the triangle
    Texel* texels;          // one per pixel, for fill
    Result* results;        // one per pixel
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;

// Every pixel takes its values from a list.
[shader("vertex")]
float4 vs_fill(uint id : SV_VertexID) : SV_Position
{
    return float4(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0, 0.5, 1.0);
}

[shader("fragment")]
GBufferTargets fs_fill(float4 position : SV_Position)
{
    const uint2 pixel = uint2(position.xy);
    const Texel t = push.texels[pixel.y * push.params.view.size.x + pixel.x];
    Surface s;
    s.base_color = t.base_metal.rgb;
    s.metallic = t.base_metal.a;
    s.roughness = t.normal_roughness.w;
    s.n = t.normal_roughness.xyz;
    s.finish = kSkin;
    return gbuffer_pack(s, t.geometric_occlusion.xyz, t.geometric_occlusion.w, t.emission.rgb, 0);
}

// One triangle in the world, drawn as a scene would draw it.
struct VsOut {
    float4 position : SV_Position;
    float3 from_camera : POSITION0;
};

[shader("vertex")]
VsOut vs_triangle(uint id : SV_VertexID)
{
    const float3 world = push.corners[id].xyz;
    VsOut o;
    o.position = mul(push.params.view_proj, float4(world, 1));
    o.from_camera = world - push.params.view.camera.xyz;
    return o;
}

[shader("fragment")]
GBufferTargets fs_triangle(VsOut i)
{
    Surface s;
    s.base_color = 1;
    s.metallic = 0;
    s.roughness = 1;
    s.n = float3(0, 1, 0);
    s.finish = kSkin;
    return gbuffer_pack(s, triangle_normal(i.from_camera), 1, 0, 0);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_read(uint3 id : SV_DispatchThreadID)
{
    const ViewRays view = push.params.view;
    if (any(id.xy >= view.size.xy)) return;
    const GSurface g = load_surface(id.xy, view);
    Result r;
    r.texel.normal_roughness = float4(g.surface.n, g.surface.roughness);
    r.texel.geometric_occlusion = float4(g.geometric_normal, g.occlusion);
    r.texel.base_metal = float4(g.surface.base_color, g.surface.metallic);
    r.texel.emission = hdr[id.xy];
    r.position = float4(g.position, g.exists ? 1 : 0);
    push.results[id.y * view.size.x + id.x] = r;
}
