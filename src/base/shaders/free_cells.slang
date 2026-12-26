// Fills the cells of free_lamps.slang, anew in every frame. For 300 lamps and 49,152 cells it is too much to hold each against each. So blocks of
// 4 x 4 x 4 cells come first: whoever is weaker in all of a block than eight others are anywhere in it can be the best of none of its cells.
import free_lamps;

struct FreeBlock {              // as in base/free_lamps.h
    uint count;
    float others;
    uint lamps[MOST_FREE_LAMPS];
};
struct CellsPush {
    FreeLampsRef lamps;
    FreeBlock* blocks;
    uint mistake, unused;
};
[[vk::push_constant]] ConstantBuffer<CellsPush> push;

static const uint3 BLOCKS = FREE_CELLS / 4;
static const float HALF_WAY = 0.8660254;        // from the middle of a cell to its corner, for a cell of 1 m

// book-begin: free-weights
float square(float x) { return x * x; }
// Whether a ball around a place reaches into the cone of a lamp, and whether it lies in there as a whole. way: from the lamp to the place. Worked out
// from how far the place is from the side of the cone: angles would take three times as long.
struct ConeSide {
    float outside;              // metres from the side; below 0: within the cone
    bool before;                // the side has a point that is closest to it; else that is the lamp itself
};
ConeSide side_of(FreeLamp l, float3 way)
{
    const float ahead = dot(way, l.ahead), beside = sqrt(max(dot(way, way) - ahead * ahead, 0)), sine = sqrt(max(1 - l.cos_cone * l.cos_cone, 0));
    return {l.cos_cone * beside - sine * ahead, l.cos_cone * ahead + sine * beside >= 0};
}
bool cone_touches(FreeLamp l, float3 way, float away, float radius)
{
    if (l.cos_cone < -1 || away <= radius) return true;
    const ConeSide side = side_of(l, way);
    return side.before && side.outside <= radius;
}
bool cone_holds(FreeLamp l, float3 way, float away, float radius)
{
    if (l.cos_cone < -1) return true;
    return away > radius && side_of(l, way).outside <= -radius;
}
// What a lamp counts for in a cell: its light at the place of the cell that is closest to it, and nothing if the cell lies outside its cone. Within
// the cell nothing gets brighter: else a lamp that stands in it would outshine all others by far, also for those who stand at its other end.
float weight_at(float bright, float away, float half_way) { return bright / square(max(away - half_way, 0.5 * half_way)); }
// That says who may be strong somewhere in the cell, and flatters whoever is close. How much light a lamp brings to the cell as a whole is the mean of one by the
// square of the distance: for a ball as large as the cell this is nearly it, from its middle to far away.
float mean_at(float bright, float away, float half_way) { return bright / (away * away + 0.17 * half_way * half_way); }
// book-end: free-weights

// book-begin: free-blocks
[shader("compute")]
[numthreads(64, 1, 1)]
void cs_free_blocks(uint3 id : SV_DispatchThreadID)
{
    const FreeLampsRef f = push.lamps;
    if (id.x >= FREE_LEVELS * FREE_LEVEL / 64) return;
    const uint3 block = uint3(id.x % BLOCKS.x, id.x / BLOCKS.x % BLOCKS.y, id.x / (BLOCKS.x * BLOCKS.y) % BLOCKS.z);
    const uint level = id.x / (BLOCKS.x * BLOCKS.y * BLOCKS.z);
    const float size = free_cell_size(f.grid, level), half_way = HALF_WAY * size;
    const float3 middle = free_corner(f.grid, level) + (float3(block) * 4 + 2) * size;
    const float reach = 1.5 * 1.7320508 * size;         // to the middles of the cells at its corners
    const uint count = min(f.count, MOST_FREE_LAMPS);

    // How strong each lamp is at least, wherever in the block one stands. Eight groups of lamps, and the strongest of each: whoever is weaker than the
    // weakest of these has eight before it. (To find the eighth of all would take a longer loop, and spares hardly anybody.)
    float least[FREE_BEST];
    for (uint i = 0; i < FREE_BEST; ++i) least[i] = 0;
    for (uint i = 0; i < count; ++i) {
        const FreeLamp l = f.lamps[i];
        const float3 way = middle - l.place;
        const float away = length(way);
        if (cone_holds(l, way, away, reach)) least[i % FREE_BEST] = max(least[i % FREE_BEST], weight_at(free_bright(l.light), away + reach, half_way));
    }
    float to_beat = least[0];
    for (uint i = 1; i < FREE_BEST; ++i) to_beat = min(to_beat, least[i]);
    FreeBlock* b = push.blocks + id.x;
    uint kept = 0;
    float others = 0;
    for (uint i = 0; i < count; ++i) {
        const FreeLamp l = f.lamps[i];
        const float3 way = middle - l.place;
        const float away = length(way), bright = free_bright(l.light);
        if (!cone_touches(l, way, away, reach + half_way)) continue;
        const float most = weight_at(bright, push.mistake == kNarrowBlocks ? away : away - reach, half_way);
        if (!(most > 0)) continue;
        if (most >= to_beat) b.lamps[kept++] = i;
        else others += mean_at(bright, away, half_way);
    }
    b.count = kept;
    b.others = others;
}
// book-end: free-blocks

// book-begin: free-cells
[shader("compute")]
[numthreads(64, 1, 1)]
void cs_free_cells(uint3 id : SV_DispatchThreadID)
{
    const FreeLampsRef f = push.lamps;
    const uint number = id.x / 64;
    if (number >= FREE_LEVELS * FREE_LEVEL / 64) return;
    const uint3 block = uint3(number % BLOCKS.x, number / BLOCKS.x % BLOCKS.y, number / (BLOCKS.x * BLOCKS.y) % BLOCKS.z);
    const uint level = number / (BLOCKS.x * BLOCKS.y * BLOCKS.z);
    const uint3 cell = block * 4 + uint3(id.x & 3, id.x >> 2 & 3, id.x >> 4 & 3);
    const float size = free_cell_size(f.grid, level), half_way = HALF_WAY * size;
    const float3 middle = free_corner(f.grid, level) + (float3(cell) + 0.5) * size;

    FreeBlock* b = push.blocks + number;
    uint best[FREE_BEST];
    float weights[FREE_BEST];
    for (uint i = 0; i < FREE_BEST; ++i) {
        best[i] = NO_FREE_LAMP;
        weights[i] = 0;
    }
    float all = b.others;
    for (uint i = 0; i < min(b.count, MOST_FREE_LAMPS); ++i) {
        uint lamp = b.lamps[i];
        const FreeLamp l = f.lamps[lamp];
        const float3 way = middle - l.place;
        const float away = length(way);
        if (!cone_touches(l, way, away, half_way)) continue;
        all += mean_at(free_bright(l.light), away, half_way);
        float weight = weight_at(free_bright(l.light), away, half_way);
        if (weight <= weights[FREE_BEST - 1]) continue;
        for (uint k = 0; k < FREE_BEST; ++k) {
            const float other = weights[k];
            if (weight <= other) continue;
            const uint its = best[k];
            weights[k] = weight;
            best[k] = lamp;
            weight = other;
            lamp = its;
        }
    }

    FreeCell c;
    // From here on the mean counts.
    const bool more = weights[FREE_BEST - 1] > 0;
    float of_best = 0;
    for (uint i = 0; i < FREE_BEST; ++i) {
        if (weights[i] > 0) weights[i] = mean_at(free_bright(f.lamps[best[i]].light), distance(middle, f.lamps[best[i]].place), half_way);
        of_best += weights[i];
    }
    for (uint i = 0; i < FREE_BEST / 2; ++i) c.best[i] = best[2 * i] | best[2 * i + 1] << 16;
    // Chances in 255ths. Whoever is there gets one at least, and so do all others together, wherever there may be some.
    const uint for_others = more ? clamp(uint((1 - of_best / max(all, 1e-30)) * 255), 8, 160) : 0;
    const uint shared = 255 - for_others;
    uint left = shared;
    c.chances[0] = c.chances[1] = 0;
    for (uint k = 0; k < FREE_BEST; ++k) {
        const uint i = FREE_BEST - 1 - k;                   // the strongest comes last and takes what is left: the most
        if (!(weights[i] > 0)) continue;
        const uint its = i == 0 ? left : min(max(uint(weights[i] / max(of_best, 1e-30) * float(shared)), 1), left - i);
        left -= its;
        c.chances[i / 4] |= its << (8 * (i & 3));
    }
    f.cells[free_cell_number(level, cell)] = c;
}
// book-end: free-cells
