// What aged.slang makes of a list of surfaces, for test_ages.
import aged;
import pbr;
import scene_data;
import wet;

struct Asked {
    float4 position_kind;       // w: 0 looked at closely, 1 a thing that moves (`instance`), 2 as a path sees it after a bounce, 3 only how high the ground is
    float4 facing_footprint;
    float4 color_metallic;
    float roughness, porosity;
    uint number, unused;        // of the thing
};
struct Answer {
    float4 color_metallic;
    float4 normal_roughness;
};
struct Probe {
    AgeRef* age;
    Asked* asked;
    Answer* answers;
    StoredInstance* instance;
};
[[vk::push_constant]] ConstantBuffer<Probe> probe;

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_aged(uint3 id : SV_DispatchThreadID)
{
    const uint i = id.y * 1024 + id.x;
    const Asked a = probe.asked[i];
    Surface s;
    s.base_color = a.color_metallic.rgb;
    s.metallic = a.color_metallic.a;
    s.roughness = a.roughness;
    s.n = a.facing_footprint.xyz;
    s.finish = kSkin;
    WetPlace p = {};
    p.position = a.position_kind.xyz;
    p.facing = a.facing_footprint.xyz;
    p.footprint = a.facing_footprint.w;
    p.porosity = a.porosity;
    p.home = home_in_world(p.position);
    if (a.position_kind.w == 1) p.home = home_in_object(load_instance(probe.instance), p.position);
    if (a.position_kind.w == 2) aged_on_average(s, *probe.age, a.number, a.porosity);
    else if (a.position_kind.w == 3) s.base_color = ground_at(*probe.age, probe.age->things[a.number], p.position, p.facing);
    else aged(s, *probe.age, a.number, p);
    probe.answers[i].color_metallic = float4(s.base_color, s.metallic);
    probe.answers[i].normal_roughness = float4(s.n, s.roughness);
}
