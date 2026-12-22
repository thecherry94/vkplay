// STAND-IN, to be replaced by task A's file of the same name: the interface
// of docs/superpowers/plans/2026-12-22-step-4-path-tracer.md with the
// computed sky behind it, sampled evenly over the whole sphere. Reads
// nothing through the pointers.
module environment;

import sky;

public struct EnvironmentRef {
    public float4* texels;
    public float2* rows;
    public float2* columns;
    public uint4 size;
    public float4 params;
};

public float3 environment_light(EnvironmentRef e, float3 direction)
{
    return sky_light(direction, 0);
}

public struct EnvironmentSample {
    public float3 direction;
    public float3 light;
    public float pdf;           // per solid angle
};

public EnvironmentSample environment_sample(EnvironmentRef e, float2 u)
{
    const float z = 1 - 2 * u.x, r = sqrt(max(1 - z * z, 0)), phi = 2 * 3.14159265358979 * u.y;
    EnvironmentSample s;
    s.direction = float3(r * cos(phi), z, r * sin(phi));
    s.light = environment_light(e, s.direction);
    s.pdf = 1 / (4 * 3.14159265358979);
    return s;
}

public float environment_pdf(EnvironmentRef e, float3 direction)
{
    return 1 / (4 * 3.14159265358979);
}
