// What a loaded scene looks like to a shader: how it is stored, and the
// functions that read it. Nobody else needs to know the layout. It must match
// base/vertex_pack.h (vertices) and base/model.h (instances, materials).
module scene_data;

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
    public uint material_flags;        // material: lower 24 bits; flags: upper 8
    public float2 uv_offset, uv_step;
};

// Sixteen numbers of 16 bits: floats, except for the textures' numbers. And
// how large the textures are, for rays that choose a mip level.
public struct StoredMaterial {
    public uint base_color_rg, base_color_b_cutoff;
    public uint emissive_rg, emissive_b_normal_scale;
    public uint metallic_roughness, occlusion_base_texture;
    public uint metal_rough_normal_texture, occlusion_emissive_texture;
    public uint texture_sizes;         // four times 8 bits: pack_texture_sizes in compact_triangles.h
};
// book-end: stored

public static const uint kMasked = 1, kDoubleSided = 2, kMirrored = 4, kWideUv = 8;   // InstanceFlags in model.h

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
    public float4 emissive_metallic;
    public float4 params;              // roughness, normal scale, occlusion strength, alpha cutoff (0 = opaque)
    public uint4 textures;             // base colour, metal-rough, normal, occlusion; 0 = none
    public uint4 more;                 // emissive texture, texture_sizes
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
    i.geometry = uint4(s.first_index, s.first_vertex, s.material_flags & 0xffffff, s.material_flags >> 24);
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

// book-begin: material
// (f16tof32 would do the same through types of 16 bits, which a GPU has to
// be asked for.)
float2 halves(uint pair)
{
    return unpackHalf2x16ToFloat(pair);
}

public Material load_material(StoredMaterial* stored)
{
    const StoredMaterial s = *stored;
    const float2 blue_cutoff = halves(s.base_color_b_cutoff), blue_scale = halves(s.emissive_b_normal_scale);
    const float2 metallic_roughness = halves(s.metallic_roughness);
    Material m;
    m.base_color = float4(halves(s.base_color_rg), blue_cutoff.x, 1);
    m.emissive_metallic = float4(halves(s.emissive_rg), blue_scale.x, metallic_roughness.x);
    m.params = float4(metallic_roughness.y, blue_scale.y, halves(s.occlusion_base_texture).x, blue_cutoff.y);
    m.textures = uint4(s.occlusion_base_texture >> 16, s.metal_rough_normal_texture & 0xffff,
                       s.metal_rough_normal_texture >> 16, s.occlusion_emissive_texture & 0xffff);
    m.more = uint4(s.occlusion_emissive_texture >> 16, s.texture_sizes, 0, 0);
    return m;
}
// book-end: material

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
