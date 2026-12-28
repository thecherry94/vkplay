// Writes the sky's motion into the G-buffer (sky_motion_draw in motion.h).
import gbuffer;
import motion;
import pbr;

struct Push {
    ViewRays* view;
    MotionCamera* motion;
};
[[vk::push_constant]] ConstantBuffer<Push> push;

// Bodies in the sky of space move otherwise, but there view rays fill the G-buffer (traced.slang).
// Infinitely far away: depth 0 passes the test only where nothing was drawn.
[shader("vertex")]
float4 vs_main(uint id : SV_VertexID) : SV_Position
{
    return float4(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0, 0.0, 1.0);
}

[shader("fragment")]
GBufferTargets fs_main(float4 position : SV_Position)
{
    const float3 ray = view_ray(uint2(position.xy), *push.view);
    Surface nothing = {};
    nothing.n = float3(0, 1, 0);
    return gbuffer_pack(nothing, float3(0, 1, 0), 0, 0, motion_vector(ray, ray, *push.motion));
}
