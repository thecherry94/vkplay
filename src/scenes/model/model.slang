// Draws a loaded scene into the G-buffer; lighting.slang lights it. One
// texture table is bound; everything else is read through buffer addresses.
import gbuffer;
import model_frame;
import motion;
import pbr;
import rain_rings;
import scene_data;
import wet;

// Must match Push in model_scene.cpp.
struct Push {
    FrameData* frame;
    uint* vertices;           // of the whole model
    StoredInstance* instance;
    StoredMaterial* material;
    StoredMovement* movement; // for vs_moving and vs_bent only
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Sampler2D textures[];

struct VsOut {
    float4 position : SV_Position;
    float3 from_camera : POSITION0;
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
    const Instance instance = load_instance(push.instance);
    const Vertex v = load_vertex(push.vertices, instance, id);

    VsOut o;
    const float3 world = to_world(push.instance, v.position_u.xyz);
    o.position = to_clip(push.frame.view_proj, world);
    o.from_camera = world - push.frame.view.camera.xyz;
    const TangentFrame f = tangent_frame(instance, v);
    o.normal = f.normal;
    o.tangent = f.tangent;
    o.bitangent = f.bitangent;
    o.uv = float2(v.position_u.w, v.normal_v.w);
    return o;
}
// book-end: vertex-pulling

// The bias is for pictures that will be enlarged. Without one, exactly the
// plain read.
float4 sample(uint number, float2 uv)
{
    const float bias = push.frame.jitter.z;
    return bias == 0 ? textures[number].Sample(uv) : textures[number].SampleBias(uv, bias);
}

// book-begin: surface
// `came`: how far the point has come by itself since the last frame.
GBufferTargets surface_of(VsOut i, bool front, bool masked, bool moves = false, float3 came = 0)
{
    const Material m = load_material(push.material);
    const float4 base = m.base_color * sample(m.textures.x, i.uv);
    if (masked && base.a < m.params.w) discard;

    const float4 metal_rough = sample(m.textures.y, i.uv);
    float3 n = normalize(i.normal);
    if (m.textures.z != 0) {
        float3 t = normal_from_map(sample(m.textures.z, i.uv).xy);
        t.xy *= m.params.y;
        n = normalize(normalize(i.tangent) * t.x + normalize(i.bitangent) * t.y + n * t.z);
    }
    if (!front) n = -n;   // the back of a sheet that has two sides
    const float3 plane = triangle_normal(i.from_camera);
    n = seen_normal(n, -normalize(i.from_camera), plane);

    Surface s;
    s.base_color = base.rgb;
    s.metallic = saturate(m.emissive_metallic.a * metal_rough.b);
    s.roughness = saturate(m.params.x * metal_rough.g);
    s.n = n;
    if (push.frame.rain.wet > 0) {
        const float3 facing = front ? normalize(i.normal) : -normalize(i.normal), world = i.from_camera + push.frame.view.camera.xyz;
        const float2 u1 = ddx(i.uv), u2 = ddy(i.uv);
        const float covered = length(cross(ddx(i.from_camera), ddy(i.from_camera)));       // of the surface, by this pixel
        const float density = 0.5 * log2(max(abs(u1.x * u2.y - u1.y * u2.x), 1e-20) / max(covered, 1e-20));
        Home home = home_in_world(world);
        if (moves) {
            const Instance instance = load_instance(push.instance);
            home = (instance.geometry.w & kBends) != 0 ? home_in_texture(i.uv, density, i.tangent, i.bitangent, facing) : home_in_object(instance, world);
        }
        WetPlace p;
        p.position = world;
        p.facing = facing;
        p.home = home;
        p.porosity = m.porosity;
        p.grain = m.grain;
        p.smooth_around = m.params.x * textures[m.textures.y].SampleLevel(i.uv, cone_level(density - 2, m.more.y, 1)).g;
        p.footprint = sqrt(covered);
        wetted(s, push.frame.rain, p);
        s.n = seen_normal(s.n, -normalize(i.from_camera), plane);
    }
    if (push.frame.rain.amount > 0) {
        const ViewRays view = push.frame.view;
        const float footprint = level_footprint(i.from_camera, 2 * length(view.down.xyz) / float(view.size.y));
        s.n = seen_normal(ringed(push.frame.rain, s.n, s.roughness, i.from_camera + view.camera.xyz, footprint), -normalize(i.from_camera), plane);
    }
    const float occlusion = 1 + m.params.z * (sample(m.textures.w, i.uv).r - 1);
    const float3 emissive = m.emissive_metallic.rgb * sample(m.more.x, i.uv).rgb;

    const MotionCamera camera = push.frame.motion;
    const float2 motion = motion_vector(i.from_camera, where_it_was(i.from_camera, camera, came), camera);
    return gbuffer_pack(s, plane, occlusion, emissive, motion);
}
// book-end: surface

[shader("fragment")]
GBufferTargets fs_main(VsOut i, bool front : SV_IsFrontFace)
{
    return surface_of(i, front, false);
}

// Separate, because a shader that may discard keeps the GPU from writing
// depth early, which weakens the skipping of hidden pixels.
[shader("fragment")]
GBufferTargets fs_masked(VsOut i, bool front : SV_IsFrontFace)
{
    return surface_of(i, front, true);
}

// book-begin: moving
// The same for objects that can move. A point inside a triangle has come as
// far as the mean of the corners, weighted as always, so the way can be worked
// out per vertex and blended like everything else.
struct MovingVsOut {
    VsOut o;
    float3 came : POSITION1;
};
struct MovingTargets {
    GBufferTargets o;
    float4 moved : SV_Target6;
};

static const uint kBreakWrongWay = 108;     // motion vectors as if it came from where it is going

[shader("vertex")]
MovingVsOut vs_moving(uint id : SV_VertexID)
{
    MovingVsOut o;
    o.o = vs_main(id);
    o.came = way_come(push.movement, load_position(push.vertices, push.instance.first_vertex + id));
    return o;
}

// Bent by a skin: `movement` then leads to the way of each vertex, three
// numbers, which skin.slang has left there.
[shader("vertex")]
MovingVsOut vs_bent(uint id : SV_VertexID)
{
    MovingVsOut o;
    o.o = vs_main(id);
    float* way = (float*)push.movement + 3 * id;
    o.came = float3(way[0], way[1], way[2]);
    return o;
}

MovingTargets moving_surface(MovingVsOut i, bool front, bool masked)
{
    MovingTargets o;
    o.o = surface_of(i.o, front, masked, true, push.frame.options.z == kBreakWrongWay ? -i.came : i.came);
    o.moved = float4(i.came, 1);
    return o;
}

[shader("fragment")]
MovingTargets fs_moving(MovingVsOut i, bool front : SV_IsFrontFace)
{
    return moving_surface(i, front, false);
}

[shader("fragment")]
MovingTargets fs_moving_masked(MovingVsOut i, bool front : SV_IsFrontFace)
{
    return moving_surface(i, front, true);
}
// book-end: moving
