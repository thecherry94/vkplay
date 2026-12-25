// Shadows of clouds that travel over the land. A map from above says how much of the sun's light gets through the clouds to each place (cs_shade in
// clouds.slang makes it, anew in each frame). Without it the sun is as bright everywhere as it is for the camera.
module cloud_shade;

// Must match CloudShade in base/clouds.h.
public struct CloudShade {
    public float4 light;                // rgb: the sun's as it is where no cloud stands before it; w: 0 = there is no map
    public float4 place;                // xy: where in the world its first texel lies, x and z; z: texels per metre; w: texels to a side
    public float* map;
    public uint2 unused;
};

// book-begin: sunlight-on
public float3 sunlight_on(CloudShade shade, float3 sun_light, float3 at)
{
    if (!(shade.light.w > 0)) return sun_light;
    const float2 p = clamp((at.xz - shade.place.xy) * shade.place.z, 0, shade.place.w - 1.001);
    const uint2 low = uint2(p);
    const float2 part = p - float2(low);
    const uint first = low.y * uint(shade.place.w) + low.x, below = first + uint(shade.place.w);
    return shade.light.rgb * lerp(lerp(shade.map[first], shade.map[first + 1], part.x), lerp(shade.map[below], shade.map[below + 1], part.x), part.y);
}
// Whether it is worth asking.
public bool sun_shines(CloudShade shade, float3 sun_light) { return any((shade.light.w > 0 ? shade.light.rgb : sun_light) > 0); }
// book-end: sunlight-on
