// Runs motion.slang for test_motion.cpp: on the GPU, and translated to C++ on
// the CPU (vkplay_shader_on_cpu in cmake/Shaders.cmake).
import motion;

struct Push {
    MotionCamera* camera;
    float4* points;         // relative to the camera; w: 1 a thing, 0 the sky
    float4* came;           // how far each has come by itself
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
    const float3 before = p.w == 1 ? where_it_was(p.xyz, camera, push.came[id.x].xyz) : p.xyz;
    push.results[id.x] = float4(motion_vector(p.xyz, before, camera), 0, 1);
}
