// Step 2: draws a loaded scene. One texture table is bound; everything else
// is read through buffer addresses.
import pbr;
import scene_data;
import sky;

// Must match FrameData in model_scene.cpp.
struct FrameData {
    float4x4 view_proj;
    float4 camera;            // xyz: position
    float4 to_sun;            // xyz: unit vector
    float4 sun_light;         // rgb: light arriving from the sun
    float4 ray_right;         // the view ray through image position (x, y),
    float4 ray_down;          //   each from -1 to 1, is
    float4 ray_forward;       //   forward + x * right + y * down
    uint4 options;            // x: debug view
};

// Must match Push in model_scene.cpp.
struct Push {
    FrameData* frame;
    Vertex* vertices;         // of this primitive
    Instance* instance;
    Material* material;
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Sampler2D textures[];

struct VsOut {
    float4 position : SV_Position;
    float3 world : POSITION0;
    float3 normal : NORMAL0;
    float3 tangent : TANGENT0;
    float3 bitangent : BINORMAL0;
    float2 uv : TEXCOORD0;
};

// book-begin: vertex-pulling
// No vertex buffer is bound: the shader fetches its vertex itself.
[shader("vertex")]
VsOut vs_main(uint id : SV_VertexID)
{
    const Vertex v = push.vertices[id];
    const Instance instance = *push.instance;
    const float3x3 linear = (float3x3)instance.world;

    VsOut o;
    const float4 world = mul(instance.world, float4(v.position_u.xyz, 1));
    o.position = mul(push.frame.view_proj, world);
    o.world = world.xyz;
    o.normal = mul((float3x3)instance.normal, v.normal_v.xyz);
    // Built before the transform, so that a mirrored object mirrors it too.
    o.tangent = mul(linear, v.tangent.xyz);
    o.bitangent = mul(linear, cross(v.normal_v.xyz, v.tangent.xyz) * v.tangent.w);
    o.uv = float2(v.position_u.w, v.normal_v.w);
    return o;
}
// book-end: vertex-pulling

float4 sample(uint number, float2 uv)
{
    return textures[number].Sample(uv);
}

// Reflection of the surroundings by a surface: an established fit
// (Karis 2014) of what the specular part of the BRDF returns in uniform
// light, as f0 * x + y.
float2 environment_fit(float roughness, float nv)
{
    const float4 r = roughness * float4(-1, -0.0275, -0.572, 0.022) + float4(1, 0.0425, 1.04, -0.04);
    const float a = min(r.x * r.x, exp2(-9.28 * nv)) * r.x + r.y;
    return float2(-1.04, 1.04) * a + r.zw;
}

float4 shade(VsOut i, bool front, bool masked)
{
    const Material m = *push.material;
    const float4 base = m.base_color * sample(m.textures.x, i.uv);
    if (masked && base.a < m.params.w) discard;

    const float4 metal_rough = sample(m.textures.y, i.uv);
    float3 n = normalize(i.normal);
    if (m.textures.z != 0) {
        float3 t = sample(m.textures.z, i.uv).xyz * 2 - 1;
        t.xy *= m.params.y;
        n = normalize(normalize(i.tangent) * t.x + normalize(i.bitangent) * t.y + n * t.z);
    }
    if (!front) n = -n;   // the back of a sheet that has two sides

    Surface s;
    s.base_color = base.rgb;
    s.metallic = saturate(m.emissive_metallic.a * metal_rough.b);
    s.roughness = saturate(m.params.x * metal_rough.g);
    s.n = n;
    const float occlusion = 1 + m.params.z * (sample(m.textures.w, i.uv).r - 1);
    const float3 emissive = m.emissive_metallic.rgb * sample(m.more.x, i.uv).rgb;

    switch (push.frame.options.x) {
        case 1: return float4(s.base_color, 1);
        case 2: return float4(n * 0.5 + 0.5, 1);
        case 3: return float4(s.roughness.xxx, 1);
        case 4: return float4(s.metallic.xxx, 1);
        case 5: return float4(occlusion.xxx, 1);
        default: break;
    }

    const float3 v = normalize(push.frame.camera.xyz - i.world);
    // book-begin: lighting
    // The sun: one direction, so the BRDF is evaluated once.
    const float3 l = push.frame.to_sun.xyz;
    float3 light = brdf(s, v, l) * push.frame.sun_light.rgb * saturate(dot(n, l));

    // The surroundings: light from everywhere, approximated in two parts.
    const float nv = max(dot(n, v), 1e-3);
    const float2 fit = environment_fit(s.roughness, nv);
    const float3 f0 = surface_f0(s);
    const float3 mirrored = reflect(-v, n);
    light += occlusion * (f0 * fit.x + fit.y) * sky_light(mirrored, s.roughness);
    light += occlusion * s.base_color * (1 - s.metallic) * (1 - (0.04 * fit.x + fit.y)) * sky_light(n, 1);
    // book-end: lighting
    return float4(light + emissive, 1);
}

[shader("fragment")]
float4 fs_main(VsOut i, bool front : SV_IsFrontFace) : SV_Target
{
    return shade(i, front, false);
}

// Separate, because a shader that may discard keeps the GPU from writing
// depth early, which weakens the skipping of hidden pixels.
[shader("fragment")]
float4 fs_masked(VsOut i, bool front : SV_IsFrontFace) : SV_Target
{
    return shade(i, front, true);
}

struct SkyOut {
    float4 position : SV_Position;
    float2 at : TEXCOORD0;
};

// One triangle over the whole image at infinite distance (depth 0): it only
// shows where nothing was drawn.
[shader("vertex")]
SkyOut vs_sky(uint id : SV_VertexID)
{
    SkyOut o;
    o.at = float2(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0);
    o.position = float4(o.at, 0, 1);
    return o;
}

[shader("fragment")]
float4 fs_sky(SkyOut i) : SV_Target
{
    const FrameData f = *push.frame;
    const float3 d = normalize(f.ray_forward.xyz + i.at.x * f.ray_right.xyz + i.at.y * f.ray_down.xyz);
    return float4(sky_light(d, 0), 1);
}
