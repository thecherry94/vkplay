// Asks air_near.slang what it makes of a light behind some air (test_day_sky.cpp).
import air_near;

struct Query { float4 light_metres, direction, answer; };
struct Push {
    AirNear* air;
    Query* queries;
    float4 to_sun;
    uint count, mistake;
};
[[vk::push_constant]] ConstantBuffer<Push> push;

[shader("compute")]
[numthreads(1, 1, 1)]
void ask_air(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= push.count) return;
    Query* q = push.queries + id.x;
    q.answer = float4(behind_air(*push.air, q.light_metres.rgb, q.direction.xyz, q.light_metres.w, push.to_sun.xyz, push.mistake), 1);
}
