// What wet.slang makes of a list of surfaces, for test_wet.
import pbr;
import rain_data;
import scene_data;
import wet;

struct Asked {
    float4 position_kind;       // w: 0 a thing that stands still, 1 one that moves (`instance`), 2 one that bends; 3: as a path sees it after a bounce
    float4 facing_footprint;
    float4 color_metallic;
    float4 rough_porosity_grain_around;
    float4 uv_density;          // xy: texture coordinates, z: log2 of how many there are per metre
    float4 tangent, bitangent;  // tangent.w: 1 if it has no skin that mirrors
};
struct Answer {
    float4 color_metallic;
    float4 normal_roughness;
    float4 bare;                // x: 1 if it has none now
};
struct Probe {
    Rain* rain;
    Asked* asked;
    Answer* answers;
    StoredInstance* instance;
};
[[vk::push_constant]] ConstantBuffer<Probe> probe;

[shader("compute")]
[numthreads(8, 8, 1)]
void cs_wet(uint3 id : SV_DispatchThreadID)
{
    const uint i = id.y * 1024 + id.x;
    const Asked a = probe.asked[i];
    Surface s;
    s.base_color = a.color_metallic.rgb;
    s.metallic = a.color_metallic.a;
    s.roughness = a.rough_porosity_grain_around.x;
    s.n = a.facing_footprint.xyz;
    s.finish = a.tangent.w == 1 ? kBare : kSkin;
    WetPlace p;
    p.position = a.position_kind.xyz;
    p.facing = a.facing_footprint.xyz;
    p.footprint = a.facing_footprint.w;
    p.porosity = a.rough_porosity_grain_around.y;
    p.grain = a.rough_porosity_grain_around.z;
    p.smooth_around = a.rough_porosity_grain_around.w;
    p.home = home_in_world(p.position);
    if (a.position_kind.w == 1) p.home = home_in_object(load_instance(probe.instance), p.position);
    if (a.position_kind.w == 2) p.home = home_in_texture(a.uv_density.xy, a.uv_density.z, a.tangent.xyz, a.bitangent.xyz, p.facing);
    if (a.position_kind.w == 3) wetted_on_average(s, *probe.rain, p.position, p.facing, p.porosity, p.grain);
    else if (probe.rain->wet > 0) wetted(s, *probe.rain, p);
    probe.answers[i].color_metallic = float4(s.base_color, s.metallic);
    probe.answers[i].normal_roughness = float4(s.n, s.roughness);
    probe.answers[i].bare = float4(s.finish == kBare ? 1 : 0, 0, 0, 0);
}
