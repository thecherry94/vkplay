// Random numbers for real-time pictures, which see one path per pixel and are
// filtered afterwards. Independent numbers clump: some neighbourhoods draw
// several similar directions and miss others. These are spread evenly over
// neighbouring pixels and over successive frames, so that averages over
// either come out right sooner. Compared on the CPU by realtime_on_cpu.
module noise_pattern;

// book-begin: pattern
// Position along a curve that visits all 64x64 pixels of a tile, each next to
// the one before (Hilbert 1891): near on the curve means near in the picture.
uint hilbert(uint2 p)
{
    p &= 63;
    uint index = 0;
    for (uint side = 32; side > 0; side >>= 1) {
        const uint x = (p.x & side) != 0 ? 1 : 0, y = (p.y & side) != 0 ? 1 : 0;
        index += side * side * ((3 * x) ^ y);
        if (y == 0) {
            if (x == 1) p = 63 - p;
            p = p.yx;
        }
    }
    return index;
}

// Along the curve each number advances by an irrational step, which never
// clumps, however many are taken (Roberts 2018, "The Unreasonable
// Effectiveness of Quasirandom Sequences"). The steps are the powers of
// g = 1.0970..., the solution of g^8 = g + 1, as 32-bit fractions: seven
// numbers per pixel that together fill all combinations. Whole numbers wrap
// around by themselves and never lose digits.
static const uint kSteps[7] = {
    3915259345u, 3569120481u, 3253582939u, 2965941329u, 2703729437u, 2464699081u, 2246800835u,
};
static const uint kFrameStride = 288;    // steps along the curve from one frame to the next

// Number `which` (0 to 6) of a pixel in a frame, in [0, 1).
public float pattern(uint2 pixel, uint frame, uint which)
{
    const uint index = hilbert(pixel) + kFrameStride * frame;
    return float((index * kSteps[which] + 0x80000000u) >> 8) * (1.0 / 16777216.0);
}
// book-end: pattern
