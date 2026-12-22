// Where a ray towards the sun starts, and where it goes. Shared by the
// lighting pass and the path tracer, which must agree.
module sun_ray;

// book-begin: leaving-a-surface
// How far off a surface a ray leaving it has to start, along the triangle's
// own normal. The point is known only so precisely; started exactly there,
// some rays would hit the very surface they leave. More for points far from
// where they were seen from, and for points far from the origin, where the
// numbers themselves get coarser (5e-7 is about four of the smallest steps a
// 32-bit number can take).
public float leaving_offset(float3 position, float3 seen_from)
{
    const float3 a = max(abs(position), abs(seen_from));
    return 1e-4 + 1e-5 * distance(position, seen_from) + 5e-7 * max(a.x, max(a.y, a.z));
}
// book-end: leaving-a-surface

// book-begin: towards-sun
// Towards a random point of the sun's disc; every part equally likely.
public float3 towards_sun(float3 centre, float tan_radius, float2 u)
{
    const float r = sqrt(u.x) * tan_radius, phi = 2 * 3.14159265 * u.y;
    const float3 side = normalize(cross(centre, abs(centre.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0)));
    return normalize(centre + r * (cos(phi) * side + sin(phi) * cross(centre, side)));
}
// book-end: towards-sun
