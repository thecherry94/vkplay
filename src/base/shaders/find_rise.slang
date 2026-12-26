// Between the G-buffer and whoever lights it, and only while the sun shines: how far the smooth surface of a coarse mesh lies above the triangle
// that a pixel shows (roundness.slang). The G-buffer does not say which triangle that is, so one short ray finds it again, and only for the few
// pixels that need it. A pass of its own, because the G-buffer and the paths each pay for such code in every pixel, even where it has nothing to do
// (base/find_rise.h).
import gbuffer;
import raytrace;
import roundness;
import scene_data;
import sun_ray;
import surface_mark;

// Must match Push in find_rise.cpp. (Three numbers, since a float3 would begin at a multiple of 16 bytes.)
struct Push {
    ViewRays* view;
    SceneRef scene;
    float sun_x, sun_y, sun_z;
    uint mistake;
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;
[[vk::binding(6, 1)]] RaytracingAccelerationStructure world;

// book-begin: find-rise
[shader("compute")]
[numthreads(8, 4, 1)]
void cs_find_rise(uint3 id : SV_DispatchThreadID)
{
    const uint2 pixel = id.xy;
    const float3 to_sun = {push.sun_x, push.sun_y, push.sun_z};
    const ViewRays view = *push.view;
    if (any(pixel >= view.size.xy)) return;
    // The cheap questions first: few pixels get past them.
    const float4 light = hdr[pixel];
    if (read_mark(light.a).kind != kCoarse) return;         // where nothing is drawn this may hold anything, see below
    const float3 plane = geometric_normal_at(pixel);
    if (!sun_grazes(plane, normal_at(pixel), to_sun, push.mistake)) return;
    const float away = distance_at(pixel, view);
    if (!(away > 0)) return;

    const float3 place = view.camera.xyz + view_ray(pixel, view) * away;
    const float reach = 2 * leaving_offset(place, view.camera.xyz);
    RayQuery<RAY_FLAG_FORCE_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(world, RAY_FLAG_NONE, kSolidThings, make_ray(place + plane * reach, -plane, 0, 2 * reach));
    q.Proceed();
    float rise = 0;
    if (q.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {
        rise = rise_at(push.scene, q.CommittedInstanceID() + q.CommittedGeometryIndex(), q.CommittedPrimitiveIndex(), place, plane, view.camera.xyz, push.mistake);
    }
    hdr[pixel] = float4(light.rgb, write_mark(kRisen, 0, rise));
}
// book-end: find-rise
