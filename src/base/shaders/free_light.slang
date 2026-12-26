// The light of free lamps (free_lamps.slang) on what the camera sees. A pass of its own beside the paths: it needs a tenth of what they have to
// remember, and since no lamp of these can be found by chance, the two have nothing to weigh against each other. What it makes is light as it
// comes to the camera, material included; realtime_compose.slang adds it. All light that has bounced is the paths' business.
//
// Set 0 is the texture table, set 1 that of realtime_paths.slang.
import free_lamps;
import gbuffer;
import leaves;
import path_features;
import path_surface;
import pathtrace;
import pbr;
import random;
import raytrace;
import realtime_frame;
import realtime_paths;
import scene_data;
import sun_ray;         // leaving_offset
import surface_mark;

[[vk::binding(30, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> free_image;

// book-begin: free-rays
// The lamp that is brightest here has a ray to itself, and all others share one. Chance has a part only in where on the ball a ray ends, which
// makes the edges of shadows soft, and in which of the others is asked. What a lamp lights is worked out from its middle.
float3 from_lamps(Frame f, Surface s, float3 plane, float3 v, float3 origin, inout Random random, inout uint gave_up)
{
    const FreeLampsRef lamps = f->paths.lights.free;
    const uint mistake = f->paths.options.z;
    const FreeChoice c = free_choose(lamps, s, plane, v, origin, mistake, random);
    float3 light = 0;
    for (uint i = 0; i < 2; ++i) {
        const float2 u = float2(random_next(random), random_next(random));
        if (c.lamps[i] == NO_FREE_LAMP) continue;
        const FreeLamp lamp = lamps.lamps[c.lamps[i]];
        const FreeLight l = free_light(lamp, origin, mistake);
        // Before the ray, so that nothing of the surface has to be remembered while it is under way.
        const Surface wide = widened(s, l.widens);
        const float3 returns = brdf(wide, v, l.direction) * l.light * (max(dot(s.n, l.direction), 0) * c.counts[i] * beside_body(l, wide, v, mistake));
        light += returns * reaching(f, origin, ray_to_ball(lamp, origin, u), 1, gave_up);
    }
    return light;
}
// book-end: free-rays

void light_pixel(uint3 id)
{
    Frame f = whole_frame;
    const uint2 pixel = uint2(id.x, id.y + band.first_row);
    if (any(pixel >= f->paths.view.size.xy) || id.y >= band.row_count) return;
    GSurface g = load_surface(pixel, f->paths.view);
    if (!g.exists || shows_clear(f, pixel)) {           // glass and water: clear_paths.slang
        free_image[pixel] = 0;
        return;
    }
    const uint mistake = f->paths.options.z;
    const float3 eye = f->paths.view.camera.xyz;
    const float offset = leaving_offset(g.position, eye);
    Random random = random_start(pixel, ((mistake == kFrozenNoise ? 0 : f->options.x) + f->paths.options.y * 0x9E3779B9u) ^ 0x3c6ef372u);
    Leaf leaf = {0, float3(1)};
    if (has(f, kLeavesInShader)) leaf = leaf_at(hdr_image[pixel].a, f->paths.scene.materials, g.surface, mistake);      // and says so if it is without a skin
    if (has(f, kBareInShader)) g.surface.finish = finish_at(hdr_image[pixel].a, mistake);
    uint gave_up = 0;
    float3 light = 0;
    // Cloth and leaves have two sides, and both are lit: paths choose one by chance, but here nothing else is left to chance.
    for (uint side = 0; side < (leaf.share > 0 ? 2 : 1); ++side) {
        Surface s = g.surface;
        float3 plane = g.geometric_normal, v = normalize(eye - g.position);
        if (leaf.share > 0) leaf_side(s, plane, v, leaf, side == 1);
        light += from_lamps(f, s, plane, v, g.position + plane * offset, random, gave_up);
    }
    free_image[pixel] = float4(usable(f, light), 1);
    if (gave_up > 0) add_to(&f->paths.counters->gave_up, gave_up);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_free_light(uint3 id : SV_DispatchThreadID) { light_pixel(id); }
[shader("compute")]
[numthreads(8, 4, 1)]
void cs_free_light_small(uint3 id : SV_DispatchThreadID) { light_pixel(id); }
