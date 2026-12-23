// The passes of base/taa.h: taa_core.slang, connected to images.
import taa_core;

[[vk::push_constant]] ConstantBuffer<TaaParams> push;

[[vk::binding(0, 0)]] Texture2D<float4> color_image;
[[vk::binding(1, 0)]] Texture2D<float> depth_image;
[[vk::binding(2, 0)]] Texture2D<float2> motion_image;
[[vk::binding(3, 0)]] Texture2D<float> previous_depth_image;
[[vk::binding(4, 0)]] Texture2D<float4> history_image;
[[vk::binding(5, 0)]] SamplerState history_sampler;
[[vk::binding(6, 0)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> output_image;
[[vk::binding(7, 0)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> new_history;
[[vk::binding(8, 0)]] [[vk::image_format("r32f")]] RWTexture2D<float> kept_depth;
[[vk::binding(9, 0)]] Texture2D<float4> moved_image;     // this one and the next three only if things_move
[[vk::binding(10, 0)]] Texture2D<float3> change_image;   // TaaChange: swings, known. At half the render size
[[vk::binding(11, 0)]] Texture2D<float3> previous_change;
[[vk::binding(12, 0)]] [[vk::image_format("r11f_g11f_b10f")]] RWTexture2D<float3> new_change;

struct Pictures : ITaaPictures {
    float3 color(int2 pixel) { return color_image.Load(int3(pixel, 0)).rgb; }
    float depth(int2 pixel) { return depth_image.Load(int3(pixel, 0)); }
    float2 motion(int2 pixel) { return motion_image.Load(int3(pixel, 0)); }
    float3 came(int2 pixel) { return moved_image.Load(int3(pixel, 0)).xyz; }
    float previous_depth(int2 pixel) { return previous_depth_image.Load(int3(pixel, 0)); }
    float4 history(float2 position) { return history_image.SampleLevel(history_sampler, position / float2(push.size.zw), 0); }
    float known(float2 position) { return change_image.SampleLevel(history_sampler, position / float2(taa_half(push.size.xy)), 0).z; }
    float2 swings(int2 pixel) { return previous_change.Load(int3(pixel, 0)).xy; }
};

// First, and only if something moves: where does the past still hold?
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_compare(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= taa_half(push.size.xy))) return;
    Pictures pictures;
    const TaaChange o = taa_compare(pictures, int2(id.xy), push);
    new_change[id.xy] = float3(o.swings, o.known);      // the last one is kept with fewer bits
}

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_resolve(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= push.size.zw)) return;
    Pictures pictures;
    const TaaPixel o = taa_resolve(pictures, id.xy, push);
    output_image[id.xy] = float4(o.color, 1);
    new_history[id.xy] = float4(o.color, o.weight);
}

// The next frame asks what was visible in this one.
[shader("compute")]
[numthreads(8, 8, 1)]
void cs_keep_depth(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= push.size.xy)) return;
    kept_depth[id.xy] = depth_image.Load(int3(int2(id.xy), 0));
}
