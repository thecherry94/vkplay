// A stand-in for light from the surroundings until step 4 brings real
// environment images: blue above, pale at the horizon, brownish below.
module sky;

// Light arriving from direction d. `blur` from 0 (sharp) to 1 (an average
// over half the sphere), for surfaces that gather light from a wide angle.
public float3 sky_light(float3 d, float blur)
{
    const float3 zenith = float3(0.22, 0.42, 0.85);
    const float3 horizon = float3(0.80, 0.88, 1.00);
    const float3 ground = float3(0.22, 0.20, 0.17);
    const float width = lerp(0.02, 1.0, blur);
    const float3 above = lerp(horizon, zenith, pow(saturate(d.y), 0.5) * lerp(1.0, 0.7, blur));
    return lerp(ground, above, smoothstep(-width, width, d.y));
}
