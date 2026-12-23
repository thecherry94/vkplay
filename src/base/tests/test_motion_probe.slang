// Runs motion.slang for test_motion.cpp: on the GPU, and translated to C++ on
// the CPU (vkplay_shader_on_cpu in cmake/Shaders.cmake).
import motion;

struct Push {
    MotionCamera* camera;
    float4* points;         // relative to the camera; w: 1 a thing, 0 the sky, 2 a mirror
    float4* came;           // how far each has come by itself
    float4* normals;        // of the mirrors; w: metres to what is seen in them
    float4* seen_came;      // and how far that has come
    float4* results;
    uint count;
};
[[vk::push_constant]] ConstantBuffer<Push> push;

[shader("compute")]
[numthreads(64, 1, 1)]
void motion_of_points(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    const float4 p = push.points[id.x];
    const MotionCamera camera = *push.camera;
    if (p.w == 2) {
        const float4 n = push.normals[id.x];
        push.results[id.x] = float4(motion_in_mirror(p.xyz, n.xyz, n.w, 0, push.came[id.x].xyz, push.seen_came[id.x].xyz, camera),
                                          length(way_before(p.xyz, n.xyz, n.w, push.came[id.x].xyz, push.seen_came[id.x].xyz, camera)), 1);
        return;
    }
    const float3 before = p.w == 1 ? where_it_was(p.xyz, camera, push.came[id.x].xyz) : p.xyz;
    push.results[id.x] = float4(motion_vector(p.xyz, before, camera), 0, 1);
}
