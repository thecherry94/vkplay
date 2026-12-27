// The waves of base/wind_waves.h: from their spectrum to maps of slopes, in every frame.
//   cs_wave_rows      turns each wave to where it is now, and adds up along x
//   cs_wave_columns   adds up along z: slopes, as numbers in memory
//   cs_wave_levels    puts them and their squares into a picture, with its first five smaller ones
//   cs_wave_last      the last three
static const uint CELLS = 256, STAGES = 8;

// Must match Push in base/wind_waves.cpp.
struct Push {
    float4* start;              // WaveStart
    float* turns;
    float2* between;
    float2* slopes;
    float clock;
    uint map;                   // cs_wave_levels: which one
    float per_metre[2];         // 2 pi / size of each map
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> levels[9];

float2 times(float2 a, float2 b) { return float2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x); }

// book-begin: transform
// Sum over n of value[n] e^(+2 pi i n k / 256) for all k at once (Stockham's order: what goes in sorted comes out sorted).
// Each of 128 threads takes one pair of numbers in each of eight rounds.
groupshared float2 lane[2][CELLS];
void add_up(uint pair)
{
    uint from = 0;
    for (uint stage = 0; stage < STAGES; ++stage) {
        GroupMemoryBarrierWithGroupSync();
        const uint done = 1u << stage, k = pair & (done - 1);
        const float angle = 3.14159265 * k / done;
        const float2 a = lane[from][pair], b = times(lane[from][pair + CELLS / 2], float2(cos(angle), sin(angle)));
        const uint to = (pair - k) * 2 + k;
        lane[1 - from][to] = a + b;
        lane[1 - from][to + done] = a - b;
        from = 1 - from;
    }
    GroupMemoryBarrierWithGroupSync();          // an even number of rounds: the result is in lane[0]
}
// book-end: transform

// book-begin: wave-now
// The height of a wave now, times i k: that is its slope. Both slopes are real numbers, so they travel together as one complex one.
float2 slopes_of(uint2 cell, uint map)
{
    const uint at = (map * CELLS + cell.y) * CELLS + cell.x;
    const float2 k = float2(int2(cell) - select(cell >= CELLS / 2, int2(CELLS), int2(0))) * push.per_metre[map];
    const float4 start = push.start[at];
    const float angle = push.turns[at] * push.clock;
    const float2 turn = float2(cos(angle), sin(angle));
    const float2 height = times(start.xy, float2(turn.x, -turn.y)) + times(start.zw, turn);
    return times(float2(-k.y, k.x), height);    // (i kx) + i (i kz)
}
// book-end: wave-now

[shader("compute")]
[numthreads(CELLS / 2, 1, 1)]
void cs_wave_rows(uint3 group : SV_GroupID, uint pair : SV_GroupIndex)
{
    for (uint i = 0; i < 2; ++i) lane[0][pair + i * CELLS / 2] = slopes_of(uint2(pair + i * CELLS / 2, group.y), group.z);
    add_up(pair);
    for (uint i = 0; i < 2; ++i) push.between[(group.z * CELLS + group.y) * CELLS + pair + i * CELLS / 2] = lane[0][pair + i * CELLS / 2];
}

[shader("compute")]
[numthreads(CELLS / 2, 1, 1)]
void cs_wave_columns(uint3 group : SV_GroupID, uint pair : SV_GroupIndex)
{
    for (uint i = 0; i < 2; ++i) lane[0][pair + i * CELLS / 2] = push.between[(group.z * CELLS + pair + i * CELLS / 2) * CELLS + group.y];
    add_up(pair);
    for (uint i = 0; i < 2; ++i) push.slopes[(group.z * CELLS + pair + i * CELLS / 2) * CELLS + group.y] = lane[0][pair + i * CELLS / 2];
}

// book-begin: wave-levels
// A group takes 32 x 32 texels and halves them five times, all from its own memory.
groupshared float4 half_size[16][16];
void halve(uint2 id, uint2 group, uint size, uint level)
{
    for (; size > 0; size /= 2, ++level) {
        GroupMemoryBarrierWithGroupSync();
        if (all(id < size)) {
            const float4 mean = 0.25 * (half_size[2 * id.y][2 * id.x] + half_size[2 * id.y][2 * id.x + 1] + half_size[2 * id.y + 1][2 * id.x] + half_size[2 * id.y + 1][2 * id.x + 1]);
            levels[level][group * size + id] = mean;
            // Threads read only what lies behind them or where they stand, but another one may stand there: so all read first, and then write.
            next[id.y][id.x] = mean;
        }
        GroupMemoryBarrierWithGroupSync();
        if (all(id < size)) half_size[id.y][id.x] = next[id.y][id.x];
    }
}
groupshared float4 next[8][8];

[shader("compute")]
[numthreads(16, 16, 1)]
void cs_wave_levels(uint3 group : SV_GroupID, uint3 id : SV_GroupThreadID)
{
    const uint2 corner = 2 * (group.xy * 16 + id.xy);
    float4 sum = 0;
    for (uint i = 0; i < 4; ++i) {
        const uint2 at = corner + uint2(i & 1, i >> 1);
        const float2 slope = push.slopes[(push.map * CELLS + at.y) * CELLS + at.x];
        const float4 both = float4(slope, slope * slope);
        levels[0][at] = both;
        sum += 0.25 * both;
    }
    levels[1][group.xy * 16 + id.xy] = sum;
    half_size[id.y][id.x] = sum;
    halve(id.xy, group.xy, 8, 2);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_wave_last(uint3 id : SV_GroupThreadID)
{
    half_size[id.y][id.x] = levels[5][id.xy];
    halve(id.xy, uint2(0), 4, 6);
}
// book-end: wave-levels
