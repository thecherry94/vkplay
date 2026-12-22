// Draws one triangle with its motion into a G-buffer, as the model scene
// does, and copies the motion image to a buffer. For test_motion.cpp.
import gbuffer;
import motion;
import pbr;

struct Scene {
    float4x4 view_proj;
    ViewRays view;
    MotionCamera motion;
    float4 corners[3];
};
struct Push {
    Scene* scene;
    float4* results;        // per pixel: motion, depth
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Texture2D<float2> motion_image;
[[vk::binding(1, 0)]] Texture2D<float> depth;

struct VsOut {
    float4 position : SV_Position;
    float3 from_camera : POSITION0;
};

[shader("vertex")]
VsOut vs_main(uint id : SV_VertexID)
{
    const float3 world = push.scene.corners[id].xyz;
    VsOut o;
    o.position = mul(push.scene.view_proj, float4(world, 1));
    o.from_camera = world - push.scene.view.camera.xyz;
    return o;
}

[shader("fragment")]
GBufferTargets fs_main(VsOut i)
{
    Surface s = {};
    s.n = float3(0, 1, 0);
    const MotionCamera camera = push.scene.motion;
    return gbuffer_pack(s, triangle_normal(i.from_camera), 1, 0,
                        motion_vector(i.from_camera, where_it_was(i.from_camera, camera), camera));
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_read(uint3 id : SV_DispatchThreadID)
{
    const uint2 size = push.scene.motion.size.xy;
    if (any(id.xy >= size)) return;
    const int3 at = int3(int2(id.xy), 0);
    push.results[id.y * size.x + id.x] = float4(motion_image.Load(at), depth.Load(at), 1);
}
