#include "model_file.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <string_view>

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

// book-begin: thin-cloth
Material thin(Material cloth, float share)
{
    constexpr float kWhitest = 0.85f;       // of the light that cloth gets, both sides together
    const float brightest = std::max({cloth.color.x, cloth.color.y, cloth.color.z});
    cloth.color *= std::max(std::min(1 / (1 - share), kWhitest / brightest), 1.0f);
    cloth.leaf = share;
    return cloth;
}
// book-end: thin-cloth

// Used, and wanted: whoever does not know this one must not show the file: everything would stand in one heap.
static constexpr const char* kPlacesWanted = ", \"EXT_mesh_gpu_instancing\"";
std::string ModelFile::extensions() const
{
    return std::string(has_panes ? ", \"KHR_materials_transmission\", \"KHR_materials_ior\"" : "") + (has_clear ? ", \"KHR_materials_volume\"" : "") +
           (has_leaves ? ", \"KHR_materials_specular\", \"KHR_materials_diffuse_transmission\"" : "") + (has_places ? kPlacesWanted : "");
}

int ModelFile::view(const void* data, size_t size, int stride)
{
    constexpr size_t kMostInOne = 9'000'000;
    if (earlier.buffer_count > 0 && bins.back().size() + size > kMostInOne) bins.emplace_back();
    std::vector<uint8_t>& bin = bins.back();
    while (bin.size() % 4 != 0) bin.push_back(0);
    const size_t offset = bin.size();
    bin.resize(offset + size);
    std::memcpy(bin.data() + offset, data, size);
    views += std::format("{}\n    {{\"buffer\": {}, \"byteOffset\": {}, \"byteLength\": {}{}}}", view_count ? "," : "", earlier.buffer_count + static_cast<int>(bins.size()) - 1, offset, size,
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
        images += std::format("{}\n    {{\"uri\": \"{}textures/{}\"}}", image_count ? "," : "", pictures_from, name);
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
    std::string more;
    if (!porosity.empty()) {
        const auto known = porosity.find(m.name);
        more += std::format(", \"porosity\": {:.4g}", known == porosity.end() ? 0.0f : known->second);
        if (const auto stones = grain.find(m.name); stones != grain.end()) more += std::format(", \"grain\": {:.4g}", stones->second);
        if (m.sheltered) more += ", \"sheltered\": 1";
    }
    if (soft.contains(m.name)) more += ", \"soft\": 1";
    if (stone.contains(m.name)) more += ", \"stone\": 1";
    if (const auto old = years.find(m.name); old != years.end()) {
        more += std::format(", \"age\": {:.4g}, \"pale\": {:.4g}", old->second.age, old->second.pale);
        if (old->second.rust > 0) more += std::format(", \"rust\": {:.4g}", old->second.rust);
    }
    if (!more.empty()) s += "\"extras\": {" + more.substr(2) + "}, ";
    const float strength = std::max({m.emissive.x, m.emissive.y, m.emissive.z});
    if (strength > 0) {
        const vec3 factor = m.emissive / strength;
        s += std::format("\"emissiveFactor\": [{:.4g}, {:.4g}, {:.4g}], \"extensions\": {{\"KHR_materials_emissive_strength\": "
                         "{{\"emissiveStrength\": {:.4g}}}}}, ",
                         factor.x, factor.y, factor.z, strength);
    }
    if (m.pane > 0) {
        s += std::format("\"extensions\": {{\"KHR_materials_transmission\": {{\"transmissionFactor\": 1}}, \"KHR_materials_ior\": {{\"ior\": {:.4g}}}}}, ", m.pane);
        has_panes = true;
    }
    if (m.leaf > 0 || m.bare) {
        const vec3 through = m.color * m.leaf_tint;
        s += std::format("\"extensions\": {{\"KHR_materials_specular\": {{\"specularFactor\": {}}}, \"KHR_materials_diffuse_transmission\": {{\"diffuseTransmissionFactor\": {:.4g}, "
                         "\"diffuseTransmissionColorFactor\": [{:.4g}, {:.4g}, {:.4g}]{}}}}}, ",
                         m.bare ? 0 : 1, m.leaf, through.x, through.y, through.z, m.base ? std::format(", \"diffuseTransmissionColorTexture\": {{\"index\": {}}}", texture(m.base)) : "");
        has_leaves = true;
    }
    if (m.clear > 0) {
        // The base colour would tint each face, the attenuation colour what lies between them. Its
        // distance has to be short enough for a colour in four digits, and long enough not to be black.
        materials += s + std::format("\"extensions\": {{\"KHR_materials_transmission\": {{\"transmissionFactor\": 1}}, \"KHR_materials_ior\": {{\"ior\": {:.4g}}}, "
                                     "\"KHR_materials_volume\": {{\"thicknessFactor\": 0.05, \"attenuationDistance\": 0.01, \"attenuationColor\": [{:.6g}, {:.6g}, {:.6g}]}}}}, "
                                     "\"pbrMetallicRoughness\": {{\"metallicFactor\": 0, \"roughnessFactor\": {:.4g}}}}}",
                                     m.clear, m.color.x, m.color.y, m.color.z, m.roughness);
        has_panes = has_clear = true;
        smooth_materials.insert(m.name);
        material_index[m.name] = material_count++;
        return;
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

// One material's triangles; `holds`: empty, or one for each vertex.
std::string ModelFile::primitive(const std::string& material_name, const MeshData& m, const std::vector<Hold>& holds)
{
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
    std::string along;
    if (const auto known = tangents.find(material_name); known != tangents.end()) {
        std::vector<glm::vec4> all;
        for (const Vertex& v : m.vertices) all.push_back(known->second(v));
        along = std::format(", \"TANGENT\": {}", accessor(view(all.data(), all.size() * 16), all.size(), "VEC4", 5126));
    }
    int ia;
    if (m.vertices.size() <= 65535) {
        const std::vector<uint16_t> small(m.indices.begin(), m.indices.end());
        ia = accessor(view(small.data(), small.size() * 2), small.size(), "SCALAR", 5123);
    } else {
        ia = accessor(view(m.indices.data(), m.indices.size() * 4), m.indices.size(), "SCALAR", 5125);
    }
    std::string bent;
    if (!holds.empty()) {
        std::vector<uint8_t> joints;
        std::vector<uint16_t> weights;
        for (const Hold& h : holds) {
            int left = 65535;
            for (int k = 3; k >= 0; --k) {   // the first gets what rounding leaves
                const int w = k ? static_cast<int>(std::lround(h.weights[k] * 65535.0f)) : left;
                left -= w;
                joints.insert(joints.begin() + static_cast<std::ptrdiff_t>(joints.size() / 4 * 4), static_cast<uint8_t>(w ? h.joints[k] : 0));
                weights.insert(weights.begin() + static_cast<std::ptrdiff_t>(weights.size() / 4 * 4), static_cast<uint16_t>(w));
            }
        }
        const int ja = accessor(view(joints.data(), joints.size(), 4), p.size(), "VEC4", 5121);
        bent = std::format(", \"JOINTS_0\": {}, \"WEIGHTS_0\": {}", ja, accessor(view(weights.data(), weights.size() * 2, 8), p.size(), "VEC4", 5123, ", \"normalized\": true"));
    }
    const auto found = material_index.find(material_name);
    if (found == material_index.end()) {
        std::printf("no material '%s'\n", material_name.c_str());
        std::exit(1);
    }
    return std::format("{{\"attributes\": {{\"POSITION\": {}, \"NORMAL\": {}, \"TEXCOORD_0\": {}{}{}}}, \"indices\": {}, \"material\": {}}}",
                       pa, na, ta, along, bent, ia, found->second);
}

int ModelFile::mesh(const std::string& name, const std::vector<Part>& parts, const std::function<Hold(vec3)>& hold)
{
    // Parts of the same material become one.
    std::map<std::string, MeshData> joined;
    for (const Part& part : parts) append(joined[part.material], part.mesh);
    std::vector<BentPart> all;
    for (auto& [material_name, m] : joined) {
        std::vector<Hold> holds;
        if (hold) for (const Vertex& v : m.vertices) holds.push_back(hold(v.position));
        all.push_back({material_name, std::move(m), std::move(holds)});
    }
    return bent_mesh(name, all);
}

int ModelFile::bent_mesh(const std::string& name, const std::vector<BentPart>& parts)
{
    std::map<std::string, BentPart> joined;
    for (const BentPart& part : parts) {
        BentPart& to = joined[part.material];
        append(to.mesh, part.mesh);
        to.holds.insert(to.holds.end(), part.holds.begin(), part.holds.end());
    }
    std::string primitives;
    size_t triangles = 0;
    for (const auto& [material_name, part] : joined) {
        primitives += (primitives.empty() ? "" : ", ") + primitive(material_name, part.mesh, part.holds);
        triangles += part.mesh.indices.size() / 3;
    }
    meshes += std::format("{}\n    {{\"name\": \"{}\", \"primitives\": [{}]}}", mesh_count ? "," : "", name, primitives);
    mesh_triangles.push_back(triangles);
    mesh_texts.push_back(primitives);
    triangles_stored += triangles;
    return mesh_count++;
}

int ModelFile::combined(const std::string& name, const std::vector<int>& of)
{
    std::string text;
    size_t triangles = 0;
    for (const int one : of) {
        text += (text.empty() ? "" : ", ") + mesh_texts[mesh_texts.size() - static_cast<size_t>(mesh_count - one)];
        triangles += mesh_triangles[static_cast<size_t>(one)];
    }
    meshes += std::format("{}\n    {{\"name\": \"{}\", \"primitives\": [{}]}}", mesh_count ? "," : "", name, text);
    mesh_triangles.push_back(triangles);
    mesh_texts.push_back(text);
    return mesh_count++;
}

int ModelFile::repainted(const std::string& name, int mesh_number, const std::string& from, const std::string& to)
{
    const auto as_text = [&](const std::string& material_name) {
        const auto found = material_index.find(material_name);
        if (found == material_index.end()) {
            std::printf("no material '%s'\n", material_name.c_str());
            std::exit(1);
        }
        return std::format("\"material\": {}}}", found->second);
    };
    std::string text = mesh_texts[mesh_texts.size() - static_cast<size_t>(mesh_count - mesh_number)];
    const std::string before = as_text(from), after = as_text(to);
    for (size_t at = text.find(before); at != std::string::npos; at = text.find(before, at + after.size())) text.replace(at, before.size(), after);
    meshes += std::format("{}\n    {{\"name\": \"{}\", \"primitives\": [{}]}}", mesh_count ? "," : "", name, text);
    mesh_triangles.push_back(mesh_triangles[static_cast<size_t>(mesh_number)]);
    mesh_texts.push_back(text);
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
    nodes.push_back({ends.empty() ? what + as_matrix(at) : "", what + as_matrix(below(above, at)), above, at, ends.size()});
    triangles_shown += mesh_triangles[static_cast<size_t>(mesh_number)];
    ++node_count;
}

void ModelFile::extra_for_mesh(int mesh_number, const std::string& text)
{
    size_t at = 0;                                      // each mesh begins a line, those of an earlier file as well
    for (int i = 0; i <= mesh_number; ++i) at = meshes.find("\n    {", at) + 6;
    meshes.insert(at, "\"extras\": {" + text + "}, ");
}
void ModelFile::bends_in_wind(int mesh_number, int how) { extra_for_mesh(mesh_number, std::format("\"windy\": {}", how)); }
void ModelFile::leaves_streaks(int mesh_number, const std::vector<Streak>& streaks)
{
    std::string numbers;
    for (const Streak& s : streaks) numbers += std::format("{}{:.4g}, {:.4g}, {:.4g}, {:.4g}, {:.4g}, {:.4g}", numbers.empty() ? "" : ", ", s.at.x, s.at.y, s.at.z, s.half_wide, s.length, s.rust);
    if (!streaks.empty()) extra_for_mesh(mesh_number, "\"marks\": [" + numbers + "]");
}

void ModelFile::many(const std::string& name, int mesh_number, const std::vector<Place>& places, float sways)
{
    std::string attributes;
    const auto list = [&](const char* what, const char* type, int numbers, const auto& of, bool needed) {
        if (!needed) return;
        std::vector<float> all;
        for (const Place& p : places) for (int k = 0; k < numbers; ++k) all.push_back(of(p)[k]);
        attributes += std::format("{}\"{}\": {}", attributes.empty() ? "" : ", ", what, accessor(view(all.data(), all.size() * 4), places.size(), type, 5126));
    };
    const auto any = [&](const auto& differs) { return std::ranges::any_of(places, differs); };
    list("TRANSLATION", "VEC3", 3, [](const Place& p) { return p.at; }, true);
    list("ROTATION", "VEC4", 4, [](const Place& p) { return glm::vec4(p.turn.x, p.turn.y, p.turn.z, p.turn.w); }, any([](const Place& p) { return p.turn != glm::quat(1, 0, 0, 0); }));
    list("SCALE", "VEC3", 3, [](const Place& p) { return p.scale; }, any([](const Place& p) { return p.scale != vec3(1); }));
    list("_SLOPE", "VEC2", 2, [](const Place& p) { return p.slope; }, any([](const Place& p) { return p.slope != vec2(0); }));
    list("_LEAN", "VEC2", 2, [](const Place& p) { return p.lean; }, any([](const Place& p) { return p.lean != vec2(0); }));
    const std::string what = std::format("\"name\": \"{}\", \"mesh\": {}, \"extensions\": {{\"EXT_mesh_gpu_instancing\": {{\"attributes\": {{{}}}}}}}{}", name, mesh_number, attributes,
                                         sways > 0 ? std::format(", \"extras\": {{\"sways\": {:.4g}}}", sways) : "");
    nodes.push_back({ends.empty() ? what : "", what, -1, mat4(1), ends.size()});
    triangles_shown += places.size() * mesh_triangles[static_cast<size_t>(mesh_number)];
    node_count += static_cast<int>(places.size());
    has_places = true;
}

int ModelFile::node_that_moves(const std::string& name, int mesh_number, const mat4& at, int above)
{
    const std::string what = std::format("\"name\": \"{}\", \"mesh\": {}", name, mesh_number);
    nodes.push_back({ends.empty() ? what + as_turn_and_place(at) : "", what + as_turn_and_place(below(above, at)), above, at, ends.size()});
    triangles_shown += mesh_triangles[static_cast<size_t>(mesh_number)];
    ++node_count;
    return static_cast<int>(nodes.size()) - 1;
}

int ModelFile::pivot(const std::string& name, const mat4& at, int above)
{
    nodes.push_back({"", std::format("\"name\": \"{}\"", name) + as_turn_and_place(below(above, at)), above, at, moves_from_the_start ? ends.size() : std::max<size_t>(ends.size(), 1)});
    return static_cast<int>(nodes.size()) - 1;
}

int ModelFile::skin(const std::vector<Joint>& joints)
{
    std::string list;
    std::vector<mat4> inverse_binds;
    for (const Joint& j : joints) {
        list += std::format("{}{}", list.empty() ? "" : ", ", j.node);
        inverse_binds.push_back(glm::inverse(j.bind));
    }
    const int binds = accessor(view(inverse_binds.data(), inverse_binds.size() * sizeof(mat4)), inverse_binds.size(), "MAT4", 5126);
    skins += std::format("{}\n    {{\"joints\": [{}], \"inverseBindMatrices\": {}}}", skin_count ? "," : "", list, binds);
    return skin_count++;
}

void ModelFile::bent_node(const std::string& name, int mesh_number, int skin_number)
{
    nodes.push_back({"", std::format("\"name\": \"{}\", \"mesh\": {}, \"skin\": {}", name, mesh_number, skin_number), -1, mat4(1), moves_from_the_start ? ends.size() : std::max<size_t>(ends.size(), 1)});
    triangles_shown += mesh_triangles[static_cast<size_t>(mesh_number)];
    ++node_count;
}

int ModelFile::keys_accessor(const std::vector<float>& numbers, const char* type, size_t count, const std::string& extra)
{
    return accessor(view(numbers.data(), numbers.size() * sizeof(float)), count, type, 5126, extra);
}

void ModelFile::animation(const std::string& name, const std::vector<float>& times, const std::vector<Turning>& things, const std::vector<Shifting>& shifts)
{
    const int input = keys_accessor(times, "SCALAR", times.size(), std::format(", \"min\": [{}], \"max\": [{}]", times.front(), times.back()));
    int at_once = -1;                     // the times of what has only one key
    std::string samplers, channels;
    int count = 0;
    const auto channel = [&](int node, const char* path, const char* type, const std::vector<float>& numbers, size_t keys, bool curved) {
        if (keys == 1 && at_once < 0) at_once = keys_accessor({times.front()}, "SCALAR", 1, std::format(", \"min\": [{0}], \"max\": [{0}]", times.front()));
        samplers += std::format("{}\n      {{\"input\": {}, \"output\": {}, \"interpolation\": \"{}\"}}", count ? "," : "", keys == 1 ? at_once : input, keys_accessor(numbers, type, (curved ? 3 : 1) * keys), curved ? "CUBICSPLINE" : "LINEAR");
        channels += std::format("{}\n      {{\"sampler\": {}, \"target\": {{\"node\": {}, \"path\": \"{}\"}}}}", count ? "," : "", count, node, path);
        ++count;
    };
    // Per key: the slope before it, its value, the slope after it; or the value alone.
    for (const Turning& t : things) {
        std::vector<float> numbers;
        const auto add = [&](const glm::quat& q) { numbers.insert(numbers.end(), {q.x, q.y, q.z, q.w}); };
        for (size_t k = 0; k < t.values.size(); ++k) {
            if (t.slopes.empty()) add(t.values[k]);
            else add(t.slopes[k]), add(t.values[k]), add(t.slopes[k]);
        }
        channel(t.node, "rotation", "VEC4", numbers, t.values.size(), !t.slopes.empty());
    }
    for (const Shifting& s : shifts) {
        std::vector<float> numbers;
        const auto add = [&](const vec3& v) { numbers.insert(numbers.end(), {v.x, v.y, v.z}); };
        for (size_t k = 0; k < s.values.size(); ++k) {
            if (s.slopes.empty()) add(s.values[k]);
            else add(s.slopes[k]), add(s.values[k]), add(s.slopes[k]);
        }
        channel(s.node, "translation", "VEC3", numbers, s.values.size(), !s.slopes.empty());
    }
    animations += std::format("{}\n    {{\"name\": \"{}\", \"samplers\": [{}\n    ], \"channels\": [{}\n    ]}}", animation_count++ ? "," : "", name, samplers, channels);
}

void ModelFile::object(const std::string& name, const std::vector<Part>& parts, const mat4& at) { node(name, mesh(name, parts), at); }

void ModelFile::next_file(const std::string& next)
{
    ends.push_back(end());
    bins.emplace_back();
    suffix = next;
}

std::string ModelFile::json(const std::string& name, const std::string& generator, size_t file, const std::vector<End>& all, const std::string& shared) const
{
    const bool still = file == 0 && !moves_from_the_start;
    const auto has = [&](const Node& n) { return still ? !n.still.empty() : n.since <= file; };
    std::string roots, list, buffers;
    std::vector<std::string> children(nodes.size());
    int number = 0;
    for (size_t i = 0; i < nodes.size(); ++i) {
        if (!has(nodes[i])) continue;
        std::string& of = still || nodes[i].above < 0 ? roots : children[static_cast<size_t>(nodes[i].above)];
        of += std::format("{}{}", of.empty() ? "" : ", ", number++);
    }
    for (size_t i = 0; i < nodes.size(); ++i) {
        if (!has(nodes[i])) continue;
        list += std::format("{}\n    {{{}{}}}", list.empty() ? "" : ",", still ? nodes[i].still : nodes[i].moving, children[i].empty() ? "" : ", \"children\": [" + children[i] + "]");
    }
    for (size_t i = 0; i <= file; ++i) buffers += std::format("{}{{\"uri\": \"{}{}.bin\", \"byteLength\": {}}}", i ? ", " : "", (i < file ? shared : "") + name, all[i].suffix, bins[i].size());
    const End& e = all[file];
    const auto part = [](const std::string& text, size_t length) { return std::string_view(text).substr(0, length); };
    // Pictures of the earlier files lie where those do.
    std::string pictures = images.substr(0, e.images);
    if (!shared.empty()) {
        for (size_t at = pictures.rfind("\"textures/", all[file - 1].images); at != std::string::npos; at = at ? pictures.rfind("\"textures/", at - 1) : std::string::npos) pictures.insert(at + 1, shared);
    }
    const auto optional = [&](const char* what, const std::string& text, size_t length) { return length ? std::format("  \"{}\": [{}\n  ],\n", what, part(text, length)) : ""; };
    return std::format(
        "{{\n  \"asset\": {{\"version\": \"2.0\", \"generator\": \"vkplay tools/{}\"}},\n"
        "  \"extensionsUsed\": [\"KHR_materials_emissive_strength\", \"KHR_mesh_quantization\"{}],\n  \"extensionsRequired\": [\"KHR_mesh_quantization\"{}],\n  \"scene\": 0,\n  \"scenes\": [{{\"nodes\": [{}]}}],\n"
        "{}{}  \"nodes\": [{}\n  ],\n  \"materials\": [{}\n  ],\n"
        "  \"samplers\": [{{\"magFilter\": 9729, \"minFilter\": 9987, \"wrapS\": 10497, \"wrapT\": 10497}}],\n"
        "  \"images\": [{}\n  ],\n  \"textures\": [{}\n  ],\n  \"meshes\": [{}\n  ],\n  \"accessors\": [{}\n  ],\n"
        "  \"bufferViews\": [{}\n  ],\n  \"buffers\": [{}]\n}}\n",
        generator, extensions(), has_places ? kPlacesWanted : "", roots, optional("animations", animations, e.animations), optional("skins", skins, e.skins), list, part(materials, e.materials), pictures,
        part(textures, e.textures), part(meshes, e.meshes), part(accessors, e.accessors), part(views, e.views), buffers);
}

bool ModelFile::write(const std::filesystem::path& dir, const std::string& name, const std::string& generator) const
{
    std::vector<End> all = ends;
    all.push_back(end());
    for (size_t i = 0; i < all.size(); ++i) {
        const std::string text = json(name, generator, i, all), file = name + all[i].suffix;
        if (!write_file(dir / (file + ".gltf"), text.data(), text.size()) || !write_file(dir / (file + ".bin"), bins[i].data(), bins[i].size())) return false;
    }
    return true;
}

bool ModelFile::write_last(const std::filesystem::path& dir, const std::string& shared, const std::string& name, const std::string& generator) const
{
    std::vector<End> all = ends;
    all.push_back(end());
    const std::string text = json(name, generator, all.size() - 1, all, shared), file = name + all.back().suffix;
    return write_file(dir / (file + ".gltf"), text.data(), text.size()) && write_file(dir / (file + ".bin"), bins.back().data(), bins.back().size());
}

// ---- A file that goes on where another one ends ---------------------------------

namespace {

// Where the bracket at `open` is closed, for text that a program of ours has written. Brackets in names do not count.
size_t closing(const std::string& text, size_t open)
{
    int depth = 0;
    bool in_name = false;
    for (size_t i = open; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '"') in_name = !in_name;
        if (in_name) continue;
        if (c == '[' || c == '{') ++depth;
        if ((c == ']' || c == '}') && --depth == 0) return i;
    }
    return std::string::npos;
}

// What is between the brackets of the list `name` at the top of the file.
std::string list_of(const std::string& text, const std::string& name)
{
    const size_t at = text.find("\n  \"" + name + "\": [");
    if (at == std::string::npos) return "";
    const size_t open = text.find('[', at), close = closing(text, open);
    if (close == std::string::npos) return "";
    std::string inside = text.substr(open + 1, close - open - 1);
    while (!inside.empty() && (inside.back() == ' ' || inside.back() == '\n')) inside.pop_back();
    return inside;
}

// Calls each(entry) for every {...} of such a list.
template <typename Each>
int for_each_entry(const std::string& list, const Each& each)
{
    int count = 0;
    for (size_t at = list.find('{'); at != std::string::npos; at = list.find('{', at)) {
        const size_t end = closing(list, at);
        if (end == std::string::npos) break;
        each(list.substr(at, end - at + 1), count++);
        at = end;
    }
    return count;
}

std::string word_after(const std::string& entry, const std::string& key)
{
    const size_t at = entry.find("\"" + key + "\": \"");
    if (at == std::string::npos) return "";
    const size_t from = at + key.size() + 5;
    return entry.substr(from, entry.find('"', from) - from);
}

}   // namespace

// book-begin: begin-with
bool ModelFile::begin_with(const std::filesystem::path& gltf, const std::string& shared, const std::set<std::string>& without)
{
    std::ifstream in(gltf, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (text.find("\"generator\": \"vkplay tools/") == std::string::npos) {
        std::printf("not a file of ours: %s\n", gltf.string().c_str());
        return false;
    }
    const auto nothing = [](const std::string&, int) {};
    views = list_of(text, "bufferViews"), view_count = for_each_entry(views, nothing);
    accessors = list_of(text, "accessors"), accessor_count = for_each_entry(accessors, nothing);
    meshes = list_of(text, "meshes"), mesh_count = for_each_entry(meshes, [&](const std::string& entry, int number) { earlier_meshes[word_after(entry, "name")].push_back(number); });
    skins = list_of(text, "skins"), skin_count = for_each_entry(skins, nothing);
    animations = list_of(text, "animations"), animation_count = for_each_entry(animations, nothing);
    textures = list_of(text, "textures"), for_each_entry(textures, nothing);
    mesh_triangles.assign(static_cast<size_t>(mesh_count), 0);

    material_index.clear(), image_index.clear();
    materials = list_of(text, "materials");
    material_count = for_each_entry(materials, [&](const std::string& entry, int number) { material_index[word_after(entry, "name")] = number; });
    // Pictures and .bin files stay where they are.
    images.clear();
    image_count = for_each_entry(list_of(text, "images"), [&](const std::string& entry, int number) {
        const std::string uri = word_after(entry, "uri");
        images += std::format("{}\n    {{\"uri\": \"{}{}\"}}", number ? "," : "", shared, uri);
        image_index[uri.substr(uri.rfind('/') + 1)] = number;
    });
    earlier = {};
    earlier.buffer_count = for_each_entry(list_of(text, "buffers"), [&](std::string entry, int number) {
        entry.insert(entry.find("\"uri\": \"") + 8, shared);
        earlier.buffers += (number ? ", " : "") + entry;
    });
    earlier.node_count = for_each_entry(list_of(text, "nodes"), [&](std::string entry, int number) {
        if (without.contains(word_after(entry, "name"))) {
            const size_t mesh_at = entry.find(", \"mesh\": "), end = entry.find_first_of(",}", mesh_at + 2);
            if (mesh_at != std::string::npos) entry.erase(mesh_at, end - mesh_at);
        }
        earlier.nodes += std::format("{}\n    {}", number ? "," : "", entry);
    });
    const std::string roots = "\"scenes\": [{\"nodes\": [";
    const size_t from = text.find(roots) + roots.size();
    earlier.roots = text.substr(from, text.find(']', from) - from);
    has_panes = text.find("KHR_materials_transmission") != std::string::npos;
    return material_count > 0 && image_count > 0 && earlier.buffer_count > 0 && earlier.node_count > 0;
}
// book-end: begin-with

bool ModelFile::write_after(const std::filesystem::path& dir, const std::string& name, const std::string& generator) const
{
    std::string roots = earlier.roots, list = earlier.nodes;
    for (size_t i = 0; i < nodes.size(); ++i) {
        roots += std::format(", {}", earlier.node_count + static_cast<int>(i));
        list += std::format(",\n    {{{}}}", nodes[i].still);
    }
    const auto file_of = [&](size_t bin) { return bin == 0 ? name + ".bin" : std::format("{}_{}.bin", name, bin + 1); };
    std::string buffers = earlier.buffers;
    for (size_t i = 0; i < bins.size(); ++i) buffers += std::format(", {{\"uri\": \"{}\", \"byteLength\": {}}}", file_of(i), bins[i].size());
    const auto optional = [](const char* what, const std::string& text) { return text.empty() ? "" : std::format("  \"{}\": [{}\n  ],\n", what, text); };
    const std::string text = std::format(
        "{{\n  \"asset\": {{\"version\": \"2.0\", \"generator\": \"vkplay tools/{}\"}},\n"
        "  \"extensionsUsed\": [\"KHR_materials_emissive_strength\", \"KHR_mesh_quantization\"{}],\n  \"extensionsRequired\": [\"KHR_mesh_quantization\"{}],\n  \"scene\": 0,\n  \"scenes\": [{{\"nodes\": [{}]}}],\n"
        "{}{}  \"nodes\": [{}\n  ],\n  \"materials\": [{}\n  ],\n"
        "  \"samplers\": [{{\"magFilter\": 9729, \"minFilter\": 9987, \"wrapS\": 10497, \"wrapT\": 10497}}],\n"
        "  \"images\": [{}\n  ],\n  \"textures\": [{}\n  ],\n  \"meshes\": [{}\n  ],\n  \"accessors\": [{}\n  ],\n"
        "  \"bufferViews\": [{}\n  ],\n  \"buffers\": [{}]\n}}\n",
        generator, extensions(), has_places ? kPlacesWanted : "", roots, optional("animations", animations), optional("skins", skins), list, materials, images,
        textures, meshes, accessors, views, buffers);
    for (size_t i = 0; i < bins.size(); ++i) if (!write_file(dir / file_of(i), bins[i].data(), bins[i].size())) return false;
    return write_file(dir / (name + ".gltf"), text.data(), text.size());
}
