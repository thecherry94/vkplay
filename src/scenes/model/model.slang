// Draws a loaded scene into the G-buffer; lighting.slang lights it. One
// texture table is bound; everything else is read through buffer addresses.
import gbuffer;
import model_frame;
import scene_data;
import visible_surface;
import way_within;

// Must match Push in raster.cpp.
struct Push {
    FrameData* frame;
    uint* vertices;           // of the whole model
    StoredInstance* instance;
    StoredMaterial* material;
    StoredMovement* movement; // for vs_moving and vs_bent only
    float* own_way;           // for vs_bent: how far each vertex has come within its object, three numbers
    uint number, unused;      // of the instance
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Sampler2D textures[];
[[vk::constant_id(0)]] const uint kinds_of_place = 0;       // 1: there are things that look used, 2: there is a lake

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

// book-begin: drawn-surface
// `came`: how far the point has come by itself since the last frame.
GBufferTargets surface_of(VsOut i, bool front, bool masked, bool moves = false, float3 came = 0)
{
    const Material m = load_material(push.material);
    Texels t = {};
    t.base = sample(m.textures.x, i.uv);
    if (masked && m.base_color.a * t.base.a < m.params.w) discard;
    t.metal_rough = sample(m.textures.y, i.uv);
    if (m.textures.z != 0) t.normal = sample(m.textures.z, i.uv);
    t.occlusion = sample(m.textures.w, i.uv);
    t.emissive = sample(m.more.x, i.uv);
    const Seen p = {i.from_camera, i.normal, i.tangent, i.bitangent, i.uv, triangle_normal(i.from_camera), front,
                    ddx(i.uv), ddy(i.uv), ddx(i.from_camera), ddy(i.from_camera), spread_within(push.frame, i.normal, ddx(i.normal), ddy(i.normal))};
    if (push.frame.rain.wet > 0) t.smooth_around = textures[m.textures.y].SampleLevel(i.uv, level_around(p, m)).g;
    return visible_surface(push.frame, push.instance, push.number, m, p, t, moves, came, true, (kinds_of_place & 1) != 0, (kinds_of_place & 2) != 0);
}
// book-end: drawn-surface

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

// Bent by a skin or the wind: skin.slang or bend.slang has left there how far each
// vertex has come. The object may have moved as well (way_of in ways.slang).
[shader("vertex")]
MovingVsOut vs_bent(uint id : SV_VertexID)
{
    MovingVsOut o;
    o.o = vs_main(id);
    float* way = push.own_way + 3 * id;
    o.came = way_come(push.movement, load_position(push.vertices, push.instance.first_vertex + id)) +
             way_within(push.movement[0], load_instance(push.instance), float3(way[0], way[1], way[2]));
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
