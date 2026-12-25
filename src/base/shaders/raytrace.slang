// Tracing rays through a scene built by base/accel.h. Usable from any
// shader stage. Whoever imports this binds the texture table as set 0.
module raytrace;

import clear;
import glass;
import scene_data;

[[vk::binding(0, 0)]] Sampler2D textures[];

public struct Hit {
    public bool found;
    public uint instance;     // number in SceneRef::instances
    public uint triangle;     // counted within that instance
    public float2 bary;       // weights of the triangle's second and third corner
    public float t;
    public bool front;        // seen from the side the mesh's winding (counter-clockwise) faces
};

// book-begin: alpha-test
// Whether a masked part is solid at this point of a triangle. There are no
// neighbouring pixels to derive a mip level from, so it is given: the finest.
public bool solid_at(SceneRef data, uint instance, uint triangle, float2 bary)
{
    const float3 weights = float3(1 - bary.x - bary.y, bary.x, bary.y);
    float2 uv = 0;
    for (uint i = 0; i < 3; ++i) uv += weights[i] * load_uv(data, instance, 3 * triangle + i);
    const Material m = load_material(data.materials + (data.instances[instance].material_flags & 0xffffff));
    // Rays traced side by side may hit different materials.
    const float alpha = textures[NonUniformResourceIndex(m.textures.x)].SampleLevel(uv, 0).a;
    return m.base_color.a * alpha >= m.params.w;
}
// book-end: alpha-test

// Which things a ray sees: a bit of the instances' masks, as in accel_plan.h.
// Rays that do not ask for panes pass them without a stop, as if there were none.
// Solid things that never leave their place are also kStayingThings.
public static const uint kSolidThings = 1, kPanes = 2, kStayingThings = 4, kClearThings = 8, kEverything = kSolidThings | kPanes | kClearThings;

// book-begin: pane-at
// What a pane does with light that meets this point of it. Not bent by any
// normal map: light that goes on is not, and shares must add up to all.
public Pane pane_at(SceneRef data, uint instance, uint triangle, float2 bary, float3 direction, uint mistake)
{
    StoredInstance* s = data.instances + instance;
    float3 corners[3];
    for (uint i = 0; i < 3; ++i) corners[i] = to_world(s, load_position(data.vertices, s->first_vertex + data.indices[s->first_index + 3 * triangle + i]));
    const float3 across = cross(corners[1] - corners[0], corners[2] - corners[0]);
    const float cosine = abs(dot(across, direction)) / sqrt(max(dot(across, across) * dot(direction, direction), 1e-36));
    const Material m = load_material(data.materials + (s->material_flags & 0xffffff));
    float3 tint = m.base_color.rgb;
    if (m.textures.x != 0) {
        const float3 weights = float3(1 - bary.x - bary.y, bary.x, bary.y);
        float2 uv = 0;
        for (uint i = 0; i < 3; ++i) uv += weights[i] * load_uv(data, instance, 3 * triangle + i);
        tint *= textures[NonUniformResourceIndex(m.textures.x)].SampleLevel(uv, 0).rgb;
    }
    return pane_shares(cosine, -m.emissive_metallic.a, tint, mistake);
}

public bool is_pane(SceneRef data, uint instance) { return (instance_flags(data, instance) & kPane) != 0; }
// book-begin: clear-face-at
// What one face of a clear body does to light that goes straight on, as no light really does: the
// bend is left out, for whoever wants a shadow without looking for the way. It throws back its
// share, and how thick the body is follows from where the faces are: way out minus way in. So the
// faces may come in any order. The logarithm of what is left, because the way to a face
// alone may be far too long for a number.
public float3 clear_face_at(SceneRef data, uint instance, uint triangle, float t, bool front, float3 direction, inout float3 log_left, uint mistake)
{
    StoredInstance* s = data.instances + instance;
    float3 corners[3];
    for (uint i = 0; i < 3; ++i) corners[i] = to_world(s, load_position(data.vertices, s->first_vertex + data.indices[s->first_index + 3 * triangle + i]));
    const float3 across = cross(corners[1] - corners[0], corners[2] - corners[0]);
    const float cosine = abs(dot(across, direction)) / sqrt(max(dot(across, across) * dot(direction, direction), 1e-36));
    const Material m = load_material(data.materials + (s->material_flags & 0xffffff));
    if (mistake != kNoAbsorption) log_left += log(max(m.base_color.rgb, 1e-20)) * (100 * length(direction) * (front ? -t : t));
    return 1 - face_share(cosine, 1 / max(-m.emissive_metallic.a, 1), 0);       // from outside; inside it is the same share
}
// book-end: clear-face-at
public bool is_clear(SceneRef data, uint instance) { return (instance_flags(data, instance) & kClear) != 0; }
// book-end: pane-at

public RayDesc make_ray(float3 origin, float3 direction, float t_min, float t_max)
{
    RayDesc ray;
    ray.Origin = origin;
    ray.Direction = direction;
    ray.TMin = t_min;
    ray.TMax = t_max;
    return ray;
}

// A texture's colour where a ray hit, at full resolution.
public float4 sample_finest(uint number, float2 uv)
{
    return textures[NonUniformResourceIndex(number)].SampleLevel(uv, 0);
}
// Averaged over a wider area: `level` is the mip level, 0 the finest.
public float4 sample_level(uint number, float2 uv, float level)
{
    return textures[NonUniformResourceIndex(number)].SampleLevel(uv, level);
}

// How often one ray may stop at masked parts. Far more than a real scene
// needs; it keeps a mistake from occupying the GPU until the system resets
// the driver. It cannot bound the search among opaque triangles, which
// happens inside the hardware.
public static const uint MAX_CANDIDATES = 4096;

// book-begin: trace
// Is there anything between t_min and t_max? Stops at the first thing found.
// What that is goes to `blocker` and where to `found_at`; something nearer may be in the way too.
// gave_up: MAX_CANDIDATES was reached, and the answer is "blocked", by nothing in particular.
public bool ray_blocked_checked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                                float t_min, float t_max, out bool gave_up, out float found_at, out Hit blocker, uint kinds = kSolidThings)
{
    gave_up = false;
    found_at = t_max;
    blocker = {};
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(scene, RAY_FLAG_NONE, kinds, make_ray(origin, direction, t_min, t_max));
    // Only masked parts stop here to ask; opaque ones are settled by the hardware.
    uint candidates = 0;
    while (q.Proceed()) {
        if (++candidates > MAX_CANDIDATES) {
            gave_up = true;
            q.Abort();
            return true;
        }
        if (q.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE &&
            solid_at(data, q.CandidateInstanceID() + q.CandidateGeometryIndex(), q.CandidatePrimitiveIndex(),
                     q.CandidateTriangleBarycentrics())) {
            q.CommitNonOpaqueTriangleHit();
        }
    }
    if (q.CommittedStatus() == COMMITTED_NOTHING) return false;
    found_at = q.CommittedRayT();
    blocker.found = true;
    blocker.instance = q.CommittedInstanceID() + q.CommittedGeometryIndex();
    blocker.triangle = q.CommittedPrimitiveIndex();
    blocker.bary = q.CommittedTriangleBarycentrics();
    blocker.t = found_at;
    blocker.front = q.CommittedTriangleFrontFace();
    return true;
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

// The nearest hit between t_min and t_max. gave_up: MAX_CANDIDATES was
// reached, and the answer is "nothing found".
public Hit trace_closest_checked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                                 float t_min, float t_max, out bool gave_up, uint kinds = kSolidThings)
{
    gave_up = false;
    Hit hit = {};
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(scene, RAY_FLAG_NONE, kinds, make_ray(origin, direction, t_min, t_max));
    // Only masked parts stop here to ask; opaque ones are settled by the hardware.
    uint candidates = 0;
    while (q.Proceed()) {
        if (++candidates > MAX_CANDIDATES) {
            gave_up = true;
            q.Abort();
            return hit;
        }
        if (q.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE &&
            solid_at(data, q.CandidateInstanceID() + q.CandidateGeometryIndex(), q.CandidatePrimitiveIndex(),
                     q.CandidateTriangleBarycentrics())) {
            q.CommitNonOpaqueTriangleHit();
        }
    }
    if (q.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {
        hit.found = true;
        hit.instance = q.CommittedInstanceID() + q.CommittedGeometryIndex();
        hit.triangle = q.CommittedPrimitiveIndex();
        hit.bary = q.CommittedTriangleBarycentrics();
        hit.t = q.CommittedRayT();
        hit.front = q.CommittedTriangleFrontFace();
    }
    return hit;
}
// book-end: trace

public bool ray_blocked(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                        float t_min, float t_max, uint kinds = kSolidThings)
{
    bool gave_up;
    float found_at;
    Hit blocker;
    return ray_blocked_checked(scene, data, origin, direction, t_min, t_max, gave_up, found_at, blocker, kinds);
}

public Hit trace_closest(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                         float t_min, float t_max)
{
    bool gave_up;
    return trace_closest_checked(scene, data, origin, direction, t_min, t_max, gave_up);
}

// book-begin: light-through
// The share of light that gets from t_max to t_min: 0 if something solid is in
// the way, less than all of it for each pane. In which order those are found
// does not matter, and none is reported twice (accel_plan.cpp). gave_up counts
// rays that met more panes than MAX_PANES, or too many holes; for them all is dark.
// straight: clear bodies let light through as well, without bending it; otherwise they are walls.
public float3 light_through(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                            float t_min, float t_max, uint mistake, inout uint gave_up, bool straight = false, uint kinds = kEverything)
{
    float3 through = 1, log_left = 0;
    uint panes = 0, candidates = 0;
    RayQuery<RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(scene, RAY_FLAG_NONE, kinds, make_ray(origin, direction, t_min, t_max));
    while (q.Proceed()) {
        if (++candidates > MAX_CANDIDATES) {
            ++gave_up;
            q.Abort();
            return 0;
        }
        if (q.CandidateType() != CANDIDATE_NON_OPAQUE_TRIANGLE) continue;
        const uint instance = q.CandidateInstanceID() + q.CandidateGeometryIndex();
        if (is_pane(data, instance) && mistake != kPanesBlock) {
            if (++panes <= MAX_PANES) {
                through *= pane_at(data, instance, q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics(), direction, mistake).passes;
                continue;
            }
            ++gave_up;
            q.CommitNonOpaqueTriangleHit();
        } else if (straight && is_clear(data, instance)) {
            if (++panes <= MAX_FACES) {
                through *= clear_face_at(data, instance, q.CandidatePrimitiveIndex(), q.CandidateTriangleRayT(), q.CandidateTriangleFrontFace(), direction, log_left, mistake);
                continue;
            }
            ++gave_up;
            q.CommitNonOpaqueTriangleHit();
        } else if (solid_at(data, instance, q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics())) {
            q.CommitNonOpaqueTriangleHit();
        }
    }
    return q.CommittedStatus() == COMMITTED_NOTHING ? through * exp(min(log_left, 0)) : float3(0);
}
// book-end: light-through

// book-begin: panes-between
// The panes alone between t_min and t_max: what light passes all of them, and
// which is the nearest. Rays that ask for nothing else never look at a wall.
public struct PanesSeen {
    public float3 passes;       // 1 if there is none
    public float mirrors;       // of the nearest; 0: there is none
    // The same as `passes`, but panes take nothing for what they mirror. For light from
    // everywhere: what a pane keeps out of the sky's light, it throws back of the light on
    // this side. Whoever does not follow that takes it to be just as bright. Also for whoever
    // shows only what the nearest one mirrors: otherwise a box of glass would have black
    // edges, where one looks along its walls.
    public float3 tints;
    public Hit nearest;
};

public PanesSeen panes_between(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                               float t_min, float t_max, uint mistake, inout uint gave_up)
{
    PanesSeen seen = {};
    seen.passes = 1;
    seen.tints = 1;
    seen.nearest.t = t_max;
    uint panes = 0;
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(scene, RAY_FLAG_NONE, kPanes, make_ray(origin, direction, t_min, t_max));
    while (q.Proceed()) {
        if (q.CandidateType() != CANDIDATE_NON_OPAQUE_TRIANGLE) continue;
        if (++panes > MAX_PANES) {
            ++gave_up;
            q.Abort();
            seen.passes = 0;
            seen.tints = 0;
            return seen;
        }
        const uint instance = q.CandidateInstanceID() + q.CandidateGeometryIndex();
        const Pane pane = pane_at(data, instance, q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics(), direction, mistake);
        seen.passes *= pane.passes;
        seen.tints *= pane.tint;
        if (q.CandidateTriangleRayT() >= seen.nearest.t) continue;
        seen.mirrors = pane.mirrors;
        seen.nearest.found = true;
        seen.nearest.instance = instance;
        seen.nearest.triangle = q.CandidatePrimitiveIndex();
        seen.nearest.bary = q.CandidateTriangleBarycentrics();
        seen.nearest.t = q.CandidateTriangleRayT();
        seen.nearest.front = q.CandidateTriangleFrontFace();
    }
    return seen;
}
// book-end: panes-between

// The nearest thing the rasterizer would draw: like trace_closest, but the
// backs of one-sided parts are not there. Decided during the search, because
// models contain triangles twice, front to back in the same place, and after
// a hit on the back one the front one could not be found any more.
// gave_up: as above. The answer is then "nothing found", which is not the
// same as "nothing there": whoever asks must not take it for the sky.
public Hit trace_drawn(RaytracingAccelerationStructure scene, SceneRef data, float3 origin, float3 direction,
                       float t_min, float t_max, out bool gave_up, uint kinds = kSolidThings)
{
    gave_up = false;
    Hit hit = {};
    RayQuery<RAY_FLAG_FORCE_NON_OPAQUE | RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(scene, RAY_FLAG_NONE, kinds, make_ray(origin, direction, t_min, t_max));
    uint candidates = 0;
    while (q.Proceed()) {
        if (++candidates > MAX_CANDIDATES) {
            gave_up = true;
            q.Abort();
            return hit;
        }
        if (q.CandidateType() != CANDIDATE_NON_OPAQUE_TRIANGLE) continue;
        const uint instance = q.CandidateInstanceID() + q.CandidateGeometryIndex();
        const uint flags = instance_flags(data, instance);   // 1 masked, 2 double-sided
        if (!q.CandidateTriangleFrontFace() && (flags & 2) == 0) continue;
        if ((flags & 1) != 0 && !solid_at(data, instance, q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics())) continue;
        q.CommitNonOpaqueTriangleHit();
    }
    if (q.CommittedStatus() == COMMITTED_TRIANGLE_HIT) {
        hit.found = true;
        hit.instance = q.CommittedInstanceID() + q.CommittedGeometryIndex();
        hit.triangle = q.CommittedPrimitiveIndex();
        hit.bary = q.CommittedTriangleBarycentrics();
        hit.t = q.CommittedRayT();
        hit.front = q.CommittedTriangleFrontFace();
    }
    return hit;
}
