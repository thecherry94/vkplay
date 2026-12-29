// The G-buffer by one ray per pixel, instead of drawing every triangle that is in
// view, hidden or not. A compute shader that leaves what model.slang and sky_motion.slang
// would have left: the same images, the same depth.
import gbuffer;
import model_frame;
import motion;
import pbr;
import raytrace;
import scene_data;
import space_eyes;
import visible_surface;
import ways;

// Must match Push in gbuffer_rays.cpp.
struct Push {
    FrameData* frame;
    SceneRef scene;
    WaysRef ways;               // all 0 if nothing can move
    uint kinds;                 // of things a ray stops at: kSolidThings and kClearThings, or panes as well
    uint unused;
    SpaceEyes* space;           // what stands in the sky; only with 8 in kinds_of_place
};
[[vk::push_constant]] ConstantBuffer<Push> push;
[[vk::binding(0, 0)]] Sampler2D pictures[];
[[vk::binding(6, 1)]] RaytracingAccelerationStructure world;
// In the order of gbuffer_push_stored. Below 6 lies what gbuffer.slang declares for those who read.
[[vk::binding(7, 1)]] [[vk::image_format("r32f")]] RWTexture2D<float> to_depth;
[[vk::binding(8, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> to_light;
[[vk::binding(9, 1)]] [[vk::image_format("rgba8")]] RWTexture2D<float4> to_base_metal;
[[vk::binding(10, 1)]] [[vk::image_format("rg16_snorm")]] RWTexture2D<float2> to_normal;
[[vk::binding(11, 1)]] [[vk::image_format("rg16_snorm")]] RWTexture2D<float2> to_geometric_normal;
[[vk::binding(12, 1)]] [[vk::image_format("rg8")]] RWTexture2D<float2> to_rough_occlusion;
[[vk::binding(13, 1)]] [[vk::image_format("rg16f")]] RWTexture2D<float2> to_motion;
[[vk::binding(14, 1)]] [[vk::image_format("rgba16f")]] RWTexture2D<float4> to_moved;
[[vk::constant_id(0)]] const uint kinds_of_place = 0;      // as in model.slang, 4: there is bare rock (stone_on), 8: this is space, with bodies in the sky

// Deliberate mistakes (--set break=N).
static const uint kFinestTexels = 364,      // textures are read as finely as they are, however far away
                  kBacksSeen = 365,         // one-sided things are seen from behind
                  kLinearSteps = 942,        // colours are stored as they are, not in steps as the eye sees them
                  kBodiesRest = 1020;       // planets do not come closer

// book-begin: slopes
// The rays through the next pixels, right and down, meet the plane of the triangle
// somewhere: from there come the slopes that a rasterizer has from the pixels beside it.
struct OnTriangle {
    float2 uv, uv_x, uv_y;      // the slopes with the bias for pictures that will be enlarged
    float3 at_x, at_y;
    float3 across;              // at right angles to it
    float2 share_x, share_y;    // how the shares of the second and the third corner change
};
OnTriangle on_triangle(ViewRays view, float3 ray, float3 corners[3], float2 uvs[3], float2 bary)     // corners: from the camera
{
    const float3 e1 = corners[1] - corners[0], e2 = corners[2] - corners[0];
    const float2 u1 = uvs[1] - uvs[0], u2 = uvs[2] - uvs[0];
    OnTriangle o;
    o.across = cross(e1, e2);
    o.uv = uvs[0] + bary.x * u1 + bary.y * u2;
    const float plane = dot(o.across, corners[0]), to_shares = 1 / max(dot(o.across, o.across), 1e-36);
    const float3 here = ray * (plane / dot(o.across, ray));
    const float3 right = ray + view.right.xyz * (2.0 / view.size.x), down = ray + view.down.xyz * (2.0 / view.size.y);
    o.at_x = right * (plane / dot(o.across, right)) - here;
    o.at_y = down * (plane / dot(o.across, down)) - here;
    const float finer = push.frame.options.z == kFinestTexels ? 0 : exp2(push.frame.jitter.z);
    o.uv_x = (dot(cross(o.at_x, e2), o.across) * u1 + dot(cross(e1, o.at_x), o.across) * u2) * (to_shares * finer);
    o.uv_y = (dot(cross(o.at_y, e2), o.across) * u1 + dot(cross(e1, o.at_y), o.across) * u2) * (to_shares * finer);
    o.share_x = float2(dot(cross(o.at_x, e2), o.across), dot(cross(e1, o.at_x), o.across)) * to_shares;
    o.share_y = float2(dot(cross(o.at_y, e2), o.across), dot(cross(e1, o.at_y), o.across)) * to_shares;
    return o;
}
// book-end: slopes

// A corner, from the camera. The same sums as in the vertex shader.
float3 corner_at(StoredInstance* object, float3 position) { return to_world(object, position) - push.frame.view.camera.xyz; }

// Whether a thing with holes is solid here, by the texture as fine as this pixel sees it.
bool solid_here(ViewRays view, float3 ray, uint number, uint triangle, float2 bary)
{
    StoredInstance* object = push.scene.instances + number;
    const uint flags = object.material_flags >> 24;
    if ((flags & kMasked) == 0) return true;
    float3 corners[3];
    float2 uvs[3];
    for (uint i = 0; i < 3; ++i) {
        corners[i] = corner_at(object, load_position(push.scene.vertices, object.first_vertex + push.scene.indices[object.first_index + 3 * triangle + i]));
        uvs[i] = load_uv(push.scene, number, 3 * triangle + i);
    }
    const OnTriangle o = on_triangle(view, ray, corners, uvs, bary);
    const Material m = load_material(push.scene.materials + material_of(object.material_flags));
    return m.base_color.a * pictures[NonUniformResourceIndex(m.textures.x)].SampleGrad(o.uv, o.uv_x, o.uv_y).a >= m.params.w;
}

// book-begin: find-visible
// What the rasterizer would leave in this pixel: the nearest thing whose front is
// turned this way, or that has two sides. The hardware skips the backs of whatever
// has one side only. A mesh with parts of both kinds shows it all of them; where that
// matters, the slower search looks once more (raytrace.slang).
Hit find_visible(ViewRays view, float3 ray)
{
    const uint backs = push.frame.options.z == kBacksSeen ? RAY_FLAG_NONE : RAY_FLAG_CULL_BACK_FACING_TRIANGLES;
    Hit hit = {};
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> q;
    q.TraceRayInline(world, backs, push.kinds, make_ray(view.camera.xyz, ray, view.camera.w, 1e9));
    uint candidates = 0;
    while (q.Proceed()) {
        if (++candidates > MAX_CANDIDATES) {
            q.Abort();
            return hit;
        }
        if (q.CandidateType() == CANDIDATE_NON_OPAQUE_TRIANGLE &&
            solid_here(view, ray, q.CandidateInstanceID() + q.CandidateGeometryIndex(), q.CandidatePrimitiveIndex(), q.CandidateTriangleBarycentrics())) {
            q.CommitNonOpaqueTriangleHit();
        }
    }
    if (q.CommittedStatus() != COMMITTED_TRIANGLE_HIT) return hit;
    hit.found = true;
    hit.instance = q.CommittedInstanceID() + q.CommittedGeometryIndex();
    hit.triangle = q.CommittedPrimitiveIndex();
    hit.bary = q.CommittedTriangleBarycentrics();
    hit.t = q.CommittedRayT();
    hit.front = q.CommittedTriangleFrontFace();
    if (!hit.front && (instance_flags(push.scene, hit.instance) & kDoubleSided) == 0 && backs != RAY_FLAG_NONE) {
        bool gave_up;
        hit = trace_drawn(world, push.scene, view.camera.xyz, ray, view.camera.w, 1e9, gave_up, push.kinds);
    }
    return hit;
}
// book-end: find-visible

// book-begin: stone
// Bare rock without a picture of its own. A rock may be two hundred metres wide or two, and no picture that is wrapped around it would be fine enough on the one and calm enough on the other. So one
// photograph is laid on from three sides, each as far as the surface looks that way, in metres and not in shares of the rock: once with a repetition of a few metres, once of some forty, once of three hundred. It turns
// with the rock, and each rock has another piece of it.
// From far away an eye sees at once that something repeats. So the one of forty metres is gone before forty of its repetitions stand side by side in the picture, and the largest one has taken over.
static const float STONE_FINE = 7.3, STONE_WIDE = 41.0, STONE_VAST = 307.0;     // metres
void stone_on(StoredInstance* object, uint number, Material m, inout Seen p, inout Texels t)
{
    const float4 r0 = object.world[0], r1 = object.world[1], r2 = object.world[2];
    const float3x3 columns = float3x3(float3(r0.x, r1.x, r2.x), float3(r0.y, r1.y, r2.y), float3(r0.z, r1.z, r2.z));
    const float size = max(length(columns[0]), 1e-6);
    const float3x3 back = columns / size;               // from the world into the rock, without its size
    const float3 place = p.from_camera + push.frame.view.camera.xyz - float3(r0.w, r1.w, r2.w);
    const float3 own = float3((number * uint3(97, 57, 131)) & 1023) * 0.37;
    const float3 at = mul(back, place) + own, x = mul(back, p.at_x), y = mul(back, p.at_y);
    float3 n = normalize(mul(back, p.normal));
    float3 share = pow(abs(n), 5);
    share /= share.x + share.y + share.z;
    const float finer = exp2(push.frame.jitter.z);

    float3 bump = 0, colour = 0;
    float2 rough = 0;                                   // occlusion, roughness
    float wide_light = 0, vast_light = 0;
    const float metres = max(length(p.at_x), length(p.at_y)), wide_shows = 1 - smoothstep(0.10, 0.45, metres), fine_shows = 1 - smoothstep(0.12, 0.55, metres);     // of a pixel
    const uint pictures_of[3] = {m.textures.x, m.textures.z, m.textures.y};
    [loop]
    for (uint i = 0; i < 27; ++i) {                     // three scales, three sides, three pictures
        const uint side = (i / 3) % 3, what = i % 3;
        const bool wide = i >= 9, vast = i >= 18;
        if (share[side] < 0.02 || (vast && what == 1 && size < 40)) continue;
        const float per = 1 / (vast ? STONE_VAST : wide ? STONE_WIDE : STONE_FINE), much = share[side];
        const float2 uv = side == 0 ? at.zy : side == 1 ? at.xz : at.xy, dx = side == 0 ? x.zy : side == 1 ? x.xz : x.xy, dy = side == 0 ? y.zy : side == 1 ? y.xz : y.xy;
        const float4 read = pictures[NonUniformResourceIndex(pictures_of[what])].SampleGrad(uv * per, dx * per * finer, dy * per * finer);
        if (what == 0) {
            if (vast) vast_light += much * dot(read.rgb, 1.0 / 3);
            else if (wide) wide_light += much * dot(read.rgb, 1.0 / 3);
            else colour += much * read.rgb;
        } else if (what == 1) {
            const float3 b = normal_from_map(read.xy);
            const float2 tilt = b.xy / max(b.z, 0.2) * (vast ? 1.3 : wide ? 1.5 * wide_shows : 1.0) * much;
            bump += side == 0 ? float3(0, tilt.y, tilt.x) : side == 1 ? float3(tilt.x, 0, tilt.y) : float3(tilt.x, tilt.y, 0);
        } else rough += much * read.rg * (vast ? 0.4 * (1 - wide_shows) : wide ? 0.4 * wide_shows : 0.6);
    }
    n = normalize(n + bump);
    p.normal = mul(n, back);                            // transposed: into the world again
    // The photograph gives light and dark, the material its colour; a little of the photograph's own stays.
    const float mean = 0.135;
    colour = lerp(float3(0.233, 0.146, 0.084), colour, fine_shows);          // the mean of rock_diff.jpg
    const float light = dot(colour, 1.0 / 3);
    t.base = float4(lerp(float3(light), colour, 0.45) / mean * clamp(lerp(1, wide_light / mean, wide_shows), 0.45, 1.9) * clamp(lerp(1, vast_light / mean, 0.7), 0.6, 1.6), 1);
    t.metal_rough = float4(1, lerp(0.72, 1, rough.y), 0, 1);
    t.occlusion = float4(rough.x);
    t.normal = float4(0.5, 0.5, 1, 1);
}
// book-end: stone

// book-begin: traced
// The view ray is as long as one step along the viewing direction. So the way to
// the hit, counted in such rays, is what the depth buffer holds the inverse of.
// moved: how far the point has come by itself, and 1 if its object is one that can move.
GBufferTargets traced(ViewRays view, float3 ray, Hit hit, bool rained, out float4 moved)
{
    StoredInstance* object = push.scene.instances + hit.instance;
    const Instance instance = load_instance(object);
    const float3 weights = float3(1 - hit.bary.x - hit.bary.y, hit.bary);
    float3 corners[3], normals[3];
    float2 uvs[3];
    Seen p = {};
    for (uint i = 0; i < 3; ++i) {
        const Vertex v = load_corner(push.scene, instance, 3 * hit.triangle + i);
        const TangentFrame f = tangent_frame(instance, v);
        corners[i] = corner_at(object, v.position_u.xyz);
        uvs[i] = float2(v.position_u.w, v.normal_v.w);
        normals[i] = f.normal;
        p.normal += weights[i] * f.normal;
        p.tangent += weights[i] * f.tangent;
        p.bitangent += weights[i] * f.bitangent;
    }
    const OnTriangle o = on_triangle(view, ray, corners, uvs, hit.bary);
    p.from_camera = ray * hit.t;
    p.uv = o.uv;
    p.front = hit.front;
    p.uv_x = o.uv_x;
    p.uv_y = o.uv_y;
    p.at_x = o.at_x;
    p.at_y = o.at_y;
    p.spread = spread_within(push.frame, p.normal, o.share_x.x * (normals[1] - normals[0]) + o.share_x.y * (normals[2] - normals[0]),
                             o.share_y.x * (normals[1] - normals[0]) + o.share_y.y * (normals[2] - normals[0]));
    const float length2 = dot(o.across, o.across);
    p.plane = length2 > 0 ? o.across * ((dot(o.across, ray) > 0 ? -1 : 1) / sqrt(length2)) : -normalize(ray);

    // One read in a loop instead of six in a row: pixels side by side may show different
    // materials, and Mesa's driver for the processor (26.3) crashes at the second such read in a pixel shader.
    const Material m = load_material(push.scene.materials + instance.geometry.z);
    const bool wet = rained && push.frame.rain.wet > 0;
    const uint numbers[6] = {m.textures.x, m.textures.y, m.textures.z, m.textures.w, m.more.x, m.textures.y};
    const float around = wet ? exp2(level_around(p, m) - ((m.more.y >> 8) & 0xff) / 16.0) : 0;     // as wide as a texel of that level
    float4 read[6];
    [loop]
    for (uint i = 0; i < (wet ? 6 : 5); ++i) {
        const float2 uv_x = i == 5 ? float2(around, 0) : p.uv_x, uv_y = i == 5 ? float2(0, around) : p.uv_y;
        read[i] = pictures[NonUniformResourceIndex(numbers[i])].SampleGrad(p.uv, uv_x, uv_y);
    }
    Texels t = {read[0], read[1], read[2], read[3], read[4], wet ? read[5].g : 0};
    if ((kinds_of_place & 4) != 0 && m.grain > 0) stone_on(object, hit.instance, m, p, t);
    const bool moves = (instance.geometry.w & (kMoves | kBends)) != 0;
    moved = moves ? float4(way_of(hit, push.scene, push.ways), 1) : float4(0);
    return visible_surface(push.frame, object, hit.instance, m, p, t, moves, moved.xyz, rained, (kinds_of_place & 1) != 0, (kinds_of_place & 2) != 0);
}
// book-end: traced

// book-begin: store
// What the hardware does behind a pixel shader: colours are kept as the eye sees steps, close together where it is dark.
float3 as_srgb(float3 light)
{
    const float3 c = saturate(light);
    return select(c <= 0.0031308, c * 12.92, 1.055 * pow(max(c, 0.0031308), 1 / 2.4) - 0.055);
}
void store(uint2 pixel, GBufferTargets o, float depth)
{
    to_depth[pixel] = depth;
    to_light[pixel] = o.light;
    to_base_metal[pixel] = float4(push.frame.options.z == kLinearSteps ? o.base_metal.rgb : as_srgb(o.base_metal.rgb), o.base_metal.a);
    to_normal[pixel] = o.normal;
    to_geometric_normal[pixel] = o.geometric_normal;
    to_rough_occlusion[pixel] = o.rough_occlusion;
    to_motion[pixel] = o.motion;
}

// Returns what belongs into `moved`. That image is there only where things can move, so nobody else may as much as mention it.
float4 one_pixel(uint2 pixel, bool rained)
{
    if (any(pixel >= push.frame.view.size.xy)) return 0;
    const ViewRays view = push.frame.view;
    const float3 ray = view_ray(pixel, view);
    const Hit hit = find_visible(view, ray);
    float4 moved = 0;
    if (hit.found) {
        store(pixel, traced(view, ray, hit, rained, moved), view.camera.w / hit.t);
    } else {                    // the sky: only how it has moved in the picture is read
        Surface nothing = {};
        nothing.n = float3(0, 1, 0);
        float3 now = ray, before = ray;
        if ((kinds_of_place & 8) != 0 && push.frame.options.z != kBodiesRest) body_motion(push.space, normalize(ray), now, before);
        store(pixel, gbuffer_pack(nothing, float3(0, 1, 0), 0, 0, motion_vector(now, before, push.frame.motion)), 0);
    }
    return moved;
}
// book-end: store

// Dry and wet apart: the mere presence of the code for wet ground takes 0.08 ms of 0.35. And where things can move there is one image more, see model.slang.
[shader("compute")] [numthreads(8, 4, 1)] void cs_traced(uint2 pixel : SV_DispatchThreadID) { one_pixel(pixel, false); }
[shader("compute")] [numthreads(8, 4, 1)] void cs_traced_wet(uint2 pixel : SV_DispatchThreadID) { one_pixel(pixel, true); }
[shader("compute")] [numthreads(8, 4, 1)] void cs_traced_moving(uint2 pixel : SV_DispatchThreadID) { to_moved[pixel] = one_pixel(pixel, false); }
[shader("compute")] [numthreads(8, 4, 1)] void cs_traced_moving_wet(uint2 pixel : SV_DispatchThreadID) { to_moved[pixel] = one_pixel(pixel, true); }
