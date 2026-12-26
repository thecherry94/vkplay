// For test_moving_hits: what both ways of looking up a hit make of the same
// one, on an object that moves (path_surface.slang). With `cones` both read their textures as coarsely as a path that has become wide.
import path_surface;
import raytrace;
import scene_data;
import compact;

struct Asked {
    float4 direction;           // w: the distance the ray has come
    float2 bary;
    uint instance, triangle;
    uint front, unused0, unused1, unused2;
};
struct Answer {
    float4 position, geometric_normal, normal, base_color, emission;
    float4 home;                // the place by which drops of rain are laid out (wet.slang)
};
struct HitsPush {
    SceneRef scene;
    CompactTriangle* triangles;
    uint* first_triangles;
    Asked* asked;
    Answer* answers;            // two for each: from the vertices, compact_surface
    uint moves, cones;
};
[[vk::push_constant]] ConstantBuffer<HitsPush> hits;

Answer answer(PathSurface p)
{
    return {float4(p.position, p.surface.metallic), float4(p.geometric_normal, 0), float4(p.surface.n, p.surface.roughness),
            float4(p.surface.base_color, 0), float4(p.emission, 0), float4(p.wet.home.at, p.wet.home.lost ? 1 : 0)};
}

[shader("compute")]
[numthreads(1, 1, 1)]
void cs_hits(uint3 id : SV_DispatchThreadID)
{
    const Asked a = hits.asked[id.x];
    Hit hit = {};
    hit.found = true;
    hit.instance = a.instance;
    hit.triangle = a.triangle;
    hit.bary = a.bary;
    hit.front = a.front != 0;
    Cone cone = {0, 0.01}, other = cone;
    if (hits.cones != 0) hits.answers[2 * id.x] = answer(surface_in_cone(hits.scene, hit, float3(0), a.direction.xyz, true, other, kWetCloseBy));
    else hits.answers[2 * id.x] = answer(surface_at(hits.scene, hit, a.direction.xyz, kWetCloseBy));
    Answer second = answer(compact_surface(hits.scene, hits.triangles, hits.first_triangles, hit, 0, a.direction.xyz,
                                           hits.cones != 0, hits.moves != 0, true, cone, kWetCloseBy));
    // How fine the texture lies: once worked out from the corners in the world, once as the renderer does it.
    // Nothing is kept of what bends.
    const uint first = hits.first_triangles[a.instance];
    if (first != kNoEntries) second.emission.w = compact_point(hits.triangles[first + a.triangle], a.bary, hits.moves != 0, hits.scene.instances + a.instance).density;
    const Instance i = load_instance(hits.scene.instances + a.instance);
    const Vertex v0 = load_corner(hits.scene, i, 3 * a.triangle), v1 = load_corner(hits.scene, i, 3 * a.triangle + 1),
                 v2 = load_corner(hits.scene, i, 3 * a.triangle + 2);
    const float3 p0 = mul(i.world, float4(v0.position_u.xyz, 1)).xyz, e1 = mul(i.world, float4(v1.position_u.xyz, 1)).xyz - p0,
                 e2 = mul(i.world, float4(v2.position_u.xyz, 1)).xyz - p0;
    const float2 t1 = float2(v1.position_u.w - v0.position_u.w, v1.normal_v.w - v0.normal_v.w),
                 t2 = float2(v2.position_u.w - v0.position_u.w, v2.normal_v.w - v0.normal_v.w);
    if (first != kNoEntries) hits.answers[2 * id.x].emission.w = 0.5 * log2(abs(t1.x * t2.y - t1.y * t2.x) / length(cross(e1, e2)));
    hits.answers[2 * id.x + 1] = second;
}
