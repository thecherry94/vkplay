// Unit vectors as two numbers. The G-buffer and the vertices store their
// normals this way.
module octahedral;

// book-begin: octahedral
// A unit vector as two numbers from -1 to 1: the sphere is pressed onto an
// octahedron, and its lower half folded out around the upper one. Rounded
// here to the steps of a 16-bit image, because the conversion built into the
// GPU may miss the nearest step.
public float2 oct_encode(float3 n)
{
    float2 p = n.xy / (abs(n.x) + abs(n.y) + abs(n.z));
    if (n.z < 0) p = (1 - abs(p.yx)) * select(p >= 0, float2(1), float2(-1));
    return round(p * 32767) / 32767;
}

public float3 oct_decode(float2 p)
{
    float3 n = float3(p, 1 - abs(p.x) - abs(p.y));
    if (n.z < 0) n.xy = (1 - abs(n.yx)) * select(n.xy >= 0, float2(1), float2(-1));
    return normalize(n);
}
// book-end: octahedral
