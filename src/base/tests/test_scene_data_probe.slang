// Reads a scene through scene_data.slang and writes down what comes out, for
// test_vertex_pack.cpp.
import scene_data;

struct Read {
    float4 position_u, normal_v, tangent;
    float4 uv_flags;                   // what a shadow ray reads; the flags
};
struct ReadMaterial {
    float4 base_color, emissive_metallic, params;
    float4 textures, more;
};
struct Push {
    SceneRef scene;
    uint* corners;                     // pairs: instance, corner
    Read* reads;
    ReadMaterial* materials;
    float4* normals;                   // three rows per instance
    uint corner_count, material_count, instance_count;
};
[[vk::push_constant]] ConstantBuffer<Push> push;

[shader("compute")]
[numthreads(1, 1, 1)]
void read_scene(uint3 id : SV_DispatchThreadID)
{
    for (uint i = 0; i < push.corner_count; ++i) {
        const uint number = push.corners[2 * i], corner = push.corners[2 * i + 1];
        const Vertex v = load_corner(push.scene, load_instance(push.scene.instances + number), corner);
        Read r;
        r.position_u = v.position_u;
        r.normal_v = v.normal_v;
        r.tangent = v.tangent;
        r.uv_flags = float4(load_uv(push.scene, number, corner), instance_flags(push.scene, number), 0);
        push.reads[i] = r;
    }
    for (uint i = 0; i < push.material_count; ++i) {
        const Material m = load_material(push.scene.materials + i);
        ReadMaterial r;
        r.base_color = m.base_color;
        r.emissive_metallic = m.emissive_metallic;
        r.params = m.params;
        r.textures = float4(m.textures);
        r.more = float4(m.more);
        push.materials[i] = r;
    }
    for (uint i = 0; i < push.instance_count; ++i) {
        const Instance instance = load_instance(push.scene.instances + i);
        for (uint k = 0; k < 3; ++k) push.normals[3 * i + k] = instance.normal[k];
    }
}
