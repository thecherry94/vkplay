// A stand-in for shaders/raytrace.slang with which slangc can translate the
// path tracer to C++: rays are followed here, through a tree that
// path_on_cpu.cpp builds, instead of by the hardware. Same names, same rules:
// camera rays pass the backs of one-sided parts, others do not; holes are
// where the texture says; and a ray that meets too many of them gives up.
module raytrace;

import clear;
import glass;
import scene_data;

public static const uint kSolidThings = 1, kPanes = 2, kStayingThings = 4, kClearThings = 8, kEverything = kSolidThings | kPanes | kClearThings;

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

public bool is_pane(SceneRef data, uint instance) { return (instance_flags(data, instance) & kPane) != 0; }
public bool is_clear(SceneRef data, uint instance) { return (instance_flags(data, instance) & kClear) != 0; }

public Pane pane_at(SceneRef data, uint instance, uint triangle, float2 bary, float3 direction, uint mistake)
{
    StoredInstance* s = data.instances + instance;
    float3 corners[3];
    float2 uv = 0;
    const float3 weights = float3(1 - bary.x - bary.y, bary.x, bary.y);
    for (uint i = 0; i < 3; ++i) {
        corners[i] = to_world(s, load_position(data.vertices, s->first_vertex + data.indices[s->first_index + 3 * triangle + i]));
        uv += weights[i] * load_uv(data, instance, 3 * triangle + i);
    }
    const float3 across = cross(corners[1] - corners[0], corners[2] - corners[0]);
    const float cosine = abs(dot(across, direction)) / sqrt(max(dot(across, across) * dot(direction, direction), 1e-36));
    const Material m = load_material(data.materials + (s->material_flags & 0xffffff));
    return pane_shares(cosine, -m.emissive_metallic.a, m.base_color.rgb * sample_finest(m.textures.x, uv).rgb, mistake);
}

// What light_through and panes_between ask of a search: panes are counted and
// passed.
struct Passing {
    bool asked;
    float3 through;
    uint panes, mistake;
    float mirrors;              // of the nearest pane
    float3 tints;
    Hit nearest;
    bool straight;              // light goes straight through clear bodies
    float3 log_left;            // of their thickness, see clear_face_at in shaders/raytrace.slang
};

float3 clear_face_at(SceneRef data, uint instance, uint triangle, float t, bool front, float3 direction, inout float3 log_left, uint mistake)
{
    StoredInstance* s = data.instances + instance;
    float3 corners[3];
    for (uint i = 0; i < 3; ++i) corners[i] = to_world(s, load_position(data.vertices, s->first_vertex + data.indices[s->first_index + 3 * triangle + i]));
    const float3 across = cross(corners[1] - corners[0], corners[2] - corners[0]);
    const float cosine = abs(dot(across, direction)) / sqrt(max(dot(across, across) * dot(direction, direction), 1e-36));
    const Material m = load_material(data.materials + (s->material_flags & 0xffffff));
    if (mistake != kNoAbsorption) log_left += log(max(m.base_color.rgb, 1e-20)) * (100 * length(direction) * (front ? -t : t));
    return 1 - face_share(cosine, 1 / max(-m.emissive_metallic.a, 1), 0);
}

Hit search(SceneRef data, float3 origin, float3 direction, float t_min, float t_max, bool as_camera, bool any, uint kinds, inout Passing passing, out bool gave_up)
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
            const bool pane = (triangle.ids.z & kPane) != 0;
            const uint kind = pane ? kPanes : (triangle.ids.z & kClear) != 0 ? kClearThings : triangle.ids.x >= cpu_scene.first_traveller ? kSolidThings : kSolidThings | kStayingThings;
            if ((kinds & kind) == 0) continue;
            if (pane && passing.asked && passing.mistake != kPanesBlock) {
                if (++passing.panes > MAX_PANES) {
                    gave_up = true;
                    return {};
                }
                const Pane shares = pane_at(data, triangle.ids.x, triangle.ids.y, float2(u, v), direction, passing.mistake);
                passing.through *= shares.passes;
                passing.tints *= shares.tint;
                if (!passing.nearest.found || t < passing.nearest.t) {
                    passing.mirrors = shares.mirrors;
                    passing.nearest = {true, triangle.ids.x, triangle.ids.y, float2(u, v), t, front};
                }
                continue;
            }
            if (passing.straight && (triangle.ids.z & kClear) != 0) {
                if (++passing.panes > MAX_FACES) {
                    gave_up = true;
                    return {};
                }
                passing.through *= clear_face_at(data, triangle.ids.x, triangle.ids.y, t, front, direction, passing.log_left, passing.mistake);
                continue;
            }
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

public float3 light_through(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                            float t_min, float t_max, uint mistake, inout uint gave_up, bool straight = false, uint kinds = kEverything)
{
    Passing passing = {true, float3(1), 0, mistake, 0, float3(1), {}, straight, float3(0)};
    bool too_many;
    const bool found = search(data, origin, direction, t_min, t_max, false, true, kinds, passing, too_many).found;
    gave_up += too_many ? 1 : 0;
    return found || too_many ? float3(0) : passing.through * exp(min(passing.log_left, 0));
}

public struct PanesSeen {
    public float3 passes;
    public float mirrors;
    public float3 tints;
    public Hit nearest;
};

public PanesSeen panes_between(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                               float t_min, float t_max, uint mistake, inout uint gave_up)
{
    Passing passing = {true, float3(1), 0, mistake == kPanesBlock ? 0 : mistake, 0, float3(1)};
    bool too_many;
    search(data, origin, direction, t_min, t_max, false, false, kPanes, passing, too_many);
    gave_up += too_many ? 1 : 0;
    if (too_many) return {float3(0), 0, float3(0), {}};
    return {passing.through, passing.mirrors, passing.tints, passing.nearest};
}

public bool ray_blocked_checked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                                float t_min, float t_max, out bool gave_up, out float found_at, out Hit blocker, uint kinds = kSolidThings)
{
    Passing passing = {};
    blocker = search(data, origin, direction, t_min, t_max, false, true, kinds, passing, gave_up);
    found_at = gave_up ? t_max : blocker.t;
    return blocker.found || gave_up;
}

public bool ray_blocked_checked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                                float t_min, float t_max, out bool gave_up, out float found_at)
{
    Hit blocker;
    return ray_blocked_checked(scene, data, origin, direction, t_min, t_max, gave_up, found_at, blocker);
}

public bool ray_blocked_checked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                                float t_min, float t_max, out bool gave_up)
{
    float found_at;
    return ray_blocked_checked(scene, data, origin, direction, t_min, t_max, gave_up, found_at);
}

public Hit trace_closest_checked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                                 float t_min, float t_max, out bool gave_up, uint kinds = kSolidThings)
{
    Passing passing = {};
    return search(data, origin, direction, t_min, t_max, false, false, kinds, passing, gave_up);
}

public Hit trace_drawn(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                       float t_min, float t_max, out bool gave_up, uint kinds = kSolidThings)
{
    Passing passing = {};
    return search(data, origin, direction, t_min, t_max, true, false, kinds, passing, gave_up);
}
