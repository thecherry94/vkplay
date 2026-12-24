// The sky at a time of day, painted into the picture that lights the scene, and
// the tables for choosing directions in it, both made anew while the program
// runs (base/day_sky.h). Six small passes:
//   cs_air      what rays from where we stand meet in the air, for 128 x 160 directions
//   cs_paint    some rows of the picture: air, night, far ground
//   cs_cells    the mean of every 8 x 8 texels of those rows
//   cs_columns  for each such row of cells a table to choose a cell from it
//   cs_rows     one table to choose a row
//   cs_chances  how likely each cell is chosen
// Every loop ends after at most as many steps as a row has cells, whatever is read.
import air;

static const float PI = 3.14159265358979;
static const uint2 VIEW = uint2(128, 160);       // kAirView: half the compass; above the horizon 96 rows, below it 64
static const uint ABOVE = 96;
static const uint CELL = 8;                      // texels along a cell's side
static const uint MOST_ITEMS = 256;              // cells in a row, and rows

// Must match DayFrame in base/day_sky.h.
struct DayFrame {
    AirData air;
    float4* view;                // three tables of VIEW: clear, haze, through
    float4* night;               // the sky without a sun, as large as the picture; a: below the horizon, how much of a town
    float4* picture;             // what environment.slang reads: texels, then cells, then a sum for each row of cells and one of all
    float2* columns;
    float2* rows;                // the table, then the edges of the rows
    float2* unused;
    float4 to_sun;               // w: height of the eye, kilometres
    float4 floor_light;          // light that a white level ground sends back; w: strength of the night
    uint4 size;                  // the picture, in texels; in cells
    uint4 work;                  // first row of cells, how many of them, mistake
};
struct Push { DayFrame* frame; };
[[vk::push_constant]] ConstantBuffer<Push> push;

// Deliberate mistakes (--set break=N).
static const uint kTwiceAsLikely = 401, kHazeEverywhere = 402, kNoGroundLight = 403;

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

float3 view_at(DayFrame* f, uint layer, bool above, float2 at)
{
    const uint first = layer * VIEW.x * VIEW.y + (above ? 0 : ABOVE * VIEW.x);
    return table_at(f->view + first, uint2(VIEW.x, above ? ABOVE : VIEW.y - ABOVE), at);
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
    if (!above && f->work.z != kNoGroundLight) light += view_at(f, 2, above, at) * f->floor_light.rgb * land_colour(town);
    return max(light, 0);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_paint(uint3 id : SV_DispatchThreadID)
{
    DayFrame* f = push.frame;
    const uint2 size = f->size.xy, texel = uint2(id.x, id.y + f->work.x * CELL);
    if (any(texel >= size) || id.y >= f->work.y * CELL) return;
    const uint at = texel.y * size.x + texel.x;
    const float4 night = f->night[at];
    f->picture[at] = float4(sky_from(f, texel_direction(texel, size), night.a) + f->floor_light.w * night.rgb, 1);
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
    f->picture[size.x * size.y + cell.y * cells.x + cell.x] = float4(sum / (CELL * CELL), 0);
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

float sweep(uint count, float2* table)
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
            table[large] = next < count ? float2(left / slot, float(next)) : float2(1, float(large));
            if (next < count) {
                left += weights[next] - slot;
                giver = next;
            }
            large = next;
        } else if (small < count) {
            const float own = weights[small];
            table[small] = float2(own / slot, float(giver));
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
    const uint row = group.y + f->work.x;
    if (row >= cells.y || any(cells > MOST_ITEMS)) return;
    float4* light = f->picture + f->size.x * f->size.y;
    if (thread < cells.x) weights[thread] = brightness(light[row * cells.x + thread].rgb);
    wait_for_all();
    if (thread != MOST_ITEMS - 1) return;
    const float sum = sweep(cells.x, f->columns + row * cells.x);
    const float solid = 4 * PI / float(cells.x) * (f->rows[cells.y + row + 1].x - f->rows[cells.y + row].x);
    light[cells.x * cells.y + row] = float4((sum * solid).xxx, 0);
}

[shader("compute")]
[numthreads(MOST_ITEMS, 1, 1)]
void cs_rows(uint thread : SV_GroupIndex)
{
    DayFrame* f = push.frame;
    const uint2 cells = f->size.zw;
    if (any(cells > MOST_ITEMS)) return;
    float4* sums = f->picture + f->size.x * f->size.y + cells.x * cells.y;
    if (thread < cells.y) weights[thread] = brightness(sums[thread].rgb);
    wait_for_all();
    if (thread == MOST_ITEMS - 1) sums[cells.y] = float4(sweep(cells.y, f->rows).xxx, 0);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_chances(uint3 id : SV_DispatchThreadID)
{
    DayFrame* f = push.frame;
    const uint2 cells = f->size.zw;
    if (any(id.xy >= cells)) return;
    float4* light = f->picture + f->size.x * f->size.y;
    float4* cell = light + id.y * cells.x + id.x;
    cell->w = brightness(cell->rgb) / light[cells.x * cells.y + cells.y].x * (f->work.z == kTwiceAsLikely ? 2 : 1);
}
