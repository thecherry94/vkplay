// Lets test_lake.cpp ask the lake's own shader code for numbers.
import environment;
import lake;
import pbr;
import shore;
import water;

struct Question {
    float4 at;                  // xy: x and z of a place; w: which facet is picked
    float4 v;                   // towards the viewer; w: first random number
    float4 to_sun;              // w: second one
    float4 slopes;              // xy: mean, zw: variances, along the wind and across
};
struct Answer {
    float4 light, normal, slope, stone, look, looked;
};
struct Push {
    Water* water;
    Question* questions;
    Answer* answers;
    EnvironmentRef sky;
    uint count, mistake;
};
[[vk::push_constant]] ConstantBuffer<Push, ScalarDataLayout> push;

// light: of the sky in the water, and the share that is thrown back; normal: of what one looks through, and the area seen; slope: of the lake there, x and z, then
// the sun in the water; stone: a wet one, 0.5 bright when it is dry, `at.z` metres above the water.
[shader("compute")]
[numthreads(64, 1, 1)]
void ask_lake(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    const Question q = push.questions[id.x];
    WavesSeen s;
    s.mean = q.slopes.xy;
    s.lost = q.slopes.zw;
    const Mirrored m = mirrored(push.water, s, q.at.xy, q.v.xyz, float2(q.v.w, q.to_sun.w), q.at.w, push.sky, 1);
    Surface stone;
    stone.base_color = float3(0.5, 0.35, 0.2);
    stone.metallic = 0;
    stone.roughness = 0.8;
    stone.n = float3(0, 1, 0);
    stone.finish = kSkin;
    shore_on(stone, push.water, float3(q.at.x, push.water.level.x + q.at.z, q.at.y), 1, push.mistake);
    Answer a;
    a.light = float4(m.light, m.thrown);
    a.normal = float4(m.through, m.seen);
    a.slope = float4(lake_slope(push.water, q.at.xy), glitter(push.water, s, m.seen, q.v.xyz, q.to_sun.xyz), 0);
    a.stone = float4(stone.base_color, stone.roughness);
    const Glance g = glance(push.water, s, q.v.xyz);
    a.look = float4(g.at, g.wide);
    a.looked = float4(g.seen, g.thrown, 0, 0);
    push.answers[id.x] = a;
}
