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

namespace {

std::string as_matrix(const mat4& at)
{
    if (at == mat4(1)) return "";
    std::string matrix;
    for (int c = 0; c < 4; ++c) {
        for (int r = 0; r < 4; ++r) matrix += std::format("{}{:.6g}", matrix.empty() ? "" : ", ", at[c][r]);
    }
    return ", \"matrix\": [" + matrix + "]";
}

std::string as_turn_and_place(const mat4& at)
{
    const glm::quat q = glm::normalize(glm::quat_cast(glm::mat3(at)));
    return std::format(", \"translation\": [{:.7g}, {:.7g}, {:.7g}], \"rotation\": [{:.7g}, {:.7g}, {:.7g}, {:.7g}]", at[3].x, at[3].y, at[3].z, q.x, q.y, q.z, q.w);
}

}   // namespace

mat4 ModelFile::below(int above, const mat4& at) const
{
    if (above < 0) return at;
    mat4 seen = glm::inverse(nodes[static_cast<size_t>(above)].at) * at;
    for (int c = 0; c < 4; ++c) seen[c] = glm::round(seen[c] * 1e6f) / 1e6f + 0.0f;   // no 1e-9 where 0 is meant, no -0
    return seen;
}

void ModelFile::node(const std::string& name, int mesh_number, const mat4& at, int above)
{
    const std::string what = std::format("\"name\": \"{}\", \"mesh\": {}", name, mesh_number);
    nodes.push_back({what + as_matrix(at), what + as_matrix(below(above, at)), above, at});
    triangles_shown += mesh_triangles[static_cast<size_t>(mesh_number)];
    ++node_count;
}

int ModelFile::node_that_moves(const std::string& name, int mesh_number, const mat4& at, int above)
{
    const std::string what = std::format("\"name\": \"{}\", \"mesh\": {}", name, mesh_number);
    nodes.push_back({what + as_turn_and_place(at), what + as_turn_and_place(below(above, at)), above, at});
    triangles_shown += mesh_triangles[static_cast<size_t>(mesh_number)];
    ++node_count;
    return static_cast<int>(nodes.size()) - 1;
}

int ModelFile::pivot(const std::string& name, const mat4& at)
{
    nodes.push_back({"", std::format("\"name\": \"{}\"", name) + as_turn_and_place(at), -1, at});
    return static_cast<int>(nodes.size()) - 1;
}

// Views and accessors of the keys are numbered from 0 here; json() puts them behind all others.
int ModelFile::keys_accessor(const std::vector<float>& numbers, const char* type, size_t count, const std::string& extra)
{
    const size_t offset = keys.size(), size = numbers.size() * sizeof(float);
    keys.resize(offset + size);
    std::memcpy(keys.data() + offset, numbers.data(), size);
    key_views += std::format(",\n    {{\"buffer\": 1, \"byteOffset\": {}, \"byteLength\": {}}}", offset, size);
    key_accessors += std::format(",\n    {{\"bufferView\": {}, \"componentType\": 5126, \"count\": {}, \"type\": \"{}\"{}}}", view_count + key_view_count, count, type, extra);
    return accessor_count + key_view_count++;
}

void ModelFile::animation(const std::string& name, const std::vector<float>& times, const std::vector<Turning>& things)
{
    const int input = keys_accessor(times, "SCALAR", times.size(), std::format(", \"min\": [{}], \"max\": [{}]", times.front(), times.back()));
    std::string samplers, channels;
    for (size_t i = 0; i < things.size(); ++i) {
        std::vector<float> numbers;   // per key: the slope before it, its value, the slope after it
        for (size_t k = 0; k < times.size(); ++k) {
            const glm::quat &q = things[i].values[k], &s = things[i].slopes[k];
            for (const glm::quat& each : {s, q, s}) numbers.insert(numbers.end(), {each.x, each.y, each.z, each.w});
        }
        samplers += std::format("{}\n      {{\"input\": {}, \"output\": {}, \"interpolation\": \"CUBICSPLINE\"}}", i ? "," : "", input, keys_accessor(numbers, "VEC4", 3 * times.size()));
        channels += std::format("{}\n      {{\"sampler\": {}, \"target\": {{\"node\": {}, \"path\": \"rotation\"}}}}", i ? "," : "", i, things[i].node);
    }
    animations += std::format("{}\n    {{\"name\": \"{}\", \"samplers\": [{}\n    ], \"channels\": [{}\n    ]}}", animations.empty() ? "" : ",", name, samplers, channels);
}

void ModelFile::object(const std::string& name, const std::vector<Part>& parts, const mat4& at) { node(name, mesh(name, parts), at); }

std::string ModelFile::json(const std::string& name, const std::string& generator, bool moving) const
{
    std::string roots, list;
    std::vector<std::string> children(nodes.size());
    for (size_t i = 0; moving && i < nodes.size(); ++i) {
        std::string& of = nodes[i].above < 0 ? roots : children[static_cast<size_t>(nodes[i].above)];
        of += std::format("{}{}", of.empty() ? "" : ", ", i);
    }
    for (int i = 0; !moving && i < node_count; ++i) roots += std::format("{}{}", i ? ", " : "", i);
    for (size_t i = 0; i < nodes.size(); ++i) {
        if (!moving && nodes[i].still.empty()) continue;
        list += std::format("{}\n    {{{}{}}}", list.empty() ? "" : ",", moving ? nodes[i].moving : nodes[i].still, children[i].empty() ? "" : ", \"children\": [" + children[i] + "]");
    }
    const std::string more_buffers = moving ? std::format(", {{\"uri\": \"{}_moving.bin\", \"byteLength\": {}}}", name, keys.size()) : "";
    return std::format(
        "{{\n  \"asset\": {{\"version\": \"2.0\", \"generator\": \"vkplay tools/{}\"}},\n"
        "  \"extensionsUsed\": [\"KHR_materials_emissive_strength\", \"KHR_mesh_quantization\"],\n  \"extensionsRequired\": [\"KHR_mesh_quantization\"],\n  \"scene\": 0,\n  \"scenes\": [{{\"nodes\": [{}]}}],\n"
        "{}  \"nodes\": [{}\n  ],\n  \"materials\": [{}\n  ],\n"
        "  \"samplers\": [{{\"magFilter\": 9729, \"minFilter\": 9987, \"wrapS\": 10497, \"wrapT\": 10497}}],\n"
        "  \"images\": [{}\n  ],\n  \"textures\": [{}\n  ],\n  \"meshes\": [{}\n  ],\n  \"accessors\": [{}\n  ],\n"
        "  \"bufferViews\": [{}\n  ],\n  \"buffers\": [{{\"uri\": \"{}.bin\", \"byteLength\": {}}}{}]\n}}\n",
        generator, roots, moving ? std::format("  \"animations\": [{}\n  ],\n", animations) : "", list, materials, images, textures, meshes, accessors + (moving ? key_accessors : ""),
        views + (moving ? key_views : ""), name, bin.size(), more_buffers);
}

bool ModelFile::write(const std::filesystem::path& dir, const std::string& name, const std::string& generator) const
{
    const std::string still = json(name, generator, false);
    if (!write_file(dir / (name + ".gltf"), still.data(), still.size()) || !write_file(dir / (name + ".bin"), bin.data(), bin.size())) return false;
    if (animations.empty()) return true;
    const std::string moving = json(name, generator, true);
    return write_file(dir / (name + "_moving.gltf"), moving.data(), moving.size()) && write_file(dir / (name + "_moving.bin"), keys.data(), keys.size());
}
