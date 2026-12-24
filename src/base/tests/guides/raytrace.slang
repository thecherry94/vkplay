// A stand-in for shaders/raytrace.slang, to test the guides without a GPU: the
// world is a ceiling, and it counts who asks for it.
module raytrace;

import scene_data;

struct CpuCeiling {
    float height;               // rays that go up end here
    uint* asked;                // how many rays there were
};
[[vk::binding(9, 9)]] ConstantBuffer<CpuCeiling> cpu_ceiling;

public struct Hit {
    public bool found, front;
    public uint instance, triangle;
    public float2 bary;
    public float t;
};

public Hit trace_closest(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction, float t_min, float t_max)
{
    ++*cpu_ceiling.asked;       // the test runs in one thread
    Hit hit = {};
    hit.t = (cpu_ceiling.height - origin.y) / direction.y;
    hit.found = direction.y > 0 && hit.t < t_max;
    return hit;
}
