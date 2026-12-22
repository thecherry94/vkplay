#include "model_file.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <format>
#include <fstream>

using glm::mat4, glm::vec2, glm::vec3;

namespace {

bool write_file(const std::filesystem::path& file, const void* data, size_t size)
{
    std::ofstream out(file, std::ios::binary);
    out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size));
    out.close();
    if (!out) std::printf("cannot write %s\n", file.string().c_str());
    return static_cast<bool>(out);
}

}   // namespace

int ModelFile::view(const void* data, size_t size, int stride)
{
    while (bin.size() % 4 != 0) bin.push_back(0);
    const size_t offset = bin.size();
    bin.resize(offset + size);
    std::memcpy(bin.data() + offset, data, size);
    views += std::format("{}\n    {{\"buffer\": 0, \"byteOffset\": {}, \"byteLength\": {}{}}}", view_count ? "," : "", offset, size,
                         stride ? std::format(", \"byteStride\": {}", stride) : "");
    return view_count++;
}

int ModelFile::accessor(int v, size_t count, const char* type, int component, const std::string& extra)
{
    accessors += std::format("{}\n    {{\"bufferView\": {}, \"componentType\": {}, \"count\": {}, \"type\": \"{}\"{}}}",
                             accessor_count ? "," : "", v, component, count, type, extra);
    return accessor_count++;
}

int ModelFile::texture(const char* name)
{
    const auto [it, added] = image_index.try_emplace(name, image_count);
    if (added) {
        images += std::format("{}\n    {{\"uri\": \"textures/{}\"}}", image_count ? "," : "", name);
        textures += std::format("{}\n    {{\"source\": {}, \"sampler\": 0}}", image_count ? "," : "", image_count);
        ++image_count;
    }
    return it->second;
}

void ModelFile::material(const Material& m)
{
    std::string s = std::format("{}\n    {{\"name\": \"{}\", ", material_count ? "," : "", m.name);
    if (m.holes) s += "\"alphaMode\": \"MASK\", \"alphaCutoff\": 0.5, ";
    if (m.both_sides) s += "\"doubleSided\": true, ";
    const float strength = std::max({m.emissive.x, m.emissive.y, m.emissive.z});
    if (strength > 0) {
        const vec3 factor = m.emissive / strength;
        s += std::format("\"emissiveFactor\": [{:.4g}, {:.4g}, {:.4g}], \"extensions\": {{\"KHR_materials_emissive_strength\": "
                         "{{\"emissiveStrength\": {:.4g}}}}}, ",
                         factor.x, factor.y, factor.z, strength);
    }
    if (m.light) s += std::format("\"emissiveTexture\": {{\"index\": {}}}, ", texture(m.light));
    if (m.normal) s += std::format("\"normalTexture\": {{\"index\": {}, \"scale\": {:.4g}}}, ", texture(m.normal), m.normal_scale);
    if (m.orm) s += std::format("\"occlusionTexture\": {{\"index\": {}}}, ", texture(m.orm));
    s += std::format("\"pbrMetallicRoughness\": {{\"baseColorFactor\": [{:.4g}, {:.4g}, {:.4g}, 1], \"metallicFactor\": {:.4g}, "
                     "\"roughnessFactor\": {:.4g}",
                     m.color.x, m.color.y, m.color.z, m.metallic, m.roughness);
    if (m.base) s += std::format(", \"baseColorTexture\": {{\"index\": {}}}", texture(m.base));
    if (m.orm) s += std::format(", \"metallicRoughnessTexture\": {{\"index\": {}}}", texture(m.orm));
    materials += s + "}}";
    if (m.roughness * (m.orm ? 0.5f : 1.0f) < 0.5f || m.metallic > 0) smooth_materials.insert(m.name);
    material_index[m.name] = material_count++;
}

int ModelFile::mesh(const std::string& name, const std::vector<Part>& parts)
{
    std::string primitives;
    size_t triangles = 0;
    // Parts of the same material become one.
    std::map<std::string, MeshData> joined;
    for (const Part& part : parts) append(joined[part.material], part.mesh);
    for (const auto& [material_name, m] : joined) {
        std::vector<vec3> p, n;
        std::vector<vec2> t;
        vec3 lo(1e9f), hi(-1e9f);
        for (const Vertex& v : m.vertices) {
            p.push_back(v.position), n.push_back(v.normal), t.push_back(v.uv);
            lo = glm::min(lo, v.position), hi = glm::max(hi, v.position);
        }
        const int pa = accessor(view(p.data(), p.size() * 12), p.size(), "VEC3", 5126,
                                std::format(", \"min\": [{}, {}, {}], \"max\": [{}, {}, {}]", lo.x, lo.y, lo.z, hi.x, hi.y, hi.z));
        // Normals in fewer bits: 8 for rough things, 16 where a reflection would show the steps.
        const bool fine = smooth_materials.contains(material_name);
        std::vector<int8_t> n8;
        std::vector<int16_t> n16;
        for (const vec3& v : n) {
            for (int k = 0; k < 4; ++k) {
                const float x = k < 3 ? v[k] : 0.0f;
                if (fine) n16.push_back(static_cast<int16_t>(std::lround(x * 32767.0f)));
                else n8.push_back(static_cast<int8_t>(std::lround(x * 127.0f)));
            }
        }
        const int na = fine ? accessor(view(n16.data(), n16.size() * 2, 8), n.size(), "VEC3", 5122, ", \"normalized\": true")
                            : accessor(view(n8.data(), n8.size(), 4), n.size(), "VEC3", 5120, ", \"normalized\": true");
        const int ta = accessor(view(t.data(), t.size() * 8), t.size(), "VEC2", 5126);
        int ia;
        if (m.vertices.size() <= 65535) {
            const std::vector<uint16_t> small(m.indices.begin(), m.indices.end());
            ia = accessor(view(small.data(), small.size() * 2), small.size(), "SCALAR", 5123);
        } else {
            ia = accessor(view(m.indices.data(), m.indices.size() * 4), m.indices.size(), "SCALAR", 5125);
        }
        const auto found = material_index.find(material_name);
        if (found == material_index.end()) {
            std::printf("no material '%s'\n", material_name.c_str());
            std::exit(1);
        }
        primitives += std::format("{}{{\"attributes\": {{\"POSITION\": {}, \"NORMAL\": {}, \"TEXCOORD_0\": {}}}, \"indices\": {}, \"material\": {}}}",
                                  primitives.empty() ? "" : ", ", pa, na, ta, ia, found->second);
        triangles += m.indices.size() / 3;
    }
    meshes += std::format("{}\n    {{\"name\": \"{}\", \"primitives\": [{}]}}", mesh_count ? "," : "", name, primitives);
    mesh_triangles.push_back(triangles);
    triangles_stored += triangles;
    return mesh_count++;
}

void ModelFile::node(const std::string& name, int mesh_number, const mat4& at)
{
    std::string matrix;
    if (at != mat4(1)) {
        for (int c = 0; c < 4; ++c) {
            for (int r = 0; r < 4; ++r) matrix += std::format("{}{:.6g}", matrix.empty() ? "" : ", ", at[c][r]);
        }
        matrix = ", \"matrix\": [" + matrix + "]";
    }
    nodes += std::format("{}\n    {{\"name\": \"{}\", \"mesh\": {}{}}}", node_count ? "," : "", name, mesh_number, matrix);
    triangles_shown += mesh_triangles[static_cast<size_t>(mesh_number)];
    ++node_count;
}

void ModelFile::object(const std::string& name, const std::vector<Part>& parts, const mat4& at) { node(name, mesh(name, parts), at); }

bool ModelFile::write(const std::filesystem::path& dir, const std::string& name, const std::string& generator) const
{
    std::string roots;
    for (int i = 0; i < node_count; ++i) roots += std::format("{}{}", i ? ", " : "", i);
    const std::string json = std::format(
        "{{\n  \"asset\": {{\"version\": \"2.0\", \"generator\": \"vkplay tools/{}\"}},\n"
        "  \"extensionsUsed\": [\"KHR_materials_emissive_strength\", \"KHR_mesh_quantization\"],\n  \"extensionsRequired\": [\"KHR_mesh_quantization\"],\n  \"scene\": 0,\n  \"scenes\": [{{\"nodes\": [{}]}}],\n"
        "  \"nodes\": [{}\n  ],\n  \"materials\": [{}\n  ],\n"
        "  \"samplers\": [{{\"magFilter\": 9729, \"minFilter\": 9987, \"wrapS\": 10497, \"wrapT\": 10497}}],\n"
        "  \"images\": [{}\n  ],\n  \"textures\": [{}\n  ],\n  \"meshes\": [{}\n  ],\n  \"accessors\": [{}\n  ],\n"
        "  \"bufferViews\": [{}\n  ],\n  \"buffers\": [{{\"uri\": \"{}.bin\", \"byteLength\": {}}}]\n}}\n",
        generator, roots, nodes, materials, images, textures, meshes, accessors, views, name, bin.size());
    return write_file(dir / (name + ".gltf"), json.data(), json.size()) && write_file(dir / (name + ".bin"), bin.data(), bin.size());
}
