// Shoots the rays of test_accel.cpp.
import raytrace;
import scene_data;

struct Ray {
    float4 origin_t_min;
    float4 direction_t_max;
};
struct Result {
    uint found, instance, triangle, front;
    float2 bary;
    float t;
    uint blocked;             // bit 0: blocked; bits 1 and 2: a search gave up
};
struct Push {
    SceneRef scene;
    Ray* rays;
    Result* results;
    uint count;
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 1)]] RaytracingAccelerationStructure scene;

[shader("compute")]
[numthreads(64, 1, 1)]
void shoot(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    const Ray ray = push.rays[id.x];
    const float3 origin = ray.origin_t_min.xyz, direction = ray.direction_t_max.xyz;
    const float t_min = ray.origin_t_min.w, t_max = ray.direction_t_max.w;
    bool closest_gave_up, blocked_gave_up;
    const Hit hit = trace_closest_checked(scene, push.scene, origin, direction, t_min, t_max, closest_gave_up);
    Result r;
    r.found = hit.found ? 1 : 0;
    r.instance = hit.instance;
    r.triangle = hit.triangle;
    r.front = hit.front ? 1 : 0;
    r.bary = hit.bary;
    r.t = hit.t;
    r.blocked = ray_blocked_checked(scene, push.scene, origin, direction, t_min, t_max, blocked_gave_up) ? 1 : 0;
    r.blocked |= (closest_gave_up ? 2 : 0) | (blocked_gave_up ? 4 : 0);
    push.results[id.x] = r;
}
