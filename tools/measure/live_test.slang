// A shader so small that one can count by hand what it remembers: test_live.py
// does, and compares with live.py.
[[vk::constant_id(0)]] const uint features = 0;
RWStructuredBuffer<float4> data;
RaytracingAccelerationStructure world;

bool blocked(float3 from, float3 way)
{
    RayDesc ray = {from, 0, way, 1};
    RayQuery<RAY_FLAG_NONE> query;
    query.TraceRayInline(world, RAY_FLAG_NONE, 0xff, ray);
    query.Proceed();        // the bytes of a ray are those that are alive here
    return query.CommittedStatus() != COMMITTED_NOTHING;
}

// During the ray: `kept`, 16 bytes. With feature 1 a second one, 32. With
// feature 2 the second is a copy of the first, which costs nothing: 16.
// `unused` never counts.
[shader("compute")]
[numthreads(1, 1, 1)]
void cs_keeps()
{
    const float4 kept = data[0];
    float4 second = 0;
    if ((features & 1) != 0) second = data[1];
    if ((features & 2) != 0) second = kept;
    float4 unused = data[2] * 3;
    unused += kept;
    if (blocked(data[3].xyz, data[4].xyz)) data[5] = kept + second;
}

// The features do not decide here, but a variable does that was made from them:
// with feature 1 `kept` (16 bytes), without it only its first number (4).
struct Way {
    bool all;
};
[shader("compute")]
[numthreads(1, 1, 1)]
void cs_handed_on()
{
    Way way;
    way.all = (features & 1) != 0;
    const float4 kept = data[0];
    const bool hit = blocked(data[3].xyz, data[4].xyz);
    data[5] = hit ? 1 : 2;
    if (way.all) data[6] = kept;
    else data[6] = kept.x;
}

// Two rays. The first has to keep 16 bytes for later, the second 4. Between the
// two, four values of 16 bytes are read before they are multiplied: the most, 16 + 64.
[shader("compute")]
[numthreads(1, 1, 1)]
void cs_two()
{
    const float4 kept = data[0];
    const bool first = blocked(data[3].xyz, data[4].xyz);
    const float4 a = data[5], b = data[6], c = data[7], d = data[8];
    const float sum = dot(a * b * c * d, kept) + (first ? 1 : 2);
    if (blocked(data[3].xyz, data[4].xyz)) data[5] = sum;
}

// A loop: what the next turn needs is alive to its end, `total` (16) and the
// number of the turn (4); `from` (12) does not change, but is asked for in every turn.
[shader("compute")]
[numthreads(1, 1, 1)]
void cs_loop()
{
    const float3 from = data[3].xyz;
    float4 total = 0;
    for (uint i = 0; i < 4; ++i) {
        if (!blocked(from, data[4 + i].xyz)) total += 1;
    }
    data[0] = total;
}
