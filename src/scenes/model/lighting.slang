// Lights the G-buffer: sun, surroundings, and the sky where nothing was
// drawn. The HDR image already holds what the surfaces emit.
//
// Set 0 is the texture table (declared in raytrace.slang), set 1 the
// G-buffer (gbuffer.slang) and, as binding 6, the scene to trace rays in.
import air_near;
import cloud_shade;
import environment;
import gbuffer;
import leaves;
import surface_mark;
import roundness;
import material_split;
import model_frame;
import pbr;
import raytrace;
import scene_data;
import sky;
import sun_ray;

// Must match Push in lighting.cpp.
struct Push {
    FrameData* frame;
    SceneRef scene;
    uint first_row;           // the image is lit in bands, see lighting_draw
    uint row_count;
    EnvironmentRef night;     // the sky at night; empty by day
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(5, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> hdr;

[[vk::binding(6, 1)]] RaytracingAccelerationStructure world;

// Deliberate mistakes (--set break=N), to prove that the tests notice them.
// None reads anything it should not.
static const uint kNoRays = 1, kSunOff = 2, kOffset1cm = 3, kOffset2mm = 4, kStart5cm = 5, kStart1cm = 6,
                  kTurnedAwayLit = 7, kNoOffset = 8, kDoubleSize = 9, kShadingNormal = 10;

// book-begin: sun-direction
// Two numbers from 0 to 1, evenly spread over the rays of a pixel (Roberts'
// R2 sequence) and shifted differently for each pixel, and for each `draw`.
float2 ray_sample(uint2 pixel, uint ray, uint draw)
{
    uint h = pixel.x * 0x9E3779B1u ^ pixel.y * 0x85EBCA77u ^ draw * 0x27D4EB2Fu;   // well mixed bits of the pixel's position
    h = (h ^ (h >> 15)) * 0xC2B2AE3Du;
    h ^= h >> 13;
    const float2 shift = float2(h & 0xffff, h >> 16) / 65536;
    return frac(shift + (ray + 0.5) * float2(0.7548776662, 0.5698402910));
}
// book-end: sun-direction

// book-begin: sun-visibility
// How much of the sun is visible from the surface: 0 to 1.
// both_sides: of a leaf, which the sun may light from behind.
// lifted: how much further along the triangle's normal the rays start (roundness.slang).
float sun_visibility(GSurface g, uint2 pixel, bool both_sides = false, float lifted = 0)
{
    const FrameData frame = *push.frame;
    const uint mistake = frame.options.z;
    float3 centre = frame.to_sun.xyz;
    float radius = frame.to_sun.w;
    if (mistake == kSunOff) centre = normalize(centre + 0.0052 * normalize(cross(centre, float3(0, 1, 0))));   // 0.3 degrees
    if (mistake == kDoubleSize) radius *= 2;

    // The triangle's own normal decides which side the point is on. The
    // shading normal bends with the normal map and would let light through.
    float3 n = mistake == kShadingNormal ? g.surface.n : g.geometric_normal;
    if (both_sides && dot(n, centre) < 0) n = -n;

    float offset = leaving_offset(g.position, frame.view.camera.xyz);
    if (mistake == kOffset1cm) offset = 0.01;
    if (mistake == kOffset2mm) offset = 0.002;
    if (mistake == kNoOffset) offset = 0;
    const float start = mistake == kStart5cm ? 0.05 : mistake == kStart1cm ? 0.01 : 0;
    const float3 origin = g.position + n * (offset + lifted);

    const uint count = clamp(frame.options.y, 1, 64);
    uint reached = 0;
    for (uint i = 0; i < count; ++i) {
        const float3 direction = radius > 0 ? towards_sun(centre, radius, ray_sample(pixel, i, frame.options.w)) : centre;
        const bool turned_away = dot(n, direction) <= 0 && !(lifted > 0);
        if (turned_away && mistake != kTurnedAwayLit) continue;
        if (mistake == kNoRays || turned_away || !ray_blocked(world, push.scene, origin, direction, start, 1e9, kEverything)) ++reached;
    }
    return float(reached) / count;
}
// book-end: sun-visibility

// book-begin: rays-against-raster
// Does a ray from the camera find what the rasterizer drew? White: yes.
// Black: something else, somewhere else, or nothing. The two share the
// model's data but not the way to the screen, so a wrong transform, offset
// or facing on either side shows.
float3 compare_with_ray(GSurface g, uint2 pixel)
{
    const FrameData frame = *push.frame;
    const float3 ray = view_ray(pixel, frame.view);        // 1 long along the viewing direction, so t is that distance
    const float3 camera = frame.view.camera.xyz;
    bool gave_up;
    const Hit hit = trace_drawn(world, push.scene, camera, ray, frame.view.camera.w, 1e9, gave_up, kEverything);   // panes are drawn as plates here
    if (gave_up) return 0;
    if (!g.exists || !hit.found) return g.exists == hit.found ? float3(0.2159) : float3(0);

    const Instance instance = load_instance(push.scene.instances + hit.instance);
    float3 p[3];
    for (uint i = 0; i < 3; ++i) {
        const uint index = push.scene.indices[instance.geometry.x + 3 * hit.triangle + i];
        p[i] = to_world(push.scene.instances + hit.instance, load_position(push.scene.vertices, instance.geometry.y + index));
    }
    float3 n = normalize(cross(p[1] - p[0], p[2] - p[0]));
    if (dot(n, ray) > 0) n = -n;

    // Surfaces seen at a flat angle: a tiny shift on screen is a long way
    // in depth.
    const float raster_t = dot(g.position - camera, frame.view.ahead.xyz);
    const float pixel_size = 2 * length(frame.view.down.xyz) / frame.view.size.y;
    const float slope = 1 / max(abs(dot(n, normalize(ray))), 0.01);
    const bool same_place = abs(hit.t - raster_t) <= raster_t * (1e-5 + 0.05 * pixel_size * slope);
    return same_place && dot(n, g.geometric_normal) > 0.999 ? float3(1) : float3(0);
}
// book-end: rays-against-raster

// book-begin: surroundings
// Light from direction d, `blur` as in sky_light. By day a formula. By night
// a mirror sees the sky's picture; for the wide blurs of rough surfaces three
// colours that were calculated from it take the formula's place.
float3 surroundings(float3 d, float blur)
{
    if (push.night.size.x == 0) return sky_light(d, blur);
    const float width = lerp(0.02, 1.0, blur);
    const float3 above = lerp(push.frame.night_horizon.rgb, push.frame.night_zenith.rgb, pow(saturate(d.y), 0.5) * lerp(1.0, 0.7, blur));
    const float3 wide = lerp(push.frame.night_ground.rgb, above, smoothstep(-width, width, d.y));
    return blur < 0.4 ? lerp(environment_light(push.night, d), wide, smoothstep(0, 0.4, blur)) : wide;
}
// The sky itself, where there is nothing before it.
float3 sky_behind(float3 ray)
{
    const float4 sky = push.night.size.x == 0 ? float4(surroundings(ray, 0), 0) : environment_seen(push.night, ray);
    return push.frame.sun_light.w * sky.rgb + sun_disc(push.night, ray, push.frame.to_sun, push.frame.sun_light.rgb, sky.a);
}
// book-end: surroundings

float lifted(GSurface g, uint2 pixel) { return lifted_for_sun(g, read_mark(hdr[pixel].a), push.frame.to_sun.xyz, push.frame.options.z); }

// Light leaving the surface towards v.
float3 reflected_light(GSurface g, float3 v, uint2 pixel)
{
    const Leaf leaf = leaf_at(hdr[pixel].a, push.scene.materials, g.surface, push.frame.options.z);
    const Surface s = g.surface;
    // book-begin: lighting
    // The sun: one direction, so the BRDF is evaluated once.
    const float3 l = push.frame.to_sun.xyz;
    // No ray where the surface could not reflect sunlight anyway.
    const float facing = saturate(dot(s.n, l));
    float3 light = 0;
    if (leaf.share > 0) {
        GSurface side = g;                  // the one that the sun is on
        float3 back = v;
        leaf_side(side.surface, side.geometric_normal, back, leaf, dot(g.geometric_normal, l) < 0);
        light = brdf(side.surface, back, l) * sunlight_on(push.frame.shade, push.frame.sun_light.rgb, g.position) * (saturate(dot(side.surface.n, l)) * sun_visibility(g, pixel, push.frame.options.z != kLeafSunBefore));
    } else if (facing > 0 && sun_shines(push.frame.shade, push.frame.sun_light.rgb)) light = brdf(s, v, l) * sunlight_on(push.frame.shade, push.frame.sun_light.rgb, g.position) * (facing * sun_visibility(g, pixel, false, lifted(g, pixel)));

    // The surroundings: light from everywhere, approximated in parts: mirrored,
    // mirrored by several facets, scattered inside.
    const float nv = max(dot(s.n, v), 1e-3);
    const float2 fit = environment_fit(s.roughness, nv);
    const bool bare = s.finish == kBare;
    const float3 f0 = surface_f0(s);
    const float3 mirrored = reflect(-v, s.n);
    const float sky = g.occlusion * push.frame.sun_light.w;
    if (!bare) light += sky * (f0 * fit.x + fit.y) * surroundings(mirrored, s.roughness);
    light += sky * multiple_scattering_albedo(s, nv) * surroundings(s.n, 1);
    float3 arrives = surroundings(s.n, 1);
    if (leaf.share > 0) arrives = lerp(arrives, leaf.tint * surroundings(-s.n, 1), leaf.share);
    light += sky * s.base_color * (1 - s.metallic) * (bare ? 1 : 1 - (0.04 * fit.x + fit.y)) * arrives;
    // book-end: lighting
    return light;
}

// The numbers are those of "view" in model_panel.cpp.
float3 debug_view(GSurface g, uint2 pixel, uint view)
{
    switch (view) {
        case 1: return g.surface.base_color;
        case 2: return g.surface.n * 0.5 + 0.5;
        case 3: return g.surface.roughness.xxx;
        case 4: return g.surface.metallic.xxx;
        case 5: return g.occlusion.xxx;
        case 6: return g.geometric_normal * 0.5 + 0.5;
        default: return sun_visibility(g, pixel, false, lifted(g, pixel)).xxx;
    }
}

// book-begin: pass
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_main(uint3 id : SV_DispatchThreadID)
{
    const FrameData frame = *push.frame;
    const uint2 pixel = uint2(id.x, id.y + push.first_row);
    if (any(pixel >= frame.view.size.xy) || id.y >= push.row_count) return;

    const float3 ray = normalize(view_ray(pixel, frame.view));
    const GSurface g = load_surface(pixel, frame.view);
    float3 light;
    if (frame.options.x == 8) light = compare_with_ray(g, pixel);
    else if (!g.exists) light = frame.options.x == 7 ? float3(0.2159) : sky_behind(ray);   // 0.2159 is stored as 128
    else if (frame.options.x != 0) light = debug_view(g, pixel, frame.options.x);
    else {
        light = hdr[pixel].rgb + reflected_light(g, -ray, pixel);
        light = behind_air(frame.air, light, ray, distance(g.position, frame.view.camera.xyz), frame.to_sun.xyz, frame.options.z);
    }
    hdr[pixel] = float4(light, 1);
}
// book-end: pass
