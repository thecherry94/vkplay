// What rain makes of a surface that it reaches: how wet a point is, and what
// water does to a material. For every reader of a surface, so that all
// renderers show the same wet world: model.slang for the rasterizer,
// path_surface.slang for rays. Nothing here changes with time.
module wet;

import pbr;
import rain_data;

// Water, seen from below: the share of diffuse light that its surface sends
// back down. 1 - (1 - R) / n^2, with n = 1.33 and R = 0.0659, the mean of
// Fresnel's reflectance over all directions from above (test_wet.cpp).
static const float SENT_BACK = 0.4719;
static const float DRIFT = 0.12;            // metres that gusts carry rain sideways per metre that it falls
static const float ON_GROUND = 0.2, ON_WALLS = 0.35;    // roughness of a film of water over grain
static const float FILLS = 0.45;            // share of the relief that disappears in it, on level ground

// Three slow random numbers from 0 to 1, smooth in space: whole numbers at the
// corners of a grid of 1, and a smooth passage between them.
float3 wet_noise(float3 at)
{
    const float3 low = floor(at), x = at - low, part = x * x * (3 - 2 * x);
    const int3 cell = int3(low);
    float3 sum = 0;
    for (uint i = 0; i < 8; ++i) {
        const int3 k = int3(i & 1, i >> 1 & 1, i >> 2);
        const float3 w = select(k == 1, part, 1 - part);
        sum += w.x * w.y * w.z * rain_random(cell.xz + k.xz, uint(cell.y + k.y) + 9000u);
    }
    return sum;
}

// book-begin: wetness
// How wet a point is, 0 to 1. facing: the way the surface faces, without the
// relief of its normal map.
public float wetness(Rain r, float3 at, float3 facing)
{
    if (!(r.wet > 0) || facing.y < -0.3) return 0;          // rain does not come from below
    // A little in front of a wall is the ground before it.
    const float2 place = (at.xz + 0.06 * facing.xz - r.corner) * r.per_metre;
    if (!(all(place >= 0) && all(place < float2(r.size)))) return 0;
    const float2 from = max(place - 0.5, 0), part = frac(from);
    const uint2 low = min(uint2(from), r.size - 1), high = min(low + 1, r.size - 1);
    const float3 noise = wet_noise(at * 2.5);
    float reached = 0, above_ground = 0;
    for (uint i = 0; i < 4; ++i) {
        const uint x = (i & 1) != 0 ? high.x : low.x, z = (i & 2) != 0 ? high.y : low.y;
        const float w = ((i & 1) != 0 ? part.x : 1 - part.x) * ((i & 2) != 0 ? part.y : 1 - part.y);
        const RainSquare square = r.squares[z * r.size.x + x];
        const float height = at.y - square.height;
        if (height > -0.03) {
            reached += w;
            above_ground += w * max(height, 0);
        } else {
            // Under a roof: gusts carry rain in, the further the higher the roof.
            const float reach = 0.1 + DRIFT * min(-height, 8);
            reached += w * (1 - smoothstep(0.3 * reach, reach, square.shelter + (noise.x - 0.5) * reach));
            above_ground += w;
        }
    }
    // Walls: spray at the foot, and streaks where water runs down.
    const float spray = 1 - smoothstep(0.1, 0.25 + 0.5 * noise.y, above_ground);
    const float streak = 0.8 * smoothstep(0.5, 0.75, wet_noise(at * float3(7, 0.45, 7)).x);
    return r.wet * reached * lerp(max(spray, streak), 1, smoothstep(0.1, 0.6, facing.y));
}
// book-end: wetness

// book-begin: wetted
// What water makes of a material. porosity: how much of it water gets into, 0
// for paint, glass and metal, which have a smooth boundary of their own.
public void wetted(inout Surface s, float porosity, float wet, float3 facing)
{
    const float soaked = wet * porosity * (1 - s.metallic);
    if (!(soaked > 0)) return;
    // Light that comes back out of the material meets the surface of the water
    // from below, and part of it is sent down again and again: a geometric
    // series. (Angstrom 1925; Lekner and Dorf, "Why some things are darker when
    // wet", 1988.)
    s.base_color = lerp(s.base_color, (1 - SENT_BACK) * s.base_color / (1 - SENT_BACK * s.base_color), soaked);
    const float level = smoothstep(0.1, 0.8, facing.y);
    s.roughness = min(s.roughness, lerp(s.roughness, lerp(ON_WALLS, ON_GROUND, level), soaked));
    s.n = normalize(lerp(s.n, facing, FILLS * soaked * level));
}
// book-end: wetted
