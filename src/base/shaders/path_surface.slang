// What a path has to know about the place where it hit something, worked out
// in two ways: from an object, its indices and its vertices (surface_at, and surface_in_cone with coarser
// textures), or from triangles in one piece (compact_surface; base/fast_paths.h). Both
// must agree. Whoever imports this binds the texture table as set 0.
module path_surface;

import aged;
import compact;
import pbr;
import rain_data;
import rain_rings;
import raytrace;
import roundness;
import scene_data;
import wet;

public struct PathSurface {
    public Surface surface;
    public float3 position;
    public float3 geometric_normal;    // the triangle's own, on the side the ray came from
    public float3 emission;
    public WetPlace wet;                // only if asked for
    public Leaf leaf;
    public uint instance, triangle;     // where it is, for lifted_for_sun
};

// Puddles are painted into a material as places without roughness. Its mean over
// a quarter of a metre says whether one is close.
WetPlace plain_place(Material m, float3 position, float3 facing)
{
    WetPlace w = {};
    w.position = position;
    w.facing = facing;
    w.porosity = m.porosity;
    w.grain = m.grain;
    return w;
}
WetPlace wet_place(Material m, float2 uv, float density, float3 position, float3 facing, Home home)
{
    WetPlace w;
    w.position = position;
    w.facing = facing;
    w.home = home;
    w.porosity = m.porosity;
    w.grain = m.grain;
    w.smooth_around = m.params.x * sample_level(m.textures.y, uv, cone_level(density - 2, m.more.y, 1)).g;
    w.footprint = 0;
    return w;
}

// book-begin: hit-surface
// The material where a ray hit: the same as surface_of in model.slang, which
// draws the G-buffer, but the corners are blended here and textures are read
// at full resolution. Many jittered samples per pixel do the filtering, and
// filter the light rather than the texture.
// `wet`: what rain_on or rain_on_later will want to know of it.
public static const uint kDry = 0, kWetOnAverage = 1, kWetCloseBy = 2;
public PathSurface surface_at(SceneRef scene, Hit hit, float3 direction, uint wet = kDry)
{
    Cone none = {};
    return surface_in_cone(scene, hit, float3(0), direction, false, none, wet);
}
// With `cones` textures are only as fine as the path is thin; without, `origin` and `cone` do not matter.
public PathSurface surface_in_cone(SceneRef scene, Hit hit, float3 origin, float3 direction, bool cones, inout Cone cone, uint wet)
{
    const Instance instance = load_instance(scene.instances + hit.instance);
    const float3 weights = float3(1 - hit.bary.x - hit.bary.y, hit.bary);
    float3 corners[3];
    float2 corner_uv[3];
    float3 normal = 0, tangent = 0, bitangent = 0;
    float2 uv = 0;
    PathSurface p;
    p.position = 0;
    for (uint i = 0; i < 3; ++i) {
        const Vertex v = load_corner(scene, instance, 3 * hit.triangle + i);
        corners[i] = mul(instance.world, float4(v.position_u.xyz, 1)).xyz;
        p.position += weights[i] * corners[i];
        const TangentFrame f = tangent_frame(instance, v);
        normal += weights[i] * f.normal;
        tangent += weights[i] * f.tangent;
        bitangent += weights[i] * f.bitangent;
        corner_uv[i] = float2(v.position_u.w, v.normal_v.w);
        uv += weights[i] * corner_uv[i];
    }
    const float3 across = cross(corners[1] - corners[0], corners[2] - corners[0]);
    const float length2 = dot(across, across);
    p.geometric_normal = length2 > 0 ? across * ((dot(across, direction) > 0 ? -1 : 1) / sqrt(length2)) : -direction;

    const Material m = load_material(scene.materials + instance.geometry.z);
    float3 n = normalize(normal);
    float density = 0, level = -100;
    if (cones || wet == kWetCloseBy) {
        const float2 u1 = corner_uv[1] - corner_uv[0], u2 = corner_uv[2] - corner_uv[0];
        density = 0.5 * log2(max(abs(u1.x * u2.y - u1.y * u2.x), 1e-20) / max(sqrt(length2), 1e-20));
    }
    if (cones) level = cone_reaches(cone, distance(p.position, origin), density, dot(p.geometric_normal, direction));
    const uint sizes = m.more.y;
    p.wet = {};
    p.wet.porosity = m.porosity;
    if (wet == kWetOnAverage) p.wet = plain_place(m, p.position, hit.front ? n : -n);
    if (wet == kWetCloseBy) {
        const float3 facing = hit.front ? n : -n;
        const uint flags = instance.geometry.w;
        const Home home = (flags & kBends) != 0 ? home_in_texture(uv, density, tangent, bitangent, facing) : (flags & kMoves) != 0 ? home_in_object(instance, p.position) : home_in_world(p.position);
        p.wet = wet_place(m, uv, density, p.position, facing, home);
        if (cones) p.wet.footprint = cone.width;
    }
    if (m.textures.z != 0) {
        float3 t = normal_from_map(sample_level(m.textures.z, uv, cones ? cone_level(level, sizes, 2) : 0).xy);
        t.xy *= m.params.y;
        n = normalize(normalize(tangent) * t.x + normalize(bitangent) * t.y + n * t.z);
    }
    if (!hit.front) n = -n;     // every surface has two sides for light; only the camera looks through some
    n = seen_normal(n, -direction, p.geometric_normal);
    const float4 metal_rough = sample_level(m.textures.y, uv, cones ? cone_level(level, sizes, 1) : 0);
    p.surface.base_color = m.base_color.rgb * sample_level(m.textures.x, uv, cones ? cone_level(level, sizes, 0) : 0).rgb;
    p.surface.metallic = saturate(m.emissive_metallic.a * metal_rough.b);
    p.surface.roughness = saturate(m.params.x * metal_rough.g);
    p.surface.n = n;
    p.surface.finish = m.finish;
    p.leaf = m.leaf;
    p.instance = hit.instance;
    p.triangle = hit.triangle;
    p.emission = m.emissive_metallic.rgb * sample_level(m.more.x, uv, cones ? cone_level(level, sizes, 3) : 0).rgb;
    return p;
}
// book-end: hit-surface

// How much further along its triangle's normal than any other ray the one to the sun starts, metres (roundness.slang). The sun may be seen from there
// although it stands behind the triangle.
public float lifted_for_sun(SceneRef scene, PathSurface p, float3 to_sun, float3 seen_from, uint mistake)
{
    if (!sun_grazes(p.geometric_normal, p.surface.n, to_sun, mistake)) return 0;
    return rise_towards(rise_at(scene, p.instance, p.triangle, p.position, p.geometric_normal, seen_from, mistake), p.geometric_normal, to_sun, mistake);
}

// What the years have made of it, before the rain. surface_at must have been asked for the place (kWetCloseBy).
public void age_on(inout PathSurface p, AgeRef age, uint number, float3 direction) { aged(p.surface, age, number, p.wet); }

// What rain has made of it. footprint: for rings, see ringed in
// rain_rings.slang. wet: whether surface_at was asked for it.
public void rain_on(inout PathSurface p, Rain rain, float3 direction, float footprint, bool wet)
{
    if (wet) {
        wetted(p.surface, rain, p.wet);
        p.surface.n = seen_normal(p.surface.n, -direction, p.geometric_normal);
    }
    if (!(rain.amount > 0)) return;
    p.surface.n = seen_normal(ringed(rain, p.surface.n, p.surface.roughness, p.position, footprint), -direction, p.geometric_normal);
}
// The same for what the real-time paths meet after a bounce: rings are too fine
// for that, and unless it is seen in a mirror, single drops are as well.
static const uint kDryLater = 215;     // deliberate mistake: only what the camera sees is wet
public void rain_on_later(inout PathSurface p, Rain rain, float3 direction, bool in_mirror)
{
    if (rain.mistake == kDryLater) return;
    if (in_mirror) {
        rain.amount = 0;
        rain_on(p, rain, direction, 0, true);
    } else {
        wetted_on_average(p.surface, rain, p.wet.position, p.wet.facing, p.wet.porosity, p.wet.grain);
    }
}

// book-begin: cones
// A path stands for its neighbours too: a cone, not a line. Where the cone is
// wide, a coarse mip level holds the mean of what they would all read.
// (Akenine-Moeller et al., "Improved Shader and Texture Level of Detail Using
// Ray Cones", 2021.)
public struct Cone {
    public float width;         // where the ray starts, in metres; surface_in_cone and compact_surface move it on to the hit
    public float spread;        // how much it grows per metre; add cone_from at each bounce
};
// Goes on to a hit `away` metres from there. Returns the level of a texture of one texel, for cone_level, that is as coarse as the cone is
// wide. density: how finely the texture lies on the triangle; slant: the cosine between the two.
float cone_reaches(inout Cone cone, float away, float density, float slant)
{
    cone.width += cone.spread * away;
    return density + log2(max(cone.width, 1e-9) / max(abs(slant), 0.1));
}

// A direction chosen with density `pdf` stands for a solid angle of about
// 1 / pdf. Claiming all of it would blur away what light depends on; a
// twentieth of its diameter is a cautious guess.
static const float CONE_SHARE = 0.05;

public float cone_from(float pdf)
{
    return CONE_SHARE * 2 / sqrt(kPi * max(pdf, 1e-6));
}
// book-end: cones

// book-begin: compact-hit
// The same as surface_at from one read of 96 bytes, instead of an object,
// three indices and three vertices one after the other. Without `cones`,
// textures are read at full resolution and `cone` is left alone. `shared`:
// there are triangles that several objects share, or that move, and their object has
// to be read after all. `deforms`: some are bent by a skin or the wind; of those only the vertices are right, and nothing is kept here.
public PathSurface compact_surface(SceneRef scene, CompactTriangle* triangles, uint* first_triangles, Hit hit, float3 origin,
                                   float3 direction, bool cones, bool shared, bool deforms, inout Cone cone, uint wet = kDry)
{
    const uint first = first_triangles[hit.instance];
    if (deforms && first == kNoEntries) {
        PathSurface bent = surface_at(scene, hit, direction, wet);
        if (cones) cone.width += cone.spread * distance(bent.position, origin);
        bent.wet.footprint = cones ? cone.width : 0;
        return bent;
    }
    const CompactTriangle triangle = triangles[first + hit.triangle];
    const bool unplaced = shared && triangle.tangents.w != 0;
    const CompactPoint c = compact_point(triangle, hit.bary, unplaced, scene.instances + hit.instance);
    PathSurface p;
    p.position = c.position;
    const float length2 = dot(c.across, c.across);
    p.geometric_normal = length2 > 0 ? c.across * ((dot(c.across, direction) > 0 ? -1 : 1) / sqrt(length2)) : -direction;

    const Material m = load_material(scene.materials + c.material);
    float level = -100;
    if (cones) level = cone_reaches(cone, distance(c.position, origin), c.density, dot(p.geometric_normal, direction));
    const uint sizes = m.more.y;

    float3 n = normalize(c.normal);
    p.wet = {};
    p.wet.porosity = m.porosity;
    if (wet == kWetOnAverage) p.wet = plain_place(m, p.position, hit.front ? n : -n);
    if (wet == kWetCloseBy) {
        const float3 facing = hit.front ? n : -n;
        // Drops lie on a thing that moves, and travel with it. On what stands still they lie anywhere, on each of its copies elsewhere.
        const bool moves = unplaced && (instance_flags(scene, hit.instance) & kMoves) != 0;
        p.wet = wet_place(m, c.uv, c.density, p.position, facing, moves ? home_in_object(load_instance(scene.instances + hit.instance), p.position) : home_in_world(p.position));
        p.wet.footprint = cones ? cone.width : 0;
    }
    if (m.textures.z != 0) {
        float3 t = normal_from_map(sample_level(m.textures.z, c.uv, cone_level(level, sizes, 2)).xy);
        t.xy *= m.params.y;
        n = normalize(normalize(c.tangent) * t.x + normalize(c.bitangent) * t.y + n * t.z);
    }
    if (!hit.front) n = -n;
    n = seen_normal(n, -direction, p.geometric_normal);
    const float4 metal_rough = sample_level(m.textures.y, c.uv, cone_level(level, sizes, 1));
    p.surface.base_color = m.base_color.rgb * sample_level(m.textures.x, c.uv, cone_level(level, sizes, 0)).rgb;
    p.surface.metallic = saturate(m.emissive_metallic.a * metal_rough.b);
    p.surface.roughness = saturate(m.params.x * metal_rough.g);
    p.surface.n = n;
    p.surface.finish = m.finish;
    p.leaf = m.leaf;
    p.instance = hit.instance;
    p.triangle = hit.triangle;
    p.emission = 0;
    if (any(m.emissive_metallic.rgb > 0)) {
        p.emission = m.emissive_metallic.rgb * sample_level(m.more.x, c.uv, cone_level(level, sizes, 3)).rgb;
    }
    return p;
}
// book-end: compact-hit
