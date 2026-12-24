// Lets test_water.cpp ask the water's own shader code for numbers.
import clear;
import water;

struct Question {
    float4 at;                  // x, z of a place; or a direction
    float4 to_sun;              // or a normal; w: ratio of the indices
};
struct Answer {
    float4 first, second;
};
struct Push {
    Water* water;
    Question* questions;
    Answer* answers;
    uint count, mistake;
};
[[vk::push_constant]] ConstantBuffer<Push> push;

// first: the slope there and where the sun's light lands, second: what sun_in_water says about a point on the bottom.
[shader("compute")]
[numthreads(64, 1, 1)]
void ask_water(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    const Question q = push.questions[id.x];
    Answer a;
    a.first = float4(water_slope(push.water, q.at.xy, 0, push.mistake), lands(push.water, q.to_sun.xyz, q.at.xy, push.mistake));
    const SunInWater s = sun_in_water(push.water, float3(q.at.x, push.water.level.y, q.at.y), q.to_sun.xyz, push.mistake);
    a.second = float4(s.share, s.direction.y);
    push.answers[id.x] = a;
}

// first: through which place of the surface the sun comes to a point on the bottom, if the picture says so (at.zw: how far aside), and how bright that is.
[shader("compute")]
[numthreads(64, 1, 1)]
void ask_shadow(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    const Question q = push.questions[id.x];
    SunInWater s = sun_in_water(push.water, float3(q.at.x, push.water.level.y, q.at.y), q.to_sun.xyz, push.mistake);
    const float2 still = s.enters.xz;
    Answer a;
    const float bright = with_waves(push.water, s, float4(2, 2 * q.at.zw, 0), push.mistake);
    a.first = float4(s.enters.xz - still, bright, 0);
    a.second = 0;
    push.answers[id.x] = a;
}

// first: how much of the surface is foam: there, a millimetre further along x, and along z.
[shader("compute")]
[numthreads(64, 1, 1)]
void ask_foam(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    const float2 at = push.questions[id.x].at.xy;
    Answer a;
    a.first = float4(foam_at(push.water, at, push.mistake), foam_at(push.water, at + float2(0.001, 0), push.mistake), foam_at(push.water, at + float2(0, 0.001), push.mistake), 0);
    a.second = 0;
    push.answers[id.x] = a;
}

// first: the way on behind a face, and whether there is one; second: x: the share that is thrown back, yzw: what so many metres (at.w) leave of light.
[shader("compute")]
[numthreads(64, 1, 1)]
void ask_face(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    const Question q = push.questions[id.x];
    float3 on;
    const bool passes = bend(q.at.xyz, q.to_sun.xyz, q.to_sun.w, push.mistake, on);
    Answer a;
    a.first = float4(on, passes ? 1 : 0);
    a.second = float4(face_share(-dot(q.at.xyz, q.to_sun.xyz), q.to_sun.w, push.mistake), absorbed(float3(0.99, 0.95, 0.8), q.at.w, push.mistake));
    push.answers[id.x] = a;
}
