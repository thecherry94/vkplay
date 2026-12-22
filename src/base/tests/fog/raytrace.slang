// A stand-in for shaders/raytrace.slang, to test the fog without a GPU: the
// world is one box, which blocks all light. What shadow it throws into the
// fog can be calculated.
module raytrace;

import scene_data;

struct CpuWorld {
    float4 lo, hi;
};
[[vk::binding(9, 9)]] ConstantBuffer<CpuWorld> cpu_world;

public bool ray_blocked_checked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                                float t_min, float t_max, out bool gave_up)
{
    gave_up = false;
    const float3 a = (cpu_world.lo.xyz - origin) / direction, b = (cpu_world.hi.xyz - origin) / direction;
    const float3 enter = min(a, b), leave = max(a, b);
    return max(max(enter.x, enter.y), max(enter.z, t_min)) < min(min(leave.x, leave.y), min(leave.z, t_max));
}
