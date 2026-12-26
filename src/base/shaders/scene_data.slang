// What a loaded scene looks like to a shader: how it is stored, and the
// functions that read it. Nobody else needs to know the layout. It must match
// base/vertex_pack.h (vertices) and base/model.h (instances, materials).
module scene_data;

import pbr;

import octahedral;

// ---- As stored -------------------------------------------------------------

// book-begin: stored
// The vertices are one buffer of 32-bit words. First come all positions,
// three floats each, and nothing between them: the depth pass and the builds
// of the acceleration structures need nothing else. Then, per part of a mesh,
// what is needed for shading:
//   word 0  normal, octahedral, 16 + 16 bits
//   word 1  tangent, octahedral, 16 + 15 bits; bit 16: side of the bitangent
//   word 2  texture coordinates, 16 + 16 bits, in steps of uv_step from
//           uv_offset; or two floats in words 2 and 3 (kWideUv)
public struct StoredInstance {
    public float4 world[3];            // the matrix's upper three rows; the fourth is 0 0 0 1
    public uint first_index;
    public uint first_vertex;          // position number in the vertex buffer
    public uint first_attribute;       // word in the vertex buffer
    public uint material_flags;        // see material_of and is_coarse; flags: upper 8
    public float2 uv_offset, uv_step;
};

// How an object that can move has got here since the last frame: its matrix
// now minus the one then. Applied to a point of the mesh it gives the way that
// point has come. Must match GpuMovement in model.h.
public struct StoredMovement {
    public float4 rows[3];
};

public float3 way_come(StoredMovement* movement, float3 p)
{
    const StoredMovement m = *movement;
    const float4 point = float4(p, 1);
    return float3(dot(m.rows[0], point), dot(m.rows[1], point), dot(m.rows[2], point));
}

// Eleven floats, the numbers of its textures and its porosity in 16 bits each, and
// how large the textures are, for rays that choose a mip level.
public struct StoredMaterial {
    public float base_color_r, base_color_g, base_color_b, alpha_cutoff;
    public float emissive_r, emissive_g, emissive_b, normal_scale;
    public float metallic, roughness, occlusion_strength;      // metallic below 0: thin glass or a clear body, minus its index of refraction;
                                                               // above -1: a leaf, or bare (gpu_leaf in base/model.h), and `emissive` is its tint
    public uint base_metal_rough_texture, normal_occlusion_texture, emissive_texture_porosity;    // 16 bits each, lower half first
    public uint texture_sizes;         // four times 8 bits: pack_texture_sizes in compact_triangles.h
};
// book-end: stored

public static const uint kMasked = 1, kDoubleSided = 2, kMirrored = 4, kWideUv = 8, kMoves = 16, kBends = 32, kPane = 64, kClear = 128;   // InstanceFlags in model.h
static const uint kCoarseMesh = 1 << 23;    // in material_flags, as there
public uint material_of(uint material_flags) { return material_flags & (kCoarseMesh - 1); }
public bool is_coarse(uint material_flags) { return (material_flags & kCoarseMesh) != 0; }      // too few triangles for its roundness (roundness.slang)

// The buffers of a Model.
public struct SceneRef {
    public uint* vertices;
    public uint* indices;
    public StoredInstance* instances;
    public StoredMaterial* materials;
};

// ---- As used -----------------------------------------------------------------

public struct Vertex {
    public float4 position_u;
    public float4 normal_v;
    public float4 tangent;             // w: side of the bitangent
};

public struct Material {
    public float4 base_color;          // a: 1, the alpha factor is worked into the cutoff
    public float4 emissive_metallic;   // a: clamp before use, see StoredMaterial
    public float4 params;              // roughness, normal scale, occlusion strength, alpha cutoff (0 = opaque)
    public uint4 textures;             // base colour, metal-rough, normal, occlusion; 0 = none
    public uint4 more;                 // emissive texture, texture_sizes
    public Leaf leaf;                  // whether light goes through it,
    public uint finish;                // and whether it has a skin (pbr.slang)
    public float porosity, grain;      // how much of it water gets into, 0 to 1; size of its stones in metres, below 0: rain never gets to it (wet.slang)
};

public struct Instance {
    public float4x4 world;
    public float4x4 normal;            // turns normals; not of unit length
    public uint4 geometry;             // first index, first vertex, material, flags
    public uint first_attribute;
    public float2 uv_offset, uv_step;
};

// ---- Reading -------------------------------------------------------------------

// book-begin: position
public float3 load_position(uint* vertices, uint number)
{
    uint* p = vertices + 3 * number;
    return asfloat(uint3(p[0], p[1], p[2]));
}

// Where a vertex is in the world, and on the screen. Two passes draw the same
// triangles, and the second one keeps only pixels at exactly the depth the
// first one left. `precise` forbids the compiler to rearrange or merge these
// sums in one shader and not in the other. (It does nothing for mul().)
public float3 to_world(StoredInstance* instance, float3 p)
{
    precise float3 world;
    for (uint i = 0; i < 3; ++i) {
        const float4 row = instance.world[i];
        precise float sum = row.x * p.x + row.y * p.y + row.z * p.z + row.w;
        world[i] = sum;
    }
    return world;
}

public float4 to_clip(float4x4 view_proj, float3 world)
{
    const float4x4 columns = transpose(view_proj);
    precise float4 clip = columns[0] * world.x + columns[1] * world.y + columns[2] * world.z + columns[3];
    return clip;
}
// book-end: position

// book-begin: attributes
float2 unpack_uv(uint* words, bool wide, float2 uv_offset, float2 uv_step)
{
    if (wide) return asfloat(uint2(words[2], words[3]));
    return uv_offset + uv_step * float2(words[2] & 0xffff, words[2] >> 16);
}

public uint attribute_words(uint flags)
{
    return (flags & kWideUv) != 0 ? 4 : 3;
}

// Vertex `number` of a part of a mesh, counted from its first one.
public Vertex load_vertex(uint* vertices, Instance instance, uint number)
{
    uint* words = vertices + instance.first_attribute + number * attribute_words(instance.geometry.w);
    const int n = int(words[0]), t = int(words[1]);
    const float3 normal = oct_decode(float2((n << 16) >> 16, n >> 16) / 32767);
    const float3 tangent = oct_decode(float2(float((t << 16) >> 16) / 32767, float(t >> 17) / 16383));
    const float2 uv = unpack_uv(words, (instance.geometry.w & kWideUv) != 0, instance.uv_offset, instance.uv_step);
    Vertex v;
    v.position_u = float4(load_position(vertices, instance.geometry.y + number), uv.x);
    v.normal_v = float4(normal, uv.y);
    v.tangent = float4(tangent, (t & 0x10000) != 0 ? -1 : 1);
    return v;
}
// book-end: attributes

public Instance load_instance(StoredInstance* stored)
{
    const StoredInstance s = *stored;
    Instance i;
    i.geometry = uint4(s.first_index, s.first_vertex, material_of(s.material_flags), s.material_flags >> 24);
    i.first_attribute = s.first_attribute;
    i.uv_offset = s.uv_offset;
    i.uv_step = s.uv_step;
    i.world = float4x4(s.world[0], s.world[1], s.world[2], float4(0, 0, 0, 1));
    // book-begin: normal-matrix
    // Normals need the inverse transpose of the matrix. The cofactor matrix
    // is that times the determinant. Whoever uses it normalises, so of the
    // factor only the sign matters; and unlike the inverse it exists for an
    // object flattened to a plane. Three cross products are cheaper than
    // reading 64 more bytes.
    const float3 x = s.world[0].xyz, y = s.world[1].xyz, z = s.world[2].xyz;
    const float sign = (i.geometry.w & kMirrored) != 0 ? -1 : 1;
    i.normal = float4x4(float4(cross(y, z) * sign, 0), float4(cross(z, x) * sign, 0), float4(cross(x, y) * sign, 0),
                        float4(0, 0, 0, 1));
    // book-end: normal-matrix
    return i;
}

// book-begin: tangent-frame
// The axes along which a normal map is meant, in the world, at one corner of a
// triangle. Normal and tangent are turned with the object; the bitangent is
// not, but built from the two, at a right angle to both. That is glTF's rule
// (and MikkTSpace's), and where an object is stretched unevenly it is not the
// same as turning the bitangent too. A mirror turns a cross product around.
// Every way to a surface uses this rule: here, compact.slang with
// compact_triangles.cpp, reference/scene.cpp and tools/preview_model.cpp.
public struct TangentFrame {
    public float3 normal, tangent, bitangent;     // of length 1, but for a leaning tangent; blend, then normalise
};

public float3 unit(float3 v)
{
    return v / sqrt(max(dot(v, v), 1e-36));       // an object flattened to a plane has normals of no length: they stay 0
}

public TangentFrame tangent_frame(Instance instance, Vertex v)
{
    TangentFrame f;
    f.normal = unit(mul((float3x3)instance.normal, v.normal_v.xyz));
    f.tangent = unit(mul((float3x3)instance.world, v.tangent.xyz));
    const float side = (instance.geometry.w & kMirrored) != 0 ? -v.tangent.w : v.tangent.w;
    f.bitangent = side * cross(f.normal, f.tangent);
    return f;
}
// book-end: tangent-frame

// book-begin: material
public Material load_material(StoredMaterial* stored)
{
    const StoredMaterial s = *stored;
    Material m;
    m.base_color = float4(s.base_color_r, s.base_color_g, s.base_color_b, 1);
    const float3 emissive = float3(s.emissive_r, s.emissive_g, s.emissive_b);
    const bool leafy = s.metallic < 0 && s.metallic > -1, bare = leafy && s.metallic < -0.5;
    m.emissive_metallic = float4(leafy ? float3(0) : emissive, s.metallic);
    m.leaf.share = leafy ? -4 * s.metallic - (bare ? 2.5 : 0.5) : 0;
    m.leaf.tint = emissive;
    m.finish = bare ? kBare : kSkin;
    m.params = float4(s.roughness, s.normal_scale, s.occlusion_strength, s.alpha_cutoff);
    m.textures = uint4(s.base_metal_rough_texture & 0xffff, s.base_metal_rough_texture >> 16,
                       s.normal_occlusion_texture & 0xffff, s.normal_occlusion_texture >> 16);
    m.more = uint4(s.emissive_texture_porosity & 0xffff, s.texture_sizes, 0, 0);
    m.porosity = float(s.emissive_texture_porosity >> 16 & 0xff) / 255;
    const uint grain = s.emissive_texture_porosity >> 24;
    m.grain = grain == 255 ? -1 : float(grain) * 0.0001;        // kSheltered; kCoarsestGrain / 255
    return m;
}
// book-end: material

// book-begin: cone-level
// The mip level in which a texel is as wide as something is. level_at_size_1:
// that for a texture of one texel, log2(width * density).
// `log_size`: log2 of the texture's side in sixteenths, 8 bits per texture.
// At least 16 texels a side remain: coarser ones mix unrelated parts of
// textures that hold several pictures.
public float cone_level(float level_at_size_1, uint log_sizes, uint which)
{
    const float log_size = ((log_sizes >> (8 * which)) & 0xff) / 16.0;
    return clamp(level_at_size_1 + log_size, 0, max(log_size - 4, 0));
}
// book-end: cone-level

// book-begin: normal-from-map
// The direction a normal map means, from its red and green. The third
// component is not stored, because it follows: the vector is 1 long and
// points out of the surface. Compressed normal maps have no room for it.
public float3 normal_from_map(float2 texel)
{
    const float2 xy = texel * 2 - 1;
    return float3(xy, sqrt(saturate(1 - dot(xy, xy))));
}
// book-end: normal-from-map

// ---- The same by number, as rays need it -----------------------------------------

public uint instance_flags(SceneRef scene, uint instance)
{
    return scene.instances[instance].material_flags >> 24;
}
public bool is_coarse(SceneRef scene, uint instance) { return is_coarse(scene.instances[instance].material_flags); }

// Corner `corner` of the instance's triangles: 3 * triangle + 0, 1 or 2.
public Vertex load_corner(SceneRef scene, Instance instance, uint corner)
{
    return load_vertex(scene.vertices, instance, scene.indices[instance.geometry.x + corner]);
}

// Its texture coordinates alone: all that a shadow ray wants to know of a leaf.
public float2 load_uv(SceneRef scene, uint instance, uint corner)
{
    StoredInstance* s = scene.instances + instance;
    const uint flags = s->material_flags >> 24;
    const uint number = scene.indices[s->first_index + corner];
    return unpack_uv(scene.vertices + s->first_attribute + number * attribute_words(flags), (flags & kWideUv) != 0,
                     s->uv_offset, s->uv_step);
}
