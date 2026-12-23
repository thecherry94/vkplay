// A stand-in for shaders/raytrace.slang with which slangc can translate the
// path tracer to C++: rays are followed here, through a tree that
// path_on_cpu.cpp builds, instead of by the hardware. Same names, same rules:
// camera rays pass the backs of one-sided parts, others do not; holes are
// where the texture says; and a ray that meets too many of them gives up.
module raytrace;

import scene_data;

public struct Hit {
    public bool found;
    public uint instance;
    public uint triangle;
    public float2 bary;
    public float t;
    public bool front;
};

// Must match CpuTriangle and CpuNode in path_on_cpu.cpp.
struct CpuTriangle {
    float4 corner;              // w unused
    float4 edge1, edge2;
    uint4 ids;                  // instance, triangle within it, flags of the instance
};
struct CpuNode {
    float4 lo, hi;
    uint4 content;              // x: first triangle or left child, y: number of triangles, 0 = inner; z: right child
};
struct CpuTexture {
    float4* texels;             // linear; the finest level, then each half as large as the one before
    uint4 size;                 // width, height, 1 = nearest texel; wrapping: u + 4 * v, each 0 repeat, 1 mirror, 2 clamp
};
struct CpuScene {
    CpuNode* nodes;
    CpuTriangle* triangles;
    CpuTexture* textures;       // 0 is white
    uint* rays;                 // counts them, unless it is 0
    uint first_traveller;       // instances from this one on leave their place
};
[[vk::binding(9, 9)]] ConstantBuffer<CpuScene> cpu_scene;

int wrap(int x, int size, uint mode)
{
    if (mode == 2) return clamp(x, 0, size - 1);
    const int period = mode == 1 ? 2 * size : size;
    x = ((x % period) + period) % period;
    return x < size ? x : 2 * size - 1 - x;
}

float4 texel(CpuTexture t, int x, int y)
{
    return t.texels[wrap(y, int(t.size.y), t.size.w / 4) * int(t.size.x) + wrap(x, int(t.size.x), t.size.w % 4)];
}

public float4 sample_finest(uint number, float2 uv)
{
    return sample_one(cpu_scene.textures[number], uv);
}

float4 sample_one(CpuTexture t, float2 uv)
{
    if (t.size.z != 0) return texel(t, int(floor(uv.x * t.size.x)), int(floor(uv.y * t.size.y)));
    const float2 at = uv * float2(t.size.xy) - 0.5, cell = floor(at), f = at - cell;
    const int x = int(cell.x), y = int(cell.y);
    return lerp(lerp(texel(t, x, y), texel(t, x + 1, y), f.x), lerp(texel(t, x, y + 1), texel(t, x + 1, y + 1), f.x), f.y);
}

// Between the two nearest mip levels, as the hardware does it.
public float4 sample_level(uint number, float2 uv, float level)
{
    CpuTexture t = cpu_scene.textures[number];
    if (!(level > 0)) return sample_one(t, uv);
    t.size.z = 0;               // "nearest" is for enlarged textures only
    for (uint i = 0; i < min(uint(level), 14) && any(t.size.xy > 1); ++i) t = next_level(t);
    const float4 fine = sample_one(t, uv);
    return any(t.size.xy > 1) ? lerp(fine, sample_one(next_level(t), uv), frac(level)) : fine;
}

CpuTexture next_level(CpuTexture t)
{
    t.texels = t.texels + t.size.x * t.size.y;
    t.size.xy = max(t.size.xy / 2, 1);
    return t;
}

bool solid_at(SceneRef data, uint instance, uint triangle, float2 bary)
{
    const float3 weights = float3(1 - bary.x - bary.y, bary.x, bary.y);
    float2 uv = 0;
    for (uint i = 0; i < 3; ++i) uv += weights[i] * load_uv(data, instance, 3 * triangle + i);
    const Material m = load_material(data.materials + (data.instances[instance].material_flags & 0xffffff));
    return m.base_color.a * sample_finest(m.textures.x, uv).a >= m.params.w;
}

static const uint MAX_CANDIDATES = 4096;    // as in shaders/raytrace.slang
public static const uint kEverything = 0xff, kStayingThings = 4;

Hit search(SceneRef data, float3 origin, float3 direction, float t_min, float t_max, bool as_camera, bool any, out bool gave_up, uint kinds = kEverything)
{
    if (cpu_scene.rays != nullptr) *cpu_scene.rays += 1;
    gave_up = false;
    uint candidates = 0;
    Hit hit = {};
    hit.t = t_max;
    const float3 inverse = 1 / direction;
    uint stack[64];
    uint depth = 1;
    stack[0] = 0;
    while (depth > 0) {
        const CpuNode node = cpu_scene.nodes[stack[--depth]];
        const float3 a = (node.lo.xyz - origin) * inverse, b = (node.hi.xyz - origin) * inverse;
        const float3 enter = min(a, b), leave = max(a, b);
        if (max(max(enter.x, enter.y), max(enter.z, t_min)) > min(min(leave.x, leave.y), min(leave.z, hit.t)) * 1.00001) continue;
        if (node.content.y == 0) {
            if (depth + 2 > 64) continue;
            stack[depth++] = node.content.z;
            stack[depth++] = node.content.x;
            continue;
        }
        for (uint i = 0; i < node.content.y; ++i) {
            const CpuTriangle triangle = cpu_scene.triangles[node.content.x + i];
            // Moeller and Trumbore 1997.
            const float3 p = cross(direction, triangle.edge2.xyz);
            const float determinant = dot(triangle.edge1.xyz, p);
            if (determinant == 0) continue;
            // Facing is that of the mesh, before any mirroring by its transform.
            const bool front = (determinant > 0) != ((triangle.ids.z & 4) != 0);
            const float3 s = origin - triangle.corner.xyz;
            const float u = dot(s, p) / determinant;
            const float3 q = cross(s, triangle.edge1.xyz);
            const float v = dot(direction, q) / determinant, t = dot(triangle.edge2.xyz, q) / determinant;
            if (!(u >= 0 && v >= 0 && u + v <= 1 && t > t_min && t < hit.t)) continue;
            if (kinds == kStayingThings && triangle.ids.x >= cpu_scene.first_traveller) continue;
            // The hardware asks about masked parts, and for the camera about every one.
            if ((as_camera || (triangle.ids.z & 1) != 0) && ++candidates > MAX_CANDIDATES) {
                gave_up = true;
                return {};
            }
            if (as_camera && !front && (triangle.ids.z & 2) == 0) continue;
            if ((triangle.ids.z & 1) != 0 && !solid_at(data, triangle.ids.x, triangle.ids.y, float2(u, v))) continue;
            hit.found = true;
            hit.instance = triangle.ids.x;
            hit.triangle = triangle.ids.y;
            hit.bary = float2(u, v);
            hit.t = t;
            hit.front = front;
            if (any) return hit;
        }
    }
    return hit;
}

public bool ray_blocked_checked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                                float t_min, float t_max, out bool gave_up)
{
    return search(data, origin, direction, t_min, t_max, false, true, gave_up).found || gave_up;
}

public bool ray_blocked_checked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                                float t_min, float t_max, out bool gave_up, out float found_at, out Hit blocker, uint kinds = kEverything)
{
    blocker = search(data, origin, direction, t_min, t_max, false, true, gave_up, kinds);
    found_at = gave_up ? t_max : blocker.t;
    return blocker.found || gave_up;
}

public bool ray_blocked_checked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                                float t_min, float t_max, out bool gave_up, out float found_at)
{
    const Hit hit = search(data, origin, direction, t_min, t_max, false, true, gave_up);
    found_at = gave_up ? t_max : hit.t;
    return hit.found || gave_up;
}

public Hit trace_closest_checked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                                 float t_min, float t_max, out bool gave_up, uint kinds = kEverything)
{
    return search(data, origin, direction, t_min, t_max, false, false, gave_up, kinds);
}

public Hit trace_drawn(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                       float t_min, float t_max, out bool gave_up)
{
    return search(data, origin, direction, t_min, t_max, true, false, gave_up);
}
