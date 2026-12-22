// Storing numbers in 16-bit images without losing light.
module half_float;

// book-begin: round-to-half
// A 16-bit float keeps 10 of the 23 digits behind the point. Vulkan leaves
// open what becomes of the others; NVIDIA's GPUs cut them off, so that every
// stored number is a little too small. Once, that is 0.03 % and nobody sees
// it. In a mean that is read, changed a little and stored again every frame
// it adds up: with 32 frames to 1.3 %. So whoever keeps such a mean rounds
// first, and then there is nothing left to cut off.
public float4 round_to_half(float4 x)
{
    // Half a step up, then the digits gone. Below 2^-14 all steps are 2^-24.
    const float4 rounded = asfloat((asuint(x) + 0x1000) & 0xffffe000);
    const float4 small = round(x * 16777216) / 16777216;
    return clamp(select(abs(x) < 1.0 / 16384, small, rounded), -65504, 65504);
}
// book-end: round-to-half
