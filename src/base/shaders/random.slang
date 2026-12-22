// Random numbers for shaders: many independent, repeatable streams.
module random;

// book-begin: random
public struct Random {
    public uint state;
};

// The generator PCG (O'Neill 2014) in the 32-bit form that Jarzynski and
// Olano ("Hash Functions for GPU Rendering", 2020) found to be the best buy.
uint scramble(uint state)
{
    const uint word = ((state >> ((state >> 28) + 4)) ^ state) * 277803737u;
    return (word >> 22) ^ word;
}

uint step(uint state)
{
    return state * 747796405u + 2891336453u;
}

// The same pixel and sample always start the same stream. Neighbours start
// at unrelated places: each number is scrambled before the next is added.
public Random random_start(uint2 pixel, uint sample)
{
    Random r;
    r.state = scramble(step(pixel.x + scramble(step(pixel.y + scramble(step(sample))))));
    return r;
}

// Evenly spread over [0, 1): 24 bits, as many as a float holds, so that
// rounding can never produce 1.
public float random_next(inout Random r)
{
    r.state = step(r.state);
    return float(scramble(r.state) >> 8) * (1.0 / 16777216.0);
}
// book-end: random
