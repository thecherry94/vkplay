// Runs taa_core.slang on arrays, for test_taa.cpp without a GPU.
import taa_core;

struct Push {
    float4* color;
    float* depth;
    float2* motion;
    float* previous_depth;
    float4* history;
    float4* results;
    uint* faults;           // pixels asked for that do not exist
    float4* came;
    float4* change;         // of this frame: swings, known; at half the render size
    float4* previous_change;
    TaaParams params;
};
[[vk::push_constant]] ConstantBuffer<Push> push;

uint index_of(int2 pixel, uint2 size)
{
    if (any(pixel < 0) || any(pixel >= int2(size))) {
        push.faults[0] += 1;
        return 0;
    }
    return pixel.y * size.x + pixel.x;
}

struct Arrays : ITaaPictures {
    float3 color(int2 pixel) { return push.color[index_of(pixel, push.params.size.xy)].rgb; }
    float depth(int2 pixel) { return push.depth[index_of(pixel, push.params.size.xy)]; }
    float2 motion(int2 pixel) { return push.motion[index_of(pixel, push.params.size.xy)]; }
    float3 came(int2 pixel) { return push.came[index_of(pixel, push.params.size.xy)].xyz; }
    float previous_depth(int2 pixel) { return push.previous_depth[index_of(pixel, push.params.size.xy)]; }
    float known(float2 position)
    {
        const uint2 size = taa_half(push.params.size.xy);
        const float2 corner = floor(position - 0.5), f = position - 0.5 - corner;
        const int2 a = clamp(int2(corner), int2(0), int2(size) - 1), b = clamp(int2(corner) + 1, int2(0), int2(size) - 1);
        return lerp(lerp(push.change[index_of(a, size)].z, push.change[index_of(int2(b.x, a.y), size)].z, f.x),
                    lerp(push.change[index_of(int2(a.x, b.y), size)].z, push.change[index_of(b, size)].z, f.x), f.y);
    }
    float2 swings(int2 pixel) { return push.previous_change[index_of(pixel, taa_half(push.params.size.xy))].xy; }
    float4 history(float2 position)
    {
        const uint2 size = push.params.size.zw;
        const float2 corner = floor(position - 0.5), f = position - 0.5 - corner;
        const int2 a = clamp(int2(corner), int2(0), int2(size) - 1), b = clamp(int2(corner) + 1, int2(0), int2(size) - 1);
        if (any(position < 0) || any(position > float2(size))) push.faults[0] += 1;
        return lerp(lerp(push.history[index_of(a, size)], push.history[index_of(int2(b.x, a.y), size)], f.x),
                    lerp(push.history[index_of(int2(a.x, b.y), size)], push.history[index_of(b, size)], f.x), f.y);
    }
};

[shader("compute")]
[numthreads(8, 8, 1)]
void compare_arrays(uint3 id : SV_DispatchThreadID)
{
    const uint2 size = taa_half(push.params.size.xy);
    if (any(id.xy >= size)) return;
    Arrays arrays;
    const TaaChange o = taa_compare(arrays, int2(id.xy), push.params);
    push.change[id.y * size.x + id.x] = float4(o.swings, o.known, 0);
}

[shader("compute")]
[numthreads(8, 8, 1)]
void resolve_arrays(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= push.params.size.zw)) return;
    Arrays arrays;
    const TaaPixel o = taa_resolve(arrays, id.xy, push.params);
    push.results[id.y * push.params.size.z + id.x] = float4(o.color, o.weight);
}
