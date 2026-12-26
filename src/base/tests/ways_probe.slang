// What way_of (ways.slang) says of a point in the first triangle of the first instance.
import raytrace;
import scene_data;
import ways;

struct Push {
    SceneRef scene;
    WaysRef ways;
    float* told;
};
[[vk::push_constant]] ConstantBuffer<Push> push;

[shader("compute")]
[numthreads(1, 1, 1)]
void cs_ways_probe(uint3 id : SV_DispatchThreadID)
{
    Hit hit = {};
    hit.found = true;
    hit.bary = float2(0.25, 0.5);
    const float3 way = way_of(hit, push.scene, push.ways);
    for (uint i = 0; i < 3; ++i) push.told[i] = way[i];
}
