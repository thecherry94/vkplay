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
import sky_seen;

static const float PI = 3.14159265358979;
static const uint CELL = 8;                      // texels along a cell's side
static const uint MOST_ITEMS = 256;              // cells in a row, and rows

struct Push { DayFrame* frame; };
[[vk::push_constant]] ConstantBuffer<Push> push;

// Deliberate mistakes (--set break=N).
static const uint kTwiceAsLikely = 401;      // others in sky_seen.slang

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

float3 texel_direction(uint2 texel, uint2 size)
{
    const float down = PI * (float(texel.y) + 0.5) / float(size.y), around = 2 * PI * ((float(texel.x) + 0.5) / float(size.x) - 0.5);
    return float3(sin(down) * sin(around), cos(down), -sin(down) * cos(around));
}

// ---- The picture ------------------------------------------------------------------

// book-begin: paint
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
