// The sky at a time of day, painted into the picture that lights the scene, and
// the tables for choosing directions in it, both made anew while the program
// runs (base/day_sky.h). Small passes, in this order:
//   cs_air      what rays from where we stand meet in the air, for 128 x 160 directions
//   cs_paint    some rows of the picture: air, night, far ground
//   cs_cells    the mean of every 8 x 8 texels of those rows
//   cs_columns  for each such row of cells a table to choose a cell from it
//   cs_rows     one table to choose a row
//   cs_chances  how likely each cell is chosen
//   cs_cover    how much of the sun shows between the clouds, for the processor
// Every loop ends after at most as many steps as a row has cells, whatever is read.
import air;
import half_float;

static const float PI = 3.14159265358979;
static const uint2 VIEW = uint2(128, 160);       // kAirView: half the compass; above the horizon 96 rows, below it 64
static const uint ABOVE = 96;
static const uint CELL = 8;                      // texels along a cell's side
static const uint MOST_ITEMS = 256;              // cells in a row, and rows

// Must match DayFrame in base/day_sky.h.
struct DayFrame {
    AirData air;
    float4* view;                // three tables of VIEW: clear, haze, through
    float4* picture;             // what environment.slang reads: texels, then cells, then a sum for each row of cells and one of all
    float2* columns;
    float2* rows;                // the table, then the edges of the rows
    float4* night;               // the sky without a sun, as large as the picture; a: below the horizon, how much of a town
    uint2* older;                // the two maps of clouds that are shown (clouds.slang), if map.x is not 0
    uint2* newer;
    float4* report;              // what cs_cover tells the processor
    float4 to_sun;               // w: height of the eye, kilometres
    float4 floor_light;          // light that a white level ground sends back; w: strength of the night
    uint4 size;                  // the picture, in texels; in cells
    uint4 work;                  // first row of cells, how many of them, mistake
    float4 moved;                // how far the wind has carried the clouds since each map was made: xy older, zw newer; kilometres
    float4 cloud_sun, cloud_above, cloud_below;   // what lights them: the sun's light up there; w: share of the newer map; height of what one sees of them; how much light is left to the air below them
    float4 to_light;             // the sun or the moon; w: tangent of the disc over which its cover is averaged
    uint4 map;                   // size of a map; 0: no clouds
};
struct Push { DayFrame* frame; };
[[vk::push_constant]] ConstantBuffer<Push> push;

// Deliberate mistakes (--set break=N).
static const uint kTwiceAsLikely = 401, kHazeEverywhere = 402, kNoGroundLight = 403, kNoWind = 408, kGapsInTheSun = 544;

// ---- Directions -----------------------------------------------------------------

// Rows of the view table: dense at the horizon, where the sky changes most.
// Row 0 and row ABOVE both are the horizon, seen from above and from below.
float2 view_row_angle(uint row, float horizon)
{
    if (row < ABOVE) {
        const float v = float(row) / (ABOVE - 1);
        return float2(horizon + (0.5 * PI - horizon) * v * v, 1);
    }
    const float v = float(row - ABOVE) / (VIEW.y - ABOVE - 1);
    return float2(horizon - 1e-4 - (0.5 * PI + horizon - 1e-4) * v * v, 0);
}

// book-begin: air
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_air(uint3 id : SV_DispatchThreadID)
{
    DayFrame* f = push.frame;
    if (any(id.xy >= VIEW)) return;
    const float height = f->to_sun.w, elevation = view_row_angle(id.y, asin(horizon_at(height))).x;
    const float around = PI * float(id.x) / (VIEW.x - 1), up = sin(elevation), flat = cos(elevation);
    const float sun_up = f->to_sun.y, sun_flat = sqrt(max(1 - sun_up * sun_up, 0));
    const AirAlong ray = air_along(f->air, height, up, sun_up, clamp(up * sun_up + flat * sun_flat * cos(around), -1, 1));
    const uint at = id.y * VIEW.x + id.x, all = VIEW.x * VIEW.y;
    f->view[at] = float4(rgb_of_air(f->air, ray.clear), 0);
    f->view[all + at] = float4(rgb_of_air(f->air, ray.haze), 0);
    f->view[2 * all + at] = float4(ray.through, 0);
}
// book-end: air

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

float3 texel_direction(uint2 texel, uint2 size)
{
    const float down = PI * (float(texel.y) + 0.5) / float(size.y), around = 2 * PI * ((float(texel.x) + 0.5) / float(size.x) - 0.5);
    return float3(sin(down) * sin(around), cos(down), -sin(down) * cos(around));
}

// ---- The picture ------------------------------------------------------------------

// The share of light that the land sends back. `town`: 0 trees and fields, 0.5 roofs, 1 light walls.
float3 land_colour(float town)
{
    const float3 fields = float3(0.055, 0.075, 0.035), roofs = float3(0.150, 0.105, 0.080), walls = float3(0.260, 0.240, 0.210);
    return town < 0.5 ? lerp(fields, roofs, 2 * town) : lerp(roofs, walls, 2 * town - 1);
}

// book-begin: paint
// The light from direction d. Only the glow of haze around the sun is
// calculated for the direction itself; it is too sharp for a table.
float3 sky_from(DayFrame* f, float3 d, float town)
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

float4 map_at(uint2* map, uint2 size, float3 d)
{
    const float around = length(d.xz);
    const float2 at = float2(0.5 + (around > 0 ? atan2(d.x, -d.z) : 0) / (2 * PI), atan2(around, d.y) / (0.5 * PI)) * float2(size) - 0.5;
    const float2 low = floor(at), part = at - low;
    const uint x0 = uint(int(low.x) + int(size.x)) % size.x, x1 = (x0 + 1) % size.x;
    const uint y0 = min(uint(max(low.y, 0)), size.y - 1), y1 = min(y0 + 1, size.y - 1);
    return lerp(lerp(unpacked(map[y0 * size.x + x0]), unpacked(map[y0 * size.x + x1]), part.x), lerp(unpacked(map[y1 * size.x + x0]), unpacked(map[y1 * size.x + x1]), part.x), part.y);
}

// book-begin: drift
// What the maps show in direction d, now. The wind has moved the clouds since a map
// was made. Where this ray meets their undersides there is what stood
// further to windward then, so that is where one looks.
float4 clouds_seen(DayFrame* f, float3 d)
{
    const float high = f->cloud_above.w - f->to_sun.w, r = EARTH + f->to_sun.w;
    const float way = -r * d.y + sqrt(r * r * d.y * d.y + high * (2 * r + high));
    const float4 place = float4(d.xz * way, d.xz * way) + (f->work.z == kNoWind ? float4(0) : f->moved);
    const float3 before = float3(place.x, d.y * way, place.y), after = float3(place.z, d.y * way, place.w);
    return lerp(map_at(f->older, f->map.xy, before), map_at(f->newer, f->map.xy, after), f->cloud_sun.w);
}
// book-end: drift

// book-begin: lay
// Clouds before the sky. The air between us and them takes some of their light and
// adds its own, so far ones pale into the sky; the lowest ones are lost in it.
// a: how much of what is behind them shows.
float4 with_clouds(DayFrame* f, float3 d, float3 sky, float3 behind)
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

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_paint(uint3 id : SV_DispatchThreadID)
{
    DayFrame* f = push.frame;
    const uint2 size = f->size.xy, texel = uint2(id.x, id.y + f->work.x * CELL);
    if (any(texel >= size) || id.y >= f->work.y * CELL) return;
    const uint at = texel.y * size.x + texel.x;
    const float4 night = f->night[at];
    const float3 d = texel_direction(texel, size);
    f->picture[at] = with_clouds(f, d, sky_from(f, d, night.a), f->floor_light.w * night.rgb);
}
// book-end: paint

// ---- Tables for choosing directions --------------------------------------------------

float brightness(float3 light) { return max(dot(light, float3(0.2126, 0.7152, 0.0722)), 1e-9); }

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_cells(uint3 id : SV_DispatchThreadID)
{
    DayFrame* f = push.frame;
    const uint2 size = f->size.xy, cells = f->size.zw, cell = uint2(id.x, id.y + f->work.x);
    if (any(cell >= cells) || id.y >= f->work.y || any(cells * CELL != size)) return;
    float3 sum = 0;
    for (uint i = 0; i < CELL * CELL; ++i) sum += f->picture[(cell.y * CELL + i / CELL) * size.x + cell.x * CELL + i % CELL].rgb;
    // The chance beside it stays: it belongs to the tables, and those are made later.
    const uint at = size.x * size.y + cell.y * cells.x + cell.x;
    f->picture[at] = float4(sum / (CELL * CELL), f->picture[at].w);
}

// book-begin: sweep
// An alias table (base/environment.cpp) without the lists that one takes: two
// fingers go over the items once. One looks for items with less than a slot's
// worth of light, the other for items with more, which fill up the slots of
// the first kind until they have become small themselves. (Huebschle-Schneider
// and Sanders 2019.) That has to be done by one thread, one item after the
// other, and is slow when it has to wait for memory each time. So the whole
// group fetches the items' brightness into memory of its own first.
groupshared float weights[MOST_ITEMS];

void wait_for_all()
{
    __target_switch
    {
    case cpp: return;                       // a test, where one thread does the work of all, the last one last
    default: GroupMemoryBarrierWithGroupSync();
    }
}

// Into the table of columns that begins at `first`, or into that of rows.
void put(DayFrame* f, bool of_rows, uint at, float2 entry)
{
    if (of_rows) f->rows[at] = entry;
    else f->columns[at] = entry;
}

float sweep(DayFrame* f, uint count, bool of_rows, uint first)
{
    float sum = 0;
    for (uint i = 0; i < count; ++i) sum += weights[i];
    const float slot = sum / float(count);
    uint small = 0, large = 0;
    while (small < count && weights[small] > slot) ++small;
    while (large < count && weights[large] <= slot) ++large;
    float left = large < count ? weights[large] : slot;   // of the large item
    uint giver = large < count ? large : 0;               // the last one that had something to give
    for (uint step = 0; step < count; ++step) {
        if (large < count && (left <= slot || small >= count)) {          // the large item keeps its own slot
            uint next = large + 1;
            while (next < count && weights[next] <= slot) ++next;
            const float2 kept = next < count ? float2(left / slot, float(next)) : float2(1, float(large));
            put(f, of_rows, first + large, kept);
            if (next < count) {
                left += weights[next] - slot;
                giver = next;
            }
            large = next;
        } else if (small < count) {
            const float own = weights[small];
            put(f, of_rows, first + small, float2(own / slot, float(giver)));
            left -= slot - own;
            ++small;
            while (small < count && weights[small] > slot) ++small;
        }
    }
    return sum;
}
// book-end: sweep

// One group for each row of cells. The share of the sphere that one cell of
// the row covers comes from the rows' edges.
[shader("compute")]
[numthreads(MOST_ITEMS, 1, 1)]
void cs_columns(uint3 id : SV_DispatchThreadID, uint3 group : SV_GroupID, uint thread : SV_GroupIndex)
{
    DayFrame* f = push.frame;
    const uint2 cells = f->size.zw;
    const uint row = group.y;
    if (row >= cells.y || any(cells > MOST_ITEMS)) return;
    const uint light = f->size.x * f->size.y;            // where the cells begin
    if (thread < cells.x) weights[thread] = brightness(f->picture[light + row * cells.x + thread].rgb);
    wait_for_all();
    if (thread != MOST_ITEMS - 1) return;
    const float sum = sweep(f, cells.x, false, row * cells.x);
    const float solid = 4 * PI / float(cells.x) * (f->rows[cells.y + row + 1].x - f->rows[cells.y + row].x);
    f->picture[light + cells.x * cells.y + row] = float4((sum * solid).xxx, 0);
}

[shader("compute")]
[numthreads(MOST_ITEMS, 1, 1)]
void cs_rows(uint thread : SV_GroupIndex)
{
    DayFrame* f = push.frame;
    const uint2 cells = f->size.zw;
    if (any(cells > MOST_ITEMS)) return;
    const uint sums = f->size.x * f->size.y + cells.x * cells.y;
    if (thread < cells.y) weights[thread] = brightness(f->picture[sums + thread].rgb);
    wait_for_all();
    if (thread == MOST_ITEMS - 1) f->picture[sums + cells.y] = float4(sweep(f, cells.y, true, 0).xxx, 0);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_chances(uint3 id : SV_DispatchThreadID)
{
    DayFrame* f = push.frame;
    const uint2 cells = f->size.zw;
    if (any(id.xy >= cells)) return;
    const uint light = f->size.x * f->size.y, cell = light + id.y * cells.x + id.x;
    const float3 mean = f->picture[cell].rgb;
    f->picture[cell] = float4(mean, brightness(mean) / f->picture[light + cells.x * cells.y + cells.y].x * (f->work.z == kTwiceAsLikely ? 2 : 1));
}

// x: the share of the sun's disc, and of its bright rim of haze, that shows; y: of the whole sky, as level ground sees it.
// Each thread looks once, and the last one adds up: a single thread would wait for memory 160 times in a row.
static const uint SUN_LOOKS = 32, SKY_LOOKS = 128;
groupshared float looks[SUN_LOOKS + SKY_LOOKS];

[shader("compute")]
[numthreads(SUN_LOOKS + SKY_LOOKS, 1, 1)]
void cs_cover(uint thread : SV_GroupIndex)
{
    DayFrame* f = push.frame;
    if (f->map.x == 0) return;
    const float turn = 2.39996323 * float(thread);           // the golden angle spreads any number of looks evenly
    float3 d;
    if (thread < SUN_LOOKS) {
        const float3 to_light = f->to_light.xyz, side = normalize(cross(to_light, abs(to_light.y) > 0.9 ? float3(1, 0, 0) : float3(0, 1, 0))), over = cross(to_light, side);
        d = normalize(to_light + f->to_light.w * sqrt((float(thread) + 0.5) / SUN_LOOKS) * (cos(turn) * side + sin(turn) * over));
    } else {
        const float flat = sqrt((float(thread - SUN_LOOKS) + 0.5) / SKY_LOOKS);
        d = float3(flat * cos(turn), sqrt(1 - flat * flat), flat * sin(turn));
    }
    looks[thread] = clouds_seen(f, float3(d.x, max(d.y, 0.012), d.z)).w;
    wait_for_all();
    if (thread != SUN_LOOKS + SKY_LOOKS - 1) return;
    float2 sum = 0;
    for (uint i = 0; i < SUN_LOOKS + SKY_LOOKS; ++i) sum += i < SUN_LOOKS ? float2(looks[i] / SUN_LOOKS, 0) : float2(0, looks[i] / SKY_LOOKS);
    *f->report = float4(sum, 0, 0);
}
