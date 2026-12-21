// Step 1: textured meshes with one directional light.

// The same for every object in a frame. Must match FrameData in
// shapes_scene.cpp. Only float4-sized members, so C++ and shader agree on
// the layout without thinking about padding.
struct FrameData {
    float4x4 view_proj;       // world -> clip
    float4 sun_direction;     // xyz: unit vector pointing towards the sun
    float4 light;             // x: ambient, y: sun strength, z: 1 = show normals instead
};
[[vk::binding(0, 0)]] ConstantBuffer<FrameData> frame;
[[vk::binding(1, 0)]] Sampler2D albedo;

// Different for every object: sent as push constants.
struct ObjectData {
    float4x4 model;           // object -> world
};
[[vk::push_constant]] ConstantBuffer<ObjectData> object;

struct VsIn {
    [[vk::location(0)]] float3 position : POSITION;
    [[vk::location(1)]] float3 normal : NORMAL;
    [[vk::location(2)]] float2 uv : TEXCOORD0;
};

struct VsOut {
    float4 position : SV_Position;
    float3 normal : NORMAL;   // world space
    float2 uv : TEXCOORD0;
};

[shader("vertex")]
VsOut vs_main(VsIn v)
{
    VsOut o;
    const float4 world = mul(object.model, float4(v.position, 1.0));
    o.position = mul(frame.view_proj, world);
    // Fine as long as objects are only moved, turned and scaled evenly.
    o.normal = mul((float3x3)object.model, v.normal);
    o.uv = v.uv;
    return o;
}

[shader("fragment")]
float4 fs_main(VsOut input) : SV_Target
{
    // Interpolating unit normals across a triangle shortens them.
    const float3 n = normalize(input.normal);
    if (frame.light.z > 0.5) return float4(n * 0.5 + 0.5, 1.0);

    // Sampling an sRGB texture yields linear colour; the sRGB target encodes
    // the result again. All arithmetic in between is in linear light.
    const float3 surface = albedo.Sample(input.uv).rgb;

    // Lambert: a surface facing the sun receives full light, one edge-on
    // receives none. The constant stands in for light from everywhere else.
    const float diffuse = max(dot(n, frame.sun_direction.xyz), 0.0);
    return float4(surface * (frame.light.x + frame.light.y * diffuse), 1.0);
}
