// A stand-in for shaders/raytrace.slang, to test sparks without a GPU: the world is one instance
// with a few triangles, and a ray asks each of them.
module raytrace;

import scene_data;

struct CpuWorld {
    uint triangles;
};
[[vk::binding(9, 9)]] ConstantBuffer<CpuWorld> cpu_world;

public struct Hit {
    public bool found;
    public uint instance, triangle;
    public float2 bary;
    public float t;
    public bool front;
};

public Hit trace_closest_checked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction, float t_min, float t_max, out bool gave_up)
{
    gave_up = false;
    Hit hit;
    hit.found = false;
    hit.instance = 0;
    hit.triangle = 0;
    hit.bary = 0;
    hit.t = t_max;
    hit.front = true;
    for (uint i = 0; i < cpu_world.triangles; ++i) {
        const float3 a = load_position(data.vertices, data.indices[3 * i]), b = load_position(data.vertices, data.indices[3 * i + 1]) - a,
                     c = load_position(data.vertices, data.indices[3 * i + 2]) - a, n = cross(b, c);
        const float below = dot(direction, n);
        if (abs(below) < 1e-12) continue;
        const float t = dot(a - origin, n) / below;
        const float3 at = origin + t * direction - a;
        const float u = dot(cross(at, c), n) / dot(n, n), v = dot(cross(b, at), n) / dot(n, n);
        if (!(t >= t_min && t <= hit.t && u >= 0 && v >= 0 && u + v <= 1)) continue;
        hit.found = true;
        hit.triangle = i;
        hit.t = t;
    }
    return hit;
}

public Hit trace_drawn(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction, float t_min, float t_max, out bool gave_up)
{
    return trace_closest_checked(scene, data, origin, direction, t_min, t_max, gave_up);
}
