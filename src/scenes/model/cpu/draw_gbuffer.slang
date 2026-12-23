// The G-buffer without a rasterizer, for realtime_on_cpu: one camera ray per
// pixel, and the visible surface as the path tracer sees it. Textures are read
// at their finest, without mip levels.
import gbuffer;
import motion;
import pathtrace;
import rain_rings;
import raytrace;
import scene_data;

struct GBufferPush {
    PathFrame* frame;
    MotionCamera* motion;
    StoredMovement* movement;   // of the instances from first_moving on
    uint first_moving, first_deformed;
    float3* ways;               // of all deformed vertices, one after the other
    uint* first_way;            // of the instances from first_deformed on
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
[[vk::binding(8, 5)]] RWTexture2D<float4> moved_out;

// As vs_moving in model.slang, for one point instead of the corners.
float3 way_of(Hit hit, SceneRef scene)
{
    if (hit.instance < drawing.first_moving) return 0;
    const Instance instance = load_instance(scene.instances + hit.instance);
    const float3 weights = float3(1 - hit.bary.x - hit.bary.y, hit.bary);
    if (hit.instance >= drawing.first_deformed) {
        float3 way = 0;
        for (uint i = 0; i < 3; ++i) {
            const uint number = scene.indices[instance.geometry.x + 3 * hit.triangle + i];
            way += weights[i] * drawing.ways[drawing.first_way[hit.instance - drawing.first_deformed] + number];
        }
        return way;
    }
    float3 point = 0;
    for (uint i = 0; i < 3; ++i) point += weights[i] * load_corner(scene, instance, 3 * hit.triangle + i).position_u.xyz;
    return way_come(drawing.movement + (hit.instance - drawing.first_moving), point);
}

static const uint kBreakWrongWay = 108;     // as in model.slang
static const uint kBreakDrawOrder = 170;    // as in model_scene.cpp

// Rays have no order to get wrong, so it is imitated. Drawn after everything
// that moves, a still part with holes leaves in `moved` what was there: the
// movement of the nearest thing without holes behind it.
float3 way_behind(Hit hit, SceneRef scene, float3 eye, float3 ray)
{
    for (int i = 0; i < 8; ++i) {
        bool gave_up;
        hit = trace_drawn(no_world, scene, eye, ray, hit.t * 1.0001, 1e9, gave_up);
        if (!hit.found || gave_up) return 0;
        if ((instance_flags(scene, hit.instance) & kMasked) == 0) return way_of(hit, scene);
    }
    return 0;
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_gbuffer(uint3 id : SV_DispatchThreadID)
{
    PathFrame* f = drawing.frame;
    if (any(id.xy >= f->view.size.xy)) return;
    const float3 ahead = view_ray(id.xy, f->view), ray = normalize(ahead);
    moved_out[id.xy] = 0;
    bool gave_up;
    const Hit hit = trace_drawn(no_world, f->scene, f->view.camera.xyz, ray, f->view.camera.w, 1e9, gave_up);
    if (gave_up) add_to(&f->counters->gave_up, 1);
    if (!hit.found) {
        light_out[id.xy] = 0;
        depth_out[id.xy] = 0;
        motion_out[id.xy] = motion_vector(ahead, ahead, *drawing.motion);
        return;
    }
    PathSurface p = surface_at(f->scene, hit, ray);
    rain_on(p, f->rain, ray, level_footprint(p.position - f->view.camera.xyz, 2 * length(f->view.down.xyz) / float(f->view.size.y)));
    const float3 from_camera = p.position - f->view.camera.xyz;
    const float3 came = way_of(hit, f->scene), told = f->options.z == kBreakWrongWay ? -came : came;
    const GBufferTargets o = gbuffer_pack(p.surface, p.geometric_normal, 1, p.emission,
                                          motion_vector(from_camera, where_it_was(from_camera, *drawing.motion, told), *drawing.motion));
    moved_out[id.xy] = float4(came, 1);
    if (f->options.z == kBreakDrawOrder && hit.instance < drawing.first_moving && (instance_flags(f->scene, hit.instance) & kMasked) != 0) {
        moved_out[id.xy] = float4(way_behind(hit, f->scene, f->view.camera.xyz, ray), 1);
    }
    light_out[id.xy] = o.light;
    depth_out[id.xy] = f->view.camera.w / dot(from_camera, f->view.ahead.xyz);
    base_metal_out[id.xy] = o.base_metal;
    normal_out[id.xy] = o.normal;
    geometric_normal_out[id.xy] = o.geometric_normal;
    rough_occlusion_out[id.xy] = o.rough_occlusion;
    motion_out[id.xy] = o.motion;
}
