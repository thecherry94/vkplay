// The sky of a time of day as one sees it: air, and clouds before it. day_sky.slang paints it into the picture that lights the scene. That picture has a texel for three
// pixels, enough for light and for puddles. Eyes that look at the sky itself get it from here for each pixel (environment_seen in environment.slang).
module sky_seen;
import air;
import cloud_map;
import half_float;

static const float PI = 3.14159265358979;
public static const uint2 VIEW = uint2(128, 160);       // kAirView: half the compass; above the horizon 96 rows, below it 64
public static const uint ABOVE = 96;

// Must match DayFrame in base/day_sky.h.
public struct DayFrame {
    public AirData air;
    public float4* view;                // three tables of VIEW: clear, haze, through
    public float4* picture;             // what environment.slang reads: texels, then cells, then a sum for each row of cells and one of all
    public float2* columns;
    public float2* rows;                // the table, then the edges of the rows
    public float4* night;               // the sky without a sun, as large as the picture; a: below the horizon, how much of a town
    public uint2* older;                // the two maps of clouds that are shown (clouds.slang), if map.x is not 0
    public uint2* newer;
    public float4* report;              // what cs_cover tells the processor
    public float4 to_sun;               // w: height of the eye, kilometres
    public float4 floor_light;          // light that a white level ground sends back; w: strength of the night
    public uint4 size;                  // the picture, in texels; in cells
    public uint4 work;                  // first row of cells, how many of them, mistake
    public float4 moved;                // how far the clouds have come since each map was made, as we see it: the wind has carried them, and we have walked. xy older, zw newer; kilometres
    public float4 risen;                // xy: how far their heads have climbed since then, of the older and of the newer map; zw: height of their lower side, and how thick their layer is
    public float4 cloud_sun, cloud_above, cloud_below;   // what lights them: the sun's light up there; w: share of the newer map; height at which one looks for them first; how much light is left to the air below them
    public float4 to_light;             // the sun or the moon; w: tangent of the disc over which its cover is averaged
    public uint4 map;                   // x: texels to a side of a map; 0: no clouds
};

// Deliberate mistakes (--set break=N).
static const uint kHazeEverywhere = 402, kNoGroundLight = 403, kNoWind = 408, kGapsInTheSun = 544, kOneLevel = 760;
public static const uint kPaintedForEyes = 762;

// Between the entries of one of its tables, as table_at in air.slang.
float3 view_at(DayFrame* f, uint layer, bool above, float2 at)
{
    const uint2 size = uint2(VIEW.x, above ? ABOVE : VIEW.y - ABOVE);
    const float2 p = saturate(at) * float2(size - 1);
    const uint2 low = min(uint2(p), size - 2);
    const float2 part = p - float2(low);
    const uint first = layer * VIEW.x * VIEW.y + (above ? 0 : ABOVE * VIEW.x) + low.y * size.x + low.x;
    return lerp(lerp(f->view[first].rgb, f->view[first + 1].rgb, part.x), lerp(f->view[first + size.x].rgb, f->view[first + size.x + 1].rgb, part.x), part.y);
}

// The share of light that the land sends back. `town`: 0 trees and fields, 0.5 roofs, 1 light walls.
float3 land_colour(float town)
{
    const float3 fields = float3(0.055, 0.075, 0.035), roofs = float3(0.150, 0.105, 0.080), walls = float3(0.260, 0.240, 0.210);
    return town < 0.5 ? lerp(fields, roofs, 2 * town) : lerp(roofs, walls, 2 * town - 1);
}

// ---- Air ---------------------------------------------------------------------------

// The light from direction d. Only the glow of haze around the sun is
// calculated for the direction itself; it is too sharp for a table.
public float3 sky_from(DayFrame* f, float3 d, float town)
{
    const float height = f->to_sun.w, horizon = asin(horizon_at(height)), elevation = asin(clamp(d.y, -1, 1));
    const float2 sun = f->to_sun.xz, across = float2(d.x * sun.x + d.z * sun.y, d.x * sun.y - d.z * sun.x);
    const float around = any(abs(across) > 1e-9) ? abs(atan2(across.y, across.x)) / PI : 0;
    const bool above = elevation >= horizon;
    const float span = above ? 0.5 * PI - horizon : 0.5 * PI + horizon;
    const float2 at = float2(around, sqrt(saturate(abs(elevation - horizon) / span)));
    const float phase = f->work.z == kHazeEverywhere ? 1 / (4 * PI) : haze_phase(dot(d, f->to_sun.xyz));
    float3 light = view_at(f, 0, above, at) + phase * view_at(f, 1, above, at);
    if (!above && f->map.x != 0) light *= f->cloud_below.w;     // the air over the land lies in the shade of the clouds
    if (!above && f->work.z != kNoGroundLight) light += view_at(f, 2, above, at) * f->floor_light.rgb * land_colour(town);
    return max(light, 0);
}

// ---- Clouds ------------------------------------------------------------------------

float4 unpacked(uint2 v) { return float4(from_half_bits(uint3(v.x & 0xffff, v.x >> 16, v.y & 0xffff)), from_half_bits(uint3(v.y >> 16)).x); }

// Of a map of clouds (clouds.slang), between its four nearest texels. x: of the sun's light, y: of the light from above, z: how high in the layer that is, w: what shows through.
float4 map_at(uint2* map, uint side, float2 place)
{
    const float2 at = place * float(side) - 0.5, low = clamp(floor(at), 0, float(side) - 2), part = saturate(at - low);
    const uint first = uint(low.y) * side + uint(low.x), below = first + side;
    return lerp(lerp(unpacked(map[first]), unpacked(map[first + 1]), part.x), lerp(unpacked(map[below]), unpacked(map[below + 1]), part.x), part.y);
}
float height_at(uint2* map, uint side, float2 place)
{
    const uint2 at = min(uint2(place * float(side)), side - 1);
    return from_half_bits(uint3(map[at.y * side + at.x].y & 0xffff)).x;
}

float way_to(float height, float up, float top)          // kilometres until a ray from `height` has come up to `top`
{
    const float r = EARTH + height, high = top - height;
    return -r * up + sqrt(r * r * up * up + high * (2 * r + high));
}

// book-begin: drift
// What a map shows in direction d, now. Since it was made the wind has carried the clouds further, their heads have climbed, and we have walked. What this ray meets
// at a height stood somewhere else then, and that is where one looks. How high it is the map says itself, close by: the top of a tower
// moves less in our eyes than its lower side. If all were taken for one level, the two maps that are blended would show each tower twice.
float4 moved_map(DayFrame* f, uint2* map, float3 d, float2 moved, float risen)
{
    const float eye = f->to_sun.w;
    float high = f->cloud_above.w;
    [ForceUnroll]
    for (int i = 0; i < 2; ++i) {
        const float way = way_to(eye, d.y, high);
        const float2 place = cloud_map_place(float3(d.x * way + moved.x, max(d.y * way - risen, 0.01), d.z * way + moved.y));
        if (i == 1 || f->work.z == kOneLevel) return map_at(map, f->map.x, place);
        high = f->risen.z + f->risen.w * height_at(map, f->map.x, place);
    }
    return 0;
}
// x: of the sun's light, y: of that from above, z: of that from below, w: what shows through.
public float4 clouds_seen(DayFrame* f, float3 d)
{
    const float4 moved = f->work.z == kNoWind ? float4(0) : f->moved;
    const float2 risen = f->work.z == kNoWind ? float2(0) : f->risen.xy;
    const float4 seen = lerp(moved_map(f, f->older, d, moved.xy, risen.x), moved_map(f, f->newer, d, moved.zw, risen.y), f->cloud_sun.w);
    return float4(seen.xy, max(1 - seen.w - seen.y, 0), seen.w);       // light from below is what is left: whatever does not show through is lit from one of the two sides
}
// book-end: drift

// book-begin: lay
// Clouds before the sky. The air between us and them takes some of their light and
// adds its own, so far ones pale into the sky; the lowest ones are lost in it.
// a: how much of what is behind them shows.
public float4 with_clouds(DayFrame* f, float3 d, float3 sky, float3 behind)
{
    if (f->map.x == 0 || d.y < horizon_at(f->to_sun.w)) return float4(sky + behind, 1);
    const float3 up = float3(d.x, max(d.y, 0.012), d.z);       // the last half degree looks like what is above it
    const float4 seen = clouds_seen(f, up);
    // At a flat angle one cloud stands behind the other for a hundred kilometres: gaps close.
    const float closed = smoothstep(0.05, 0.012, d.y) * saturate(2.5 * (1 - f->cloud_below.w));
    const float hidden = lerp(1 - seen.w, 1, closed), way = f->cloud_above.w / up.y;
    const float3 light = seen.x * f->cloud_sun.rgb + seen.y * f->cloud_above.rgb + seen.z * f->cloud_below.rgb;
    const float high = f->cloud_above.w;
    const float3 lost = way / high * (f->air.molecules.rgb * 8 * (1 - exp(-high / 8)) + f->air.haze_lost.rgb * 1.2 * (1 - exp(-high / 1.2)));
    const float3 clear = exp(-lost);
    // The air on this side of the clouds lies in their shade, before a gap as before a cloud. Without that a gap near the horizon is a white fleck in a grey bank.
    const float3 shaded = sky * f->cloud_below.w, gap = lerp(sky, shaded, closed);
    const float3 before = f->work.z == kGapsInTheSun ? lerp(shaded, sky, 1 - hidden) : shaded;
    return float4(lerp(before, light + seen.w * gap, clear) + behind * (1 - hidden), 1 - hidden);
}
// book-end: lay


// For eyes. rgb: the light from direction d, of length 1 and above the horizon; a: how much shows of what is behind the clouds, such as the sun.
public float4 sky_for_eyes(DayFrame* f, float3 d)
{
    // The night between its four nearest texels, as environment_light in environment.slang.
    const uint2 size = f->size.xy;
    const float2 at = float2(0.5 + (any(d.xz != 0) ? atan2(d.x, -d.z) : 0) / (2 * PI), atan2(length(d.xz), d.y) / PI) * float2(size) - 0.5, low = floor(at), part = at - low;
    const uint x0 = uint(int(low.x) + int(size.x)) % size.x, x1 = (x0 + 1) % size.x, y0 = min(uint(max(low.y, 0)), size.y - 2) * size.x, y1 = y0 + size.x;
    const float3 night = lerp(lerp(f->night[y0 + x0].rgb, f->night[y0 + x1].rgb, part.x), lerp(f->night[y1 + x0].rgb, f->night[y1 + x1].rgb, part.x), part.y);
    return with_clouds(f, d, sky_from(f, d, 0), f->floor_light.w * night);
}
