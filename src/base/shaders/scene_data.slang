// What a loaded scene looks like to a shader. Must match base/model_data.h
// (Vertex) and base/model.h (Material, Instance).
module scene_data;

public struct Vertex {
    public float4 position_u;
    public float4 normal_v;
    public float4 tangent;             // w: side of the bitangent
};

public struct Material {
    public float4 base_color;
    public float4 emissive_metallic;
    public float4 params;              // roughness, normal scale, occlusion strength, alpha cutoff (0 = opaque)
    public uint4 textures;             // base colour, metal-rough, normal, occlusion; 0 = none
    public uint4 more;                 // emissive texture
};

public struct Instance {
    public float4x4 world;
    public float4x4 normal;
    public uint4 geometry;             // first index, first vertex, material, flags: 1 masked, 2 double-sided, 4 mirrored
};
