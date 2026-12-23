// A memory for light: a hash table over the world whose cells keep the light
// that small pieces of surface send back. Many paths write into it and all
// read from it, so a path may stop at a surface where others have been.
// Filled by cachefill.slang, driven by base/radiance_cache.h.
//
// For a path tracer that wants to read it: call cache_ends_path at every
// surface but the first. For one that wants to write: cache_add.
//
// Nothing read from the table is ever used as an address. A place in it
// follows from the hash of a position and the size the CPU states, so even
// damaged contents can only give wrong light. Every loop runs CACHE_BUCKET
// times at most.
module radiance_cache;

import pbr;

public static const uint CACHE_BUCKET = 8;              // kCacheBucket in radiance_cache.h
static const uint CACHE_NOWHERE = 0xffffffff;
static const uint CACHE_LEVELS = 16;                    // sizes of cells, each twice the one before

// Light is added up in whole numbers, because every GPU can add those from
// many threads at once. Together the three limits stay below 2^32:
// 4000 samples of 256 * 4096 steps, and one step each for rounding.
static const float CACHE_STEPS = 4096;                  // per unit of light
static const float CACHE_MOST_LIGHT = 256;              // of one sample; more is cut off
static const uint CACHE_MOST_SAMPLES = 4000;            // per cell and frame; more are left out
static const float CACHE_FORGOTTEN = 0.1;               // a cell with fewer samples left is given back

// Deliberate mistakes (--set break=N), to prove that the tests notice them.
// None changes which memory is touched.
public static const uint kCacheGlow = 260, kCacheNoNormal = 261, kCacheNoLimit = 262, kCacheNoRules = 263, kCacheNoAtomics = 264,
                         kCacheGlowLost = 265;

// Must match CacheCounters in radiance_cache.cpp.
public struct CacheCounters {
    public uint filled;         // cells in use after this frame
    public uint refused;        // samples for which no cell was free
};
// Must match CacheFrame in radiance_cache.h.
public struct CacheFrame {
    public uint* keys;          // per cell: which piece of surface it belongs to; 0: free
    public uint* sums;          // per cell four: this frame's red, green and blue in steps, and the number of samples
    public float4* light;       // per cell: the mean, and how many samples it rests on
    public CacheCounters* counters;
    public float4 camera;       // xyz: where it stands; w: side of a cell per metre of distance
    public float4 rules;        // x: side of the smallest cell, y: share of the older samples kept per frame,
                                // z: samples a cell needs before it is read, w: roughness a surface needs
    public uint4 options;       // buckets - 1 (a power of two less 1), deliberate mistake, number of the frame
};

// ---- Atomics -----------------------------------------------------------------
// On the CPU slangc knows none; tests/cpu_atomics.h has them.

public uint cache_atomic_add(uint* where, uint amount)
{
    __target_switch
    {
    case cpp: __intrinsic_asm "shader_atomic_add($0, $1)";
    default:
        uint before;
        InterlockedAdd(*where, amount, before);
        return before;
    }
}

// Writes `value` if there was 0; returns what was there.
uint cache_atomic_claim(uint* where, uint value)
{
    __target_switch
    {
    case cpp: __intrinsic_asm "shader_atomic_claim($0, $1)";
    default:
        uint before;
        InterlockedCompareExchange(*where, 0, value, before);
        return before;
    }
}

// ---- Which cell ----------------------------------------------------------------

// book-begin: cell
struct CacheCell {
    uint bucket;
    uint key;
};

// Cells are cubes. Further from the camera they are larger, in powers of two.
public float cache_cell_size(CacheFrame* c, float3 position)
{
    const float wanted = distance(position, c->camera.xyz) * c->camera.w / c->rules.x;
    return c->rules.x * float(1u << uint(clamp(log2(max(wanted, 1)), 0, CACHE_LEVELS - 1)));
}

// Four numbers mixed until every bit depends on all of them (pcg4d, from
// Jarzynski and Olano, "Hash Functions for GPU Rendering", 2020).
uint4 mix(uint4 v)
{
    v = v * 1664525u + 1013904223u;
    for (uint i = 0; i < 2; ++i) {
        v.x += v.y * v.w;
        v.y += v.z * v.x;
        v.z += v.x * v.y;
        v.w += v.y * v.z;
        if (i == 0) v ^= v >> 16;
    }
    return v;
}

// A cell holds one side of a wall only: the axis closest to the normal, and
// which way along it, are part of the name. Of the 128 mixed bits some choose
// the bucket and 32 others are the key, so that two cells that share both by
// chance are not to be expected.
CacheCell cache_cell(CacheFrame* c, float3 position, float3 normal)
{
    const float size = cache_cell_size(c, position);
    // Walls like to stand at round numbers. Shifted by an odd fraction, the
    // borders between cells do not, and rounding cannot split a wall in two.
    const int3 at = int3(clamp(floor(position / size + float3(0.382, 0.414, 0.351)), -1e9, 1e9));
    const float3 a = abs(normal);
    const uint axis = a.x > a.y ? (a.x > a.z ? 0 : 2) : (a.y > a.z ? 1 : 2);
    const bool backwards = (axis == 0 ? normal.x : axis == 1 ? normal.y : normal.z) < 0;
    uint side = 2 * axis + (backwards ? 1 : 0);
    if (c->options.y == kCacheNoNormal) side = 0;
    const uint4 mixed = mix(uint4(uint3(at), 8 * uint(log2(size / c->rules.x) + 0.5) + side));
    CacheCell cell;
    cell.bucket = mixed.x & c->options.x;
    cell.key = max(mixed.y, 1);
    return cell;
}
// book-end: cell

// book-begin: search
// A cell may lie in any of the 8 places of its bucket, 32 bytes of keys side
// by side. All are looked at, because places in the middle become free.
uint cache_find(CacheFrame* c, CacheCell cell)
{
    for (uint i = 0; i < CACHE_BUCKET; ++i) {
        const uint place = cell.bucket * CACHE_BUCKET + i;
        if (c->keys[place] == cell.key) return place;
    }
    return CACHE_NOWHERE;
}

// The same, and if it is not there takes the first free place. Many threads
// may want the same cell at once: only one finds the 0, and the others get to
// see its key at the same place, since all try the places in the same order.
uint cache_claim(CacheFrame* c, CacheCell cell)
{
    const uint found = cache_find(c, cell);
    if (found != CACHE_NOWHERE) return found;
    for (uint i = 0; i < CACHE_BUCKET; ++i) {
        const uint place = cell.bucket * CACHE_BUCKET + i;
        const uint before = cache_atomic_claim(c->keys + place, cell.key);
        if (before == 0 || before == cell.key) return place;
    }
    return CACHE_NOWHERE;
}
// book-end: search

// ---- Light in and out ------------------------------------------------------------

// Not a plain number? By its bits, see `broken` in pathtrace.slang.
bool cache_broken(float4 x)
{
    return any((asuint(x) & 0x7f800000) == 0x7f800000);
}

// book-begin: reflectance
// How much of evenly arriving light the surface returns towards v. Cells keep
// light divided by this: what a white wall there would send back. A pattern
// on the wall stays sharp however large the cell.
float3 cache_reflectance(Surface s, float3 v)
{
    const float nv = saturate(dot(s.n, v));
    const float enters = 1 - f_schlick(float3(kDielectricF0), nv).x;
    const float3 all = f_schlick(surface_f0(s), nv) + s.base_color * ((1 - s.metallic) * enters) + multiple_scattering_albedo(s, nv);
    return max(all, 0.01);
}
// book-end: reflectance

// A mirror sends something else in every direction; one mean says nothing.
public bool cache_suits(CacheFrame* c, Surface s)
{
    return s.roughness >= c->rules.w;
}

// book-begin: add
// Light that the surface sends towards v, WITHOUT its own glow: whoever meets
// a glowing surface adds the glow itself, so it would count twice. normal: the
// triangle's own, on the side of v. u: a random number for rounding.
public void cache_add(CacheFrame* c, Surface s, float3 v, float3 position, float3 normal, float3 light, float u)
{
    if (!cache_suits(c, s) || cache_broken(float4(light, 0))) return;
    const uint place = cache_claim(c, cache_cell(c, position, normal));
    if (place == CACHE_NOWHERE) {
        cache_atomic_add(&c->counters->refused, 1);
        return;
    }
    // Rounded up or down by chance: plain rounding would lose what is darker
    // than half a step.
    const uint3 steps = uint3(clamp(light / cache_reflectance(s, v), 0, CACHE_MOST_LIGHT) * CACHE_STEPS + u);
    uint* sum = c->sums + 4 * place;
    if (c->options.y == kCacheNoAtomics) {
        for (uint i = 0; i < 3; ++i) sum[i] = sum[i] + steps[i];
        sum[3] = sum[3] + 1;
        return;
    }
    if (cache_atomic_add(sum + 3, 1) >= CACHE_MOST_SAMPLES) return;
    for (uint i = 0; i < 3; ++i) cache_atomic_add(sum + i, steps[i]);
}
// book-end: add

// book-begin: resolve
// Once per frame, for each bucket: this frame's samples join the older ones.
// Those count a little less in every frame. That limits how long old light
// stays, and one number decides everything: how many samples a cell still
// rests on. Too few, and it is not read; next to none, and it is free again.
// Returns how many cells of the bucket are in use.
public uint cache_resolve(CacheFrame* c, uint bucket)
{
    uint used = 0;
    if (bucket > c->options.x) return 0;
    for (uint i = 0; i < CACHE_BUCKET; ++i) {
        const uint place = bucket * CACHE_BUCKET + i;
        if (c->keys[place] == 0) continue;
        uint* sum = c->sums + 4 * place;
        const uint fresh = min(sum[3], CACHE_MOST_SAMPLES);
        float4 old = c->light[place];
        if (cache_broken(old) || !(old.w > 0)) old = 0;
        const float kept = c->options.y == kCacheNoLimit ? old.w : old.w * c->rules.y;
        const float all = kept + fresh;
        if (all < CACHE_FORGOTTEN) {
            c->light[place] = 0;
            c->keys[place] = 0;
        } else {
            c->light[place] = float4((old.rgb * kept + float3(sum[0], sum[1], sum[2]) / CACHE_STEPS) / all, all);
            ++used;
        }
        if (fresh > 0) {
            for (uint k = 0; k < 4; ++k) sum[k] = 0;
        }
    }
    return used;
}
// book-end: resolve

// The light a surface sends towards v, as cache_add took it. False: not known,
// or from fewer than `least` samples.
public bool cache_read(CacheFrame* c, Surface s, float3 v, float3 position, float3 normal, float least, out float3 light)
{
    light = 0;
    const uint place = cache_find(c, cache_cell(c, position, normal));
    if (place == CACHE_NOWHERE) return false;
    const float4 known = c->light[place];
    if (cache_broken(known) || !(known.w >= least)) return false;
    light = known.rgb * cache_reflectance(s, v);
    return true;
}

// book-begin: ends-path
// May a path end here, at a surface that a bounce has found? `travelled` is
// how far it came, `pdf` the probability per solid angle with which the bounce
// chose the direction. If true, `light` is all that the path would still have
// brought from here on average, apart from the surface's own glow.
//
// Not if it came from closer than a cell: then the cell may reach to where it
// came from, around a corner or through a thin wall. And not if the bounce was
// so sure of its direction that the cell's edges would show in the reflection:
// a direction chosen with probability pdf stands for a solid angle of 1 / pdf,
// and that cone must have grown wider than the cell.
public bool cache_ends_path(CacheFrame* c, Surface s, float3 v, float3 position, float3 normal, float travelled,
                            float pdf, out float3 light)
{
    light = 0;
    if (c->options.y != kCacheNoRules) {
        const float size = cache_cell_size(c, position);
        const float cone = 2 * travelled / sqrt(kPi * max(pdf, 1e-6));
        if (travelled < size || cone < size || !cache_suits(c, s)) return false;
    }
    return cache_read(c, s, v, position, normal, c->rules.z, light);
}
// book-end: ends-path

// For looking at the cells: a colour for each, black where there is none.
public float3 cache_cell_color(CacheFrame* c, float3 position, float3 normal)
{
    const CacheCell cell = cache_cell(c, position, normal);
    const uint place = cache_find(c, cell);
    if (place == CACHE_NOWHERE || !(c->light[place].w >= c->rules.z)) return 0;
    return 0.1 + 0.8 * float3(cell.key & 0xff, (cell.key >> 8) & 0xff, (cell.key >> 16) & 0xff) / 255;
}
