// Where the point seen in a pixel was in the previous picture. Points are
// given relative to the camera, because differences of world positions lose
// their digits far from the origin.
module motion;

// Must match MotionCamera in base/motion.h.
public struct MotionCamera {
    public float4x4 view_proj;            // for points relative to this frame's camera; no jitter
    public float4x4 previous_view_proj;   // for points relative to the previous frame's camera; no jitter
    public float4 moved;                  // xyz: camera position now minus before
    public uint4 size;                    // xy: the picture in pixels
};

// What a point gets that was behind the camera: far outside the picture, and
// still a number that fits a 16-bit float.
static const float kNowhere = 60000;

// book-begin: motion-vector
// Previous position minus current position in pixels, y down, without
// jitter. `point` is relative to the camera now, `previous_point` the same
// point a frame ago, relative to the camera then. For the sky both are its
// direction: something infinitely far away does not shift when the camera
// moves, only when it turns.
public float2 motion_vector(float3 point, float3 previous_point, MotionCamera m)
{
    const float4 now = mul(m.view_proj, float4(point, 0));
    const float4 before = mul(m.previous_view_proj, float4(previous_point, 0));
    if (!(before.w > 1e-6 * length(previous_point))) return kNowhere;
    const float2 motion = (before.xy / before.w - now.xy / now.w) * 0.5 * float2(m.size.xy);
    return clamp(motion, -kNowhere, kNowhere);
}

// The same point a frame ago. `came`: how far it has come by itself since
// then, in the world; 0 for what stands still. That difference, and not the
// place a frame ago, is what objects bring along (GpuMovement in
// base/model.h): it is small, so it keeps its digits wherever in the world
// the object is.
public float3 where_it_was(float3 from_camera, MotionCamera m, float3 came = 0)
{
    return from_camera + m.moved.xyz - came;
}
// book-end: motion-vector
