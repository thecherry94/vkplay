// The G-buffer without a rasterizer, for realtime_on_cpu: one camera ray per
// pixel, and the visible surface as the path tracer sees it. Textures are read
// at their finest, without mip levels.
import leaves;
import clear;
import surface_mark;
import roundness;
import gbuffer;
import motion;
import pathtrace;
import pbr;
import rain_rings;
import raytrace;
import scene_data;
import water;
import ways;

struct GBufferPush {
    PathFrame* frame;
    MotionCamera* motion;
    WaysRef ways;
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

static const uint kBreakWrongWay = 108;     // as in model.slang
static const uint kBreakDrawOrder = 170;    // as in raster.cpp

// Rays have no order to get wrong, so it is imitated. Drawn after everything
// that moves, a still part with holes leaves in `moved` what was there: the
// movement of the nearest thing without holes behind it.
float3 way_behind(Hit hit, SceneRef scene, float3 eye, float3 ray)
{
    for (int i = 0; i < 8; ++i) {
        bool gave_up;
        hit = trace_drawn(no_world, scene, eye, ray, hit.t * 1.0001, 1e9, gave_up);
        if (!hit.found || gave_up) return 0;
        if ((instance_flags(scene, hit.instance) & kMasked) == 0) return way_of(hit, scene, drawing.ways);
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
    const Hit hit = trace_drawn(no_world, f->scene, f->view.camera.xyz, ray, f->view.camera.w, 1e9, gave_up, kSolidThings | kClearThings);
    if (gave_up) add_to(&f->counters->gave_up, 1);
    if (!hit.found) {
        light_out[id.xy] = 0;
        depth_out[id.xy] = 0;
        motion_out[id.xy] = motion_vector(ahead, ahead, *drawing.motion);
        return;
    }
    const bool old = f->age.much > 0;
    PathSurface p = surface_at(f->scene, hit, ray, f->rain.wet > 0 || old ? kWetCloseBy : kDry);
    // The geometric mean of how wide and how deep a pixel is on the surface, as model.slang finds it.
    p.wet.footprint = distance(p.position, f->view.camera.xyz) * 2 * length(f->view.down.xyz) / float(f->view.size.y) / sqrt(max(abs(dot(ray, p.geometric_normal)), 0.02));
    if (old) age_on(p, f->age, hit.instance, ray);
    rain_on(p, f->rain, ray, level_footprint(p.position - f->view.camera.xyz, 2 * length(f->view.down.xyz) / float(f->view.size.y)), f->rain.wet > 0);
    const bool clear_body = is_clear(f->scene, hit.instance);
    if (clear_body) {
        p.surface.base_color = dark_colour(p.surface.base_color);
        if (has_pool(*f)) p.surface.n = seen_normal(waved(f->water, p.surface.n, p.position, p.wet.footprint, f->options.z), -ray, p.geometric_normal);
    }
    const uint material = material_of(f->scene.instances[hit.instance].material_flags);
    const bool leafy = p.leaf.share > 0 || p.surface.finish != kSkin;
    if (p.surface.finish == kBare) p.surface.roughness = 1;
    const float3 from_camera = p.position - f->view.camera.xyz;
    const float3 came = way_of(hit, f->scene, drawing.ways), told = f->options.z == kBreakWrongWay ? -came : came;
    const GBufferTargets o = gbuffer_pack(p.surface, p.geometric_normal, 1, p.emission,
                                          motion_vector(from_camera, where_it_was(from_camera, *drawing.motion, told), *drawing.motion));
    moved_out[id.xy] = float4(came, hit.instance >= drawing.ways.first_moving ? 1 : 0);     // as model.slang: 1 = something that can move
    if (f->options.z == kBreakDrawOrder && hit.instance < drawing.ways.first_moving && (instance_flags(f->scene, hit.instance) & kMasked) != 0) {
        moved_out[id.xy] = float4(way_behind(hit, f->scene, f->view.camera.xyz, ray), 1);
    }
    // How far the smooth surface lies above the triangle is known here at once; on a card find_rise.slang looks for it.
    const float rise = rise_at(f->scene, hit.instance, hit.triangle, p.position, p.geometric_normal, f->view.camera.xyz, f->options.z);
    light_out[id.xy] = clear_body ? float4(0, 0, 0, write_mark(kClearBody, material)) : float4(o.light.rgb, leafy ? write_mark(kSkinless, material) : rise > 0 ? write_mark(kRisen, 0, rise) : write_mark(kOrdinary));
    depth_out[id.xy] = f->view.camera.w / dot(from_camera, f->view.ahead.xyz);
    base_metal_out[id.xy] = o.base_metal;
    normal_out[id.xy] = o.normal;
    geometric_normal_out[id.xy] = o.geometric_normal;
    rough_occlusion_out[id.xy] = o.rough_occlusion;
    motion_out[id.xy] = o.motion;
}
