// The G-buffer without a rasterizer, for realtime_on_cpu: one camera ray per
// pixel, and the visible surface as the path tracer sees it. Textures are read
// at their finest, without mip levels.
import gbuffer;
import motion;
import pathtrace;
import raytrace;

struct GBufferPush {
    PathFrame* frame;
    MotionCamera* motion;
};
[[vk::push_constant]] ConstantBuffer<GBufferPush> drawing;
[[vk::binding(0, 5)]] RaytracingAccelerationStructure no_world;
[[vk::binding(1, 5)]] RWTexture2D<float4> light_out;
[[vk::binding(2, 5)]] RWTexture2D<float> depth_out;
[[vk::binding(3, 5)]] RWTexture2D<float4> base_metal_out;
[[vk::binding(4, 5)]] RWTexture2D<float2> normal_out;
[[vk::binding(5, 5)]] RWTexture2D<float2> geometric_normal_out;
[[vk::binding(6, 5)]] RWTexture2D<float2> rough_occlusion_out;
[[vk::binding(7, 5)]] RWTexture2D<float2> motion_out;

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_gbuffer(uint3 id : SV_DispatchThreadID)
{
    PathFrame* f = drawing.frame;
    if (any(id.xy >= f->view.size.xy)) return;
    const float3 ahead = view_ray(id.xy, f->view), ray = normalize(ahead);
    bool gave_up;
    const Hit hit = trace_drawn(no_world, f->scene, f->view.camera.xyz, ray, f->view.camera.w, 1e9, gave_up);
    if (gave_up) add_to(&f->counters->gave_up, 1);
    if (!hit.found) {
        light_out[id.xy] = 0;
        depth_out[id.xy] = 0;
        motion_out[id.xy] = motion_vector(ahead, ahead, *drawing.motion);
        return;
    }
    const PathSurface p = surface_at(f->scene, hit, ray);
    const float3 from_camera = p.position - f->view.camera.xyz;
    const GBufferTargets o = gbuffer_pack(p.surface, p.geometric_normal, 1, p.emission,
                                          motion_vector(from_camera, where_it_was(from_camera, *drawing.motion), *drawing.motion));
    light_out[id.xy] = o.light;
    depth_out[id.xy] = f->view.camera.w / dot(from_camera, f->view.ahead.xyz);
    base_metal_out[id.xy] = o.base_metal;
    normal_out[id.xy] = o.normal;
    geometric_normal_out[id.xy] = o.geometric_normal;
    rough_occlusion_out[id.xy] = round(o.rough_occlusion * 255) / 255;    // as the image stores it
    motion_out[id.xy] = o.motion;
}
