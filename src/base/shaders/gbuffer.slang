// The G-buffer: what the rasterizer leaves behind for each pixel, so that
// later passes can light it. Written through gbuffer_pack, read through
// load_surface, and in no other way: how it is stored is nobody else's
// business. The images and their formats: base/gbuffer.h.
module gbuffer;

__exported import octahedral;
import pbr;

// Must match ViewRays in base/gbuffer.h.
public struct ViewRays {
    public float4 camera;       // xyz: position, w: distance of the near plane
    public float4 right;        // The view ray through image position (x, y),
    public float4 down;         //   each from -1 to 1, is
    public float4 forward;      //   forward + x * right + y * down.
    public uint4 size;          // xy: the image in pixels
    public float4 ahead;        // the viewing direction; `forward` unless the picture is jittered
};

// Set 1 of every pass that calls load_surface (gbuffer_push). Binding 5 is
// the HDR image; numbers from 6 on belong to the pass.
[[vk::binding(0, 1)]] Texture2D<float> depth_image;
[[vk::binding(1, 1)]] Texture2D<float4> base_metal_image;
[[vk::binding(2, 1)]] Texture2D<float2> normal_image;
[[vk::binding(3, 1)]] Texture2D<float2> geometric_normal_image;
[[vk::binding(4, 1)]] Texture2D<float2> rough_occlusion_image;

// The visible point of a pixel.
public struct GSurface {
    public Surface surface;
    public float3 position;          // in the world
    public float3 geometric_normal;  // the triangle's own, on the viewer's side
    public float occlusion;
    public bool exists;              // false: nothing there but the sky
};

// book-begin: triangle-normal
// The normal of the triangle being drawn, on the viewer's side. Two steps
// along the triangle, to the next pixel right and down, span its plane.
// `from_camera` is the point minus the camera position, subtracted per
// vertex: differences of world positions would lose their digits far from
// the origin. Asking for the viewer's side directly makes winding, mirroring
// and the projection's Y flip irrelevant.
public float3 triangle_normal(float3 from_camera)
{
    const float3 n = cross(ddx(from_camera), ddy(from_camera));
    const float length2 = dot(n, n);
    if (!(length2 > 0)) return -normalize(from_camera);
    return n * ((dot(n, from_camera) > 0 ? -1 : 1) / sqrt(length2));
}
// book-end: triangle-normal

// Order and formats: kGBufferColorFormats in base/gbuffer.h. A seventh one,
// for things that move, is written by model.slang alone.
public struct GBufferTargets {
    public float4 light : SV_Target0;             // the HDR image: starts with what the surface emits
    public float4 base_metal : SV_Target1;
    public float2 normal : SV_Target2;
    public float2 geometric_normal : SV_Target3;
    public float2 rough_occlusion : SV_Target4;
    public float2 motion : SV_Target5;            // motion_vector in motion.slang
};

public GBufferTargets gbuffer_pack(Surface s, float3 geometric_normal, float occlusion, float3 emission,
                                   float2 motion)
{
    GBufferTargets o;
    o.light = float4(emission, 1);
    o.base_metal = float4(s.base_color, s.metallic);
    o.normal = oct_encode(s.n);
    o.geometric_normal = oct_encode(geometric_normal);
    o.rough_occlusion = float2(s.roughness, occlusion);
    o.motion = motion;
    return o;
}

// The one image that tells a pass for smooth surfaces to leave a pixel alone.
// Where nothing is drawn it says anything: load_surface knows better.
public float roughness_at(uint2 pixel) { return rough_occlusion_image.Load(int3(int2(pixel), 0)).x; }

// For passes that only ask where a surface lies: how far away along the viewing
// direction (0: nothing is there), and the normal of its triangle.
public float distance_at(uint2 pixel, ViewRays view)
{
    const float depth = depth_image.Load(int3(int2(pixel), 0));
    return depth > 0 ? view.camera.w / depth : 0;
}
public float3 normal_at(uint2 pixel) { return oct_decode(normal_image.Load(int3(int2(pixel), 0))); }     // as it is shaded
public float3 geometric_normal_at(uint2 pixel) { return oct_decode(geometric_normal_image.Load(int3(int2(pixel), 0))); }

// book-begin: load-surface
// From the camera through the centre of a pixel. Not a unit vector: it
// advances by 1 along the viewing direction.
public float3 view_ray(uint2 pixel, ViewRays view)
{
    const float2 at = (float2(pixel) + 0.5) / float2(view.size.xy) * 2 - 1;
    return view.forward.xyz + at.x * view.right.xyz + at.y * view.down.xyz;
}

public GSurface load_surface(uint2 pixel, ViewRays view)
{
    const int3 at = int3(int2(pixel), 0);
    GSurface g = {};
    const float depth = depth_image.Load(at);
    if (depth <= 0) return g;

    g.exists = true;
    // depth = near / distance along the viewing direction (base/camera.h).
    g.position = view.camera.xyz + view_ray(pixel, view) * (view.camera.w / depth);
    const float4 base_metal = base_metal_image.Load(at);
    const float2 rough_occlusion = rough_occlusion_image.Load(at);
    g.surface.base_color = base_metal.rgb;
    g.surface.metallic = base_metal.a;
    g.surface.roughness = rough_occlusion.x;
    g.surface.n = oct_decode(normal_image.Load(at));
    g.geometric_normal = oct_decode(geometric_normal_image.Load(at));
    g.occlusion = rough_occlusion.y;
    return g;
}
// book-end: load-surface
