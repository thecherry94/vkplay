// All that a lake can mirror, sky and shore, as one small picture with coarser levels: for the pass that lays fine waves over the finished picture (lake_after.slang). It looks once where the pass that lights the
// water takes five facets, and it takes that look from here, as blurred as the waves in a pixel are rough.
import environment;
import lake;
import realtime_frame;

[[vk::binding(48, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> levels[6];
[[vk::binding(29, 1)]] ConstantBuffer<RealtimeFrame, ScalarDataLayout> frame;

[[vk::binding(50, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> daylight;     // one texel: what sky and shore bring to a level square metre of water. For the next frame

groupshared float4 half_size[16][16];
groupshared float4 next[8][8];

// A group takes 32 x 32 texels and halves them five times, as cs_wave_levels does.
[shader("compute")]
[numthreads(16, 16, 1)]
void cs_around(uint3 group : SV_GroupID, uint3 thread : SV_GroupThreadID)
{
    const uint2 id = thread.xy, corner = 2 * (group.xy * 16 + id);
    // One thread adds up 64 directions, each standing for as much light as the others (evenly in the square of the sine). The zenith alone would not do: a clear sky is darkest there.
    if (all(group.xy == 0) && all(id == 0)) {
        float3 all_of_it = 0;
        for (uint i = 0; i < 64; ++i) {
            const float up = sqrt((i + 0.5) / 64), turn = 2.3999632 * i, flat = sqrt(1 - up * up);
            all_of_it += far_light(the_lake.shore.xy, float3(flat * cos(turn), up, flat * sin(turn)), frame.paths.environment, frame.paths.sun_light.w);
        }
        daylight[uint2(0)] = float4(all_of_it * (3.14159265 / 64), 1);
    }
    float4 sum = 0;
    for (uint i = 0; i < 4; ++i) {
        const uint2 at = corner + uint2(i & 1, i >> 1);
        const float4 light = float4(far_light(the_lake.shore.xy, direction_around((float2(at) + 0.5) / float2(AROUND_SIZE)), frame.paths.environment, frame.paths.sun_light.w), 1);
        levels[0][at] = light;
        sum += 0.25 * light;
    }
    levels[1][group.xy * 16 + id] = sum;
    half_size[id.y][id.x] = sum;
    uint level = 2;
    for (uint size = 8; size > 0; size /= 2, ++level) {
        GroupMemoryBarrierWithGroupSync();
        if (all(id < size)) {
            const float4 mean = 0.25 * (half_size[2 * id.y][2 * id.x] + half_size[2 * id.y][2 * id.x + 1] + half_size[2 * id.y + 1][2 * id.x] + half_size[2 * id.y + 1][2 * id.x + 1]);
            levels[level][group.xy * size + id] = mean;
            next[id.y][id.x] = mean;            // all read first, and then write
        }
        GroupMemoryBarrierWithGroupSync();
        if (all(id < size)) half_size[id.y][id.x] = next[id.y][id.x];
    }
}
