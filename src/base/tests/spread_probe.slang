// What spread.slang and the material make of a list of questions, for test_spread.
import pbr;
import spread;

struct Asked {
    float4 n_x, n_y;            // w of n_x: roughness, as painted
    float4 normal, half_way;    // w of half_way: how rough it looks
};
struct Probe {
    Asked* asked;
    float* answers;
};
[[vk::push_constant]] ConstantBuffer<Probe> probe;

[shader("compute")]
[numthreads(8, 8, 1)]
void ask_spread(uint3 id : SV_DispatchThreadID)
{
    const uint i = id.y * 1024 + id.x;
    probe.answers[i] = spread_roughness(probe.asked[i].n_x.w, probe.asked[i].n_x.xyz, probe.asked[i].n_y.xyz);
}

// How much a surface shows of a lamp for which the normal would have to be `half_way`.
[shader("compute")]
[numthreads(8, 8, 1)]
void ask_shine(uint3 id : SV_DispatchThreadID)
{
    const uint i = id.y * 1024 + id.x;
    probe.answers[i] = d_ggx(probe.asked[i].normal.xyz, probe.asked[i].half_way.xyz, ggx_alpha(probe.asked[i].half_way.w));
}
