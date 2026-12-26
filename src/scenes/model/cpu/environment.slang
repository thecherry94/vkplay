// A stand-in for shaders/environment.slang for the path tracer on the CPU:
// the computed sky itself, sampled evenly over the whole sphere. Needs no
// tables, and finds the same mean as any other way of sampling the sky.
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

public float4 environment_seen(EnvironmentRef e, float3 ray) { return float4(sky_light(ray, 0), 0); }

public float3 sun_disc(EnvironmentRef e, float3 ray, float4 to_sun, float3 sun_light, float behind) { return 0; }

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
