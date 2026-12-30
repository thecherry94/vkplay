// Fog that thins with height, along one ray. All of it is exact: nothing is
// marched through in steps, so nothing has to be bounded either.
module fog_medium;

static const float kPi = 3.14159265358979;

public struct Medium {
    public float density;       // at height 0: share of light lost per metre
    public float per_metre;     // how fast it thins with height: 1 / FogSettings::height
};

// (1 - exp(-x)) / x for x >= 0. Close to 0 the subtraction would lose its
// digits; there the first terms of the series are as good as exact.
float falling(float x)
{
    return x < 0.01 ? 1 - x * (0.5 - x / 6) : (1 - exp(-x)) / x;
}

// book-begin: optical-depth
// Light that crosses fog of the optical depth x is dimmed to exp(-x). What
// is in the way over `length` metres, from the height y with `climb` metres
// up per metre: the density at the lower end, because looking up and looking
// down through the same fog must give the same, times its mean over the way.
public float optical_depth(Medium m, float y, float climb, float length)
{
    const float lowest = min(y, y + climb * length);
    const float densest = m.density * exp(clamp(-lowest * m.per_metre, -80, 40));
    return min(densest * length * falling(abs(climb) * m.per_metre * length), 1e4);
}

// Share of the light lost per metre at the height y.
public float density_at(Medium m, float y) { return m.density * exp(clamp(-y * m.per_metre, -80, 40)); }

// How much of what lies behind is hidden, and as much of the light arriving
// in the fog is seen instead: 1 - exp(-depth).
public float opacity(float depth)
{
    return depth * falling(depth);
}

// The other way round: the optical depth that hides this much.
public float depth_hiding(float hidden)
{
    return hidden < 0.01 ? hidden * (1 + hidden * (0.5 + hidden / 3)) : -log(1 - min(hidden, 0.9999999));
}

// How far from the lower end of the way this much fog has been crossed. The
// inverse of the above.
float from_lower_end(float densest, float thinning, float depth)
{
    const float x = min(thinning * depth / densest, 0.9999999);
    return depth / densest * (x < 0.01 ? 1 + x * (0.5 + x / 3) : -log(1 - x) / x);
}

// The distance at which `depth` of the `whole` lies behind us.
public float distance_at(Medium m, float y, float climb, float length, float depth, float whole)
{
    const float lowest = min(y, y + climb * length);
    const float densest = m.density * exp(clamp(-lowest * m.per_metre, -80, 40));
    const float thinning = abs(climb) * m.per_metre;
    const float far_part = climb < 0 ? length - from_lower_end(densest, thinning, max(whole - depth, 0))
                                     : from_lower_end(densest, thinning, depth);
    return clamp(far_part, 0, length);
}
// book-end: optical-depth

// book-begin: room
// A hall with air in it: a cylinder, room.w its radius, axis.w half its length. Of a line of sight it keeps what lies inside, from `from` to `to` in metres; false: nothing.
public bool in_room(float4 room, float4 axis, float3 origin, float3 direction, inout float from, inout float to)
{
    const float3 off = origin - room.xyz;
    const float at = dot(off, axis.xyz), way = dot(direction, axis.xyz);
    // Between its two ends.
    if (abs(way) > 1e-6) {
        const float a = (-axis.w - at) / way, b = (axis.w - at) / way;
        from = max(from, min(a, b));
        to = min(to, max(a, b));
    } else if (abs(at) > axis.w) {
        return false;
    }
    // Within its wall.
    const float3 o = off - at * axis.xyz, d = direction - way * axis.xyz;
    const float a = dot(d, d), b = dot(o, d), c = dot(o, o) - room.w * room.w;
    if (a > 1e-9) {
        const float inside = b * b - a * c;
        if (inside <= 0) return false;
        const float root = sqrt(inside);
        from = max(from, (-b - root) / a);
        to = min(to, (-b + root) / a);
    } else if (c > 0) {
        return false;
    }
    return to > from;
}
// book-end: room

// book-begin: phase
// Henyey and Greenstein 1941: the share of light, per solid angle, that is
// turned by an angle with this cosine. Tiny drops send most of it on almost
// as it came: g close to 1.
public float phase(float g, float cosine)
{
    const float d = 1 + g * g - 2 * g * cosine;
    return (1 - g * g) / (4 * kPi * d * sqrt(d));
}

// A direction chosen with exactly this density around `axis`.
public float3 phase_sample(float g, float3 axis, float2 u)
{
    const float s = (1 - g * g) / (1 - g + 2 * g * u.x);
    const float cosine = clamp(abs(g) < 0.001 ? 2 * u.x - 1 : (1 + g * g - s * s) / (2 * g), -1, 1);
    const float around = 2 * kPi * u.y, sine = sqrt(1 - cosine * cosine);
    const float3 side = normalize(cross(axis, abs(axis.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0)));
    return normalize(cosine * axis + sine * (cos(around) * side + sin(around) * cross(axis, side)));
}
// book-end: phase
