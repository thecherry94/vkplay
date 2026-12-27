// The surface that the camera sees in a pixel, and what the G-buffer keeps of it.
// Two ways lead here: model.slang draws every triangle, traced.slang sends one
// ray. From here on they are the same.
module visible_surface;

import aged;
import clear;
import surface_mark;
import gbuffer;
import leaves;
import model_frame;
import motion;
import pbr;
import rain_rings;
import scene_data;
import shore;
import spread;
import water;
import wet;

// book-begin: seen
// Where it is. A rasterizer blends the numbers of the three corners, and takes the
// slopes from the pixels beside this one; a ray has to work both out.
public struct Seen {
    public float3 from_camera;
    public float3 normal, tangent, bitangent;   // in the world
    public float2 uv;
    public float3 plane;                        // the triangle's own normal, on the viewer's side
    public bool front;
    public float2 uv_x, uv_y;                   // how much that changes to the next pixel right, and down,
    public float3 at_x, at_y;                   //   on the plane of the triangle
    public float spread;                        // how much rougher it looks because its normal turns within the pixel: spread_within
};
// n_x, n_y: how the normal turns to the next pixel right, and down. Asked before the textures are read, since then one number has to be remembered meanwhile and not six (tools/measure/live.py): with
// six the view rays took 0.90 instead of 0.65 ms in the open land, on an RTX 3080 (tests remembered_cs_traced_*).
public float spread_within(FrameData* frame, float3 normal, float3 n_x, float3 n_y)
{
    if (!(frame.jitter.w > 0)) return 0;
    const float turns = frame.jitter.w / max(length(normal), 1e-6);
    return spread_added(n_x * turns, n_y * turns);
}
// What its textures show there, each filtered over the pixel.
public struct Texels {
    public float4 base, metal_rough, normal, occlusion, emissive;
    public float smooth_around;                 // roughness a hand's breadth around; only if something is wet
};
// book-end: seen

// How large a piece of the triangle the pixel covers, and how fine the texture lies on it (log2).
float covered(Seen p) { return length(cross(p.at_x, p.at_y)); }
float fineness(Seen p) { return 0.5 * log2(max(abs(p.uv_x.x * p.uv_y.y - p.uv_x.y * p.uv_y.x), 1e-20) / max(covered(p), 1e-20)); }
// The mip level for Texels::smooth_around.
public float level_around(Seen p, Material m) { return cone_level(fineness(p) - 2, m.more.y, 1); }

// book-begin: surface
// `moves`: its object can, and `came` is how far the point has come by itself since the last frame.
// `rained`: there may be wet things, or rings on puddles, `old`: used ones, and `lake`: a shore. A shader that can say no has less to carry.
// `number`: of the object.
public GBufferTargets visible_surface(FrameData* frame, StoredInstance* object, uint number, Material m, Seen p, Texels t, bool moves, float3 came, bool rained, bool old, bool lake)
{
    float3 n = normalize(p.normal);
    const float3 facing = p.front ? n : -n;
    if (m.textures.z != 0) {
        float3 bump = normal_from_map(t.normal.xy);
        bump.xy *= m.params.y;
        n = normalize(normalize(p.tangent) * bump.x + normalize(p.bitangent) * bump.y + n * bump.z);
    }
    if (!p.front) n = -n;   // the back of a sheet that has two sides
    n = seen_normal(n, -normalize(p.from_camera), p.plane);

    Surface s;
    s.base_color = m.base_color.rgb * t.base.rgb;
    s.metallic = saturate(m.emissive_metallic.a * t.metal_rough.b);
    s.roughness = saturate(m.params.x * t.metal_rough.g);
    s.n = n;
    s.finish = m.finish;
    const bool wet = rained && frame.rain.wet > 0, used = old && frame.age.much > 0;
    if (m.finish == kBare && !wet) s.roughness = 1;         // so that nobody takes it for a mirror
    const uint flags = object.material_flags >> 24;
    if ((flags & kClear) != 0) {
        s.base_color = dark_colour(m.base_color.rgb);
        if (frame.pool.x != 0) s.n = seen_normal(waved(frame.water, s.n, p.from_camera + frame.view.camera.xyz, sqrt(covered(p)), frame.options.z), -normalize(p.from_camera), p.plane);
    }
    if ((wet || used) && (flags & kClear) == 0) {
        const float3 world = p.from_camera + frame.view.camera.xyz;
        Home home = home_in_world(world);
        if (moves) {
            const Instance instance = load_instance(object);
            home = (instance.geometry.w & kBends) != 0 ? home_in_texture(p.uv, fineness(p), p.tangent, p.bitangent, facing) : home_in_object(instance, world);
        }
        WetPlace w;
        w.position = world;
        w.facing = facing;
        w.home = home;
        w.porosity = m.porosity;
        w.grain = m.grain;
        w.smooth_around = m.params.x * t.smooth_around;
        w.footprint = sqrt(covered(p));
        if (used) aged(s, frame.age, number, w);
        if (wet) {
            wetted(s, frame.rain, w);
            s.n = seen_normal(s.n, -normalize(p.from_camera), p.plane);
            if (s.finish == kBare) s.roughness = 1;         // no water has got there
        }
    }
    if (lake && (flags & kClear) == 0) shore_on(s, frame.water, p.from_camera + frame.view.camera.xyz, m.porosity, frame.options.z);
    if (rained && frame.rain.amount > 0) {
        const ViewRays view = frame.view;
        const float footprint = level_footprint(p.from_camera, 2 * length(view.down.xyz) / float(view.size.y));
        s.n = seen_normal(ringed(frame.rain, s.n, s.roughness, p.from_camera + view.camera.xyz, footprint), -normalize(p.from_camera), p.plane);
    }
    if (s.finish != kBare) s.roughness = spread_by(s.roughness, p.spread);
    const float occlusion = 1 + m.params.z * (t.occlusion.r - 1);
    const float3 emissive = m.emissive_metallic.rgb * t.emissive.rgb;

    const MotionCamera camera = frame.motion;
    const float2 motion = motion_vector(p.from_camera, where_it_was(p.from_camera, camera, came), camera);
    GBufferTargets o = gbuffer_pack(s, p.plane, occlusion, emissive, motion);
    if ((flags & kClear) != 0) o.light.a = write_mark(kClearBody, material_of(object.material_flags));
    else if (m.leaf.share > 0 || s.finish != kSkin) o.light.a = write_mark(kSkinless, material_of(object.material_flags));
    else if (is_coarse(object.material_flags)) o.light.a = write_mark(kCoarse);
    return o;
}
// book-end: surface
