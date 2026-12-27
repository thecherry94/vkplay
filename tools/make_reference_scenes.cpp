// Writes the scenes the path tracers are judged by: <dir>/<name>.gltf, each a
// single file.
//   make_reference_scenes <dir>          (the committed ones: assets/models/reference)
//   make_reference_scenes --layers <n> <file.gltf>    n sheets that are nothing but hole, one behind
//                                        the other: how many holes may a ray meet? (made by the tests)
//
// With an answer known without tracing (src/base/reference/exact.cpp
// describes them a second time, on purpose without sharing code):
//   floor    twelve 1 m tiles in one plane, 4 along x, 3 along z, around the
//            origin: nothing can shade or light anything else
//   furnace  shapes that reflect all light: in uniform light they vanish
//   furnace_rough    the same of rough metals, for the light between microfacets
//   sphere   closed, radius 1, glowing, grey, seen from inside
//   squares  two 1 m squares facing each other 1 m apart, both glowing
//   mirror   a smooth metal on the ground in front of a board of four colours
//   panes    thin glass, five times, 100 m apart so that nothing knows of the
//            others: between sun and ground, one and two before a glowing wall,
//            alone in the air, between a lamp and the ground; and, without such
//            an answer, close between a large lamp and rough metal
// Small mixtures, for comparing two path tracers:
//   corner   a white box between a red and a green wall: light that bounced
//   bare     things without a skin and things with one, but no leaves
//   round    round things of few triangles in the sun: a pillar, a ball, a cloth that bends two ways, a box shaded as if it were round; and far
//            away a pillar whose light is known
//   leaves   a leaf, soil without a skin, leaves of white and red; and far away a wall and a floor behind leaves
//   sheet    a sheet with holes, seen from below; a wall with a normal map;
//            a sphere with smoothed normals
//   metals   blocks from smooth to rough (metals up to roughness 0.3)
//   rough    the same with rough metals, which need the correction for
//            multiple scattering
//   panel    a closed room lit by a glowing sheet only
//   relief   normal maps on objects stretched unevenly, one of them mirrored,
//            with the texture lying askew on them
//   bumps    a white floor with dents and bumps, seen so flat that many of them
//            turn away: three metals from smooth to rough
//   lamps    an open room lit by small lamps of every awkward kind: strong and
//            weak, scaled, mirrored, with a picture, with holes
//   bodies   two lamps without triangles (KHR_lights_punctual), each in a ball that glows as much as the lamp gives light: over a rough floor, one like
//            water and one of metal. The reference on the CPU knows nothing of the lamps and finds the balls
//   worn     a wall, a door and crates that look used (not for the reference on the CPU, which knows no wear)
//   glass    a room with panes: tinted, clear, two in a row, one with a picture,
//            a rough one, a hood of glass over a lamp
// Not for the reference, but for paths that read coarser textures after a bounce:
//   mosaic   floor and wall of small tiles, half of them metal, from textures
//            of 1024 texels a side; plain walls that show what the tiles
//            reflect, and a mirror
// Nor for this, but for the real-time paths, which look through what is smooth:
//   water    three strips of ground side by side, like water, a little rougher,
//            and gold; in white light they show how much they reflect
//   puddles  wet ground that is water in every second place, a hand wide
//   pond     a small lake, with stones at its edge and a far shore
//   far      black water, polished metal beside it, and a dark wall 1.5 km behind both, for the air between them
//   eyes     smooth dark balls the size of a few pixels, a chrome pipe, and small strong lamps behind the camera: lamps in the balls flash
// And two environment pictures for the renderer, white.hdr (1 everywhere) and
// black.hdr.
//
// Everything but `round` and a few balls is made of flat pieces without vertex
// normals, so shading normal and plane agree. All single sheets have two
// sides. Emission is given with KHR_materials_emissive_strength.
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace {

using glm::vec2;
using glm::vec3;

std::string base64(const std::vector<uint8_t>& bytes)
{
    static const char* kDigits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string text;
    for (size_t i = 0; i < bytes.size(); i += 3) {
        uint32_t v = 0;
        for (size_t k = 0; k < 3; ++k) v = v << 8 | (i + k < bytes.size() ? bytes[i + k] : 0u);
        for (size_t k = 0; k < 4; ++k) text += i + k > bytes.size() ? '=' : kDigits[v >> (18 - 6 * k) & 63];
    }
    return text;
}

struct Mesh {
    std::vector<vec3> positions, normals;   // normals may be empty: flat
    std::vector<vec2> uvs;                  // may be empty
    std::vector<uint16_t> indices;
};

struct Look {
    vec3 base = vec3(1.0f);
    float metallic = 0.0f, roughness = 1.0f;
    vec3 emission = vec3(0.0f);
    int base_texture = -1, metal_rough_texture = -1, normal_texture = -1, emission_texture = -1;
    bool masked = false;
    float pane = 0.0f;                      // thin glass: its index of refraction
    float clear = 0.0f;                     // a closed body that bends light: likewise; base is what a centimetre leaves
    float leaf = 0.0f;                      // this share of the light inside comes out on the far side,
    vec3 leaf_tint = vec3(1.0f);            //   in the base colour times this
    bool bare = false;                      // without a skin that mirrors
    float age = 0.0f, pale = 0.0f, rust = 0.0f, porosity = 0.0f;     // how used it looks (base/ages.h)
};

struct File {
    std::vector<uint8_t> bin;
    std::string views, accessors, meshes, nodes, materials, images, textures;
    bool has_panes = false, has_clear = false, has_leaves = false;
    int view_count = 0, accessor_count = 0, mesh_count = 0, material_count = 0, texture_count = 0, light_count = 0;
    std::string lights;                 // without triangles; `add` places them, as part of a node

    static void next(std::string& list, const std::string& item) { list += (list.empty() ? "\n    " : ",\n    ") + item; }

    int view(const void* data, size_t size)
    {
        while (bin.size() % 4 != 0) bin.push_back(0);
        const size_t at = bin.size();
        bin.resize(at + size);
        std::memcpy(bin.data() + at, data, size);
        next(views, std::format("{{\"buffer\": 0, \"byteOffset\": {}, \"byteLength\": {}}}", at, size));
        return view_count++;
    }

    template <typename T>
    int accessor(const std::vector<T>& data, const char* type, int component, const std::string& more = "")
    {
        next(accessors, std::format("{{\"bufferView\": {}, \"componentType\": {}, \"count\": {}, \"type\": \"{}\"{}}}",
                                    view(data.data(), data.size() * sizeof(T)), component, data.size(), type, more));
        return accessor_count++;
    }

    int material(const Look& look)
    {
        std::string pbr = std::format("\"baseColorFactor\": [{}, {}, {}, 1], \"metallicFactor\": {}, \"roughnessFactor\": {}",
                                      look.base.r, look.base.g, look.base.b, look.metallic, look.roughness);
        if (look.base_texture >= 0) pbr += std::format(", \"baseColorTexture\": {{\"index\": {}}}", look.base_texture);
        if (look.metal_rough_texture >= 0) pbr += std::format(", \"metallicRoughnessTexture\": {{\"index\": {}}}", look.metal_rough_texture);
        std::string text = "{\"doubleSided\": true, \"pbrMetallicRoughness\": {" + pbr + "}";
        if (look.normal_texture >= 0) text += std::format(", \"normalTexture\": {{\"index\": {}}}", look.normal_texture);
        if (look.emission_texture >= 0) text += std::format(", \"emissiveTexture\": {{\"index\": {}}}", look.emission_texture);
        if (look.masked) text += ", \"alphaMode\": \"MASK\", \"alphaCutoff\": 0.5";
        if (look.age > 0.0f) text += std::format(", \"extras\": {{\"porosity\": {}, \"age\": {}, \"pale\": {}, \"rust\": {}}}", look.porosity, look.age, look.pale, look.rust);
        else if (look.porosity > 0.0f) text += std::format(", \"extras\": {{\"porosity\": {}}}", look.porosity);
        const float most = std::max({look.emission.r, look.emission.g, look.emission.b});
        if (most > 0.0f) {
            const vec3 e = look.emission / most;
            text += std::format(", \"emissiveFactor\": [{}, {}, {}], \"extensions\": {{\"KHR_materials_emissive_strength\": "
                                "{{\"emissiveStrength\": {}}}}}", e.r, e.g, e.b, most);
        }
        if (look.pane > 0.0f) {
            has_panes = true;
            text += std::format(", \"extensions\": {{\"KHR_materials_transmission\": {{\"transmissionFactor\": 1}}, "
                                "\"KHR_materials_ior\": {{\"ior\": {}}}}}", look.pane);
        }
        if (look.clear > 0.0f) {
            has_panes = has_clear = true;
            text = std::format("{{\"pbrMetallicRoughness\": {{\"metallicFactor\": 0, \"roughnessFactor\": 0}}, \"extensions\": {{"
                               "\"KHR_materials_transmission\": {{\"transmissionFactor\": 1}}, \"KHR_materials_ior\": {{\"ior\": {}}}, "
                               "\"KHR_materials_volume\": {{\"thicknessFactor\": 1, \"attenuationDistance\": 0.01, \"attenuationColor\": [{}, {}, {}]}}}}",
                               look.clear, look.base.r, look.base.g, look.base.b);
        }
        if (look.leaf > 0.0f || look.bare) {
            has_leaves = true;
            const vec3 through = look.base * look.leaf_tint;
            const std::string picture = look.base_texture >= 0 ? std::format(", \"diffuseTransmissionColorTexture\": {{\"index\": {}}}", look.base_texture) : "";
            text += std::format(", \"extensions\": {{\"KHR_materials_specular\": {{\"specularFactor\": {}}}, \"KHR_materials_diffuse_transmission\": "
                                "{{\"diffuseTransmissionFactor\": {}, \"diffuseTransmissionColorFactor\": [{}, {}, {}]{}}}}}",
                                look.bare ? 0 : 1, look.leaf, through.r, through.g, through.b, picture);
        }
        next(materials, text + "}");
        return material_count++;
    }

    // `placed`: "scale" and the like, for the node. `marks`: those it leaves on a wall, six numbers each.
    void add(const Mesh& mesh, const Look& look, const char* name, const std::string& placed = "", const std::string& marks = "")
    {
        vec3 lo(1e9f), hi(-1e9f);
        for (vec3 p : mesh.positions) {
            lo = glm::min(lo, p);
            hi = glm::max(hi, p);
        }
        std::string attributes = std::format("\"POSITION\": {}", accessor(mesh.positions, "VEC3", 5126,
            std::format(", \"min\": [{}, {}, {}], \"max\": [{}, {}, {}]", lo.x, lo.y, lo.z, hi.x, hi.y, hi.z)));
        if (!mesh.normals.empty()) attributes += std::format(", \"NORMAL\": {}", accessor(mesh.normals, "VEC3", 5126));
        if (!mesh.uvs.empty()) attributes += std::format(", \"TEXCOORD_0\": {}", accessor(mesh.uvs, "VEC2", 5126));
        const int indices = accessor(mesh.indices, "SCALAR", 5123);
        next(meshes, std::format("{{\"primitives\": [{{\"attributes\": {{{}}}, \"indices\": {}, \"material\": {}}}]{}}}", attributes,
                                 indices, material(look), marks.empty() ? "" : ", \"extras\": {\"marks\": [" + marks + "]}"));
        next(nodes, std::format("{{\"name\": \"{}\", \"mesh\": {}{}}}", name, mesh_count++, placed.empty() ? "" : ", " + placed));
    }

    // size x size pixels, colour(x, y) with (0, 0) the top left one.
    int texture(int size, bool nearest, const std::function<glm::u8vec4(int, int)>& colour)
    {
        std::vector<uint8_t> pixels, png;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                const glm::u8vec4 c = colour(x, y);
                pixels.insert(pixels.end(), {c.r, c.g, c.b, c.a});
            }
        }
        stbi_write_png_to_func(
            [](void* out, void* data, int n) {
                auto* to = static_cast<std::vector<uint8_t>*>(out);
                to->insert(to->end(), static_cast<uint8_t*>(data), static_cast<uint8_t*>(data) + n);
            },
            &png, size, size, 4, pixels.data(), size * 4);
        next(images, std::format("{{\"bufferView\": {}, \"mimeType\": \"image/png\"}}", view(png.data(), png.size())));
        next(textures, std::format("{{\"source\": {}, \"sampler\": {}}}", texture_count, nearest ? 1 : 0));
        return texture_count++;
    }

    bool write(const std::filesystem::path& file) const
    {
        std::string scene_nodes;
        for (int i = 0; i < mesh_count; ++i) scene_nodes += (i ? ", " : "") + std::to_string(i);
        std::string json = "{\n  \"asset\": {\"version\": \"2.0\", \"generator\": \"vkplay tools/make_reference_scenes\"},\n"
                           "  \"extensionsUsed\": [\"KHR_materials_emissive_strength\"" +
                           std::string(has_panes ? ", \"KHR_materials_transmission\", \"KHR_materials_ior\"" : "") + (has_clear ? ", \"KHR_materials_volume\"" : "") +
                           (has_leaves ? ", \"KHR_materials_specular\", \"KHR_materials_diffuse_transmission\"" : "") + (lights.empty() ? "" : ", \"KHR_lights_punctual\"") + "],\n"
                           + (lights.empty() ? "" : "  \"extensions\": {\"KHR_lights_punctual\": {\"lights\": [" + lights + "\n  ]}},\n") +
                           "  \"scene\": 0,\n  \"scenes\": [{\"nodes\": [" + scene_nodes + "]}],\n";
        const auto list = [&json](const char* name, const std::string& items) {
            if (!items.empty()) json += std::format("  \"{}\": [{}\n  ],\n", name, items);
        };
        list("nodes", nodes);
        list("meshes", meshes);
        list("materials", materials);
        if (texture_count > 0) {
            json += "  \"samplers\": [{\"magFilter\": 9729, \"minFilter\": 9987}, {\"magFilter\": 9728, \"minFilter\": 9987}],\n";
        }
        list("textures", textures);
        list("images", images);
        list("accessors", accessors);
        list("bufferViews", views);
        json += std::format("  \"buffers\": [{{\"byteLength\": {}, \"uri\": \"data:application/octet-stream;base64,{}\"}}]\n}}\n",
                            bin.size(), base64(bin));
        std::ofstream out(file, std::ios::binary);
        out << json;
        out.close();
        if (!out) std::printf("cannot write %s\n", file.string().c_str());
        return bool(out);
    }
};

// A sheet from one corner along two edges; seen from the side where
// `along_u` x `along_v` points away. The texture's u runs along the first
// edge, v against the second (upwards in the picture).
Mesh sheet(vec3 corner, vec3 along_u, vec3 along_v)
{
    return {.positions = {corner, corner + along_u, corner + along_u + along_v, corner + along_v},
            .uvs = {{0, 1}, {1, 1}, {1, 0}, {0, 0}},
            .indices = {0, 1, 2, 0, 2, 3}};
}

void append(Mesh& mesh, const Mesh& more)
{
    const uint16_t first = uint16_t(mesh.positions.size());
    mesh.positions.insert(mesh.positions.end(), more.positions.begin(), more.positions.end());
    mesh.uvs.insert(mesh.uvs.end(), more.uvs.begin(), more.uvs.end());
    for (uint16_t i : more.indices) mesh.indices.push_back(uint16_t(first + i));
}

// Turned about the vertical through its middle; the first side is the top.
Mesh box(vec3 middle, vec3 size, float degrees, bool open_top = false)
{
    const float a = glm::radians(degrees);
    const vec3 x = vec3(std::cos(a), 0, -std::sin(a)) * size.x, y = vec3(0, size.y, 0), z = vec3(std::sin(a), 0, std::cos(a)) * size.z;
    const vec3 o = middle - (x + y + z) * 0.5f;
    Mesh mesh;
    if (!open_top) append(mesh, sheet(o + y + z, x, -z));
    append(mesh, sheet(o, x, z));
    append(mesh, sheet(o + z, x, y));
    append(mesh, sheet(o + x, -x, y));
    append(mesh, sheet(o, z, y));
    append(mesh, sheet(o + x + z, -z, y));
    return mesh;
}

// An icosahedron, every triangle split into four `splits` times, facing in
// or out.
Mesh ball(vec3 middle, float radius, int splits, bool inwards, bool smooth)
{
    const float t = (1.0f + std::sqrt(5.0f)) / 2.0f;
    std::vector<vec3> p = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t},
                           {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    std::vector<uint16_t> tri = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8,
                                 3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1};
    for (vec3& v : p) v = glm::normalize(v);
    for (int s = 0; s < splits; ++s) {
        std::map<std::pair<uint16_t, uint16_t>, uint16_t> middles;
        const auto between = [&](uint16_t a, uint16_t b) {
            const auto [it, added] = middles.try_emplace(std::minmax(a, b), uint16_t(p.size()));
            if (added) p.push_back(glm::normalize(p[a] + p[b]));
            return it->second;
        };
        std::vector<uint16_t> finer;
        for (size_t i = 0; i < tri.size(); i += 3) {
            const uint16_t a = tri[i], b = tri[i + 1], c = tri[i + 2], ab = between(a, b), bc = between(b, c), ca = between(c, a);
            finer.insert(finer.end(), {a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca});
        }
        tri = std::move(finer);
    }
    Mesh mesh;
    for (vec3 v : p) {
        mesh.positions.push_back(middle + v * radius);
        if (smooth) mesh.normals.push_back(inwards ? -v : v);
    }
    for (size_t i = 0; i < tri.size(); i += 3) {
        if (inwards) std::swap(tri[i + 1], tri[i + 2]);
    }
    mesh.indices = std::move(tri);
    return mesh;
}

glm::u8vec4 stored_normal(vec3 n)
{
    n = glm::normalize(n) * 127.5f + 127.5f;
    return {uint8_t(std::lround(n.x)), uint8_t(std::lround(n.y)), uint8_t(std::lround(n.z)), 255};
}

// Dents and bumps leaning up to about 25 degrees, smooth, so that it hardly
// matters how textures are interpolated.
glm::u8vec4 bumps_at(int x, int y)
{
    const float a = (float(x) + 0.5f) / 64.0f * 12.5663706f, b = (float(y) + 0.5f) / 64.0f * 6.28318531f;
    return stored_normal({0.45f * std::sin(a), 0.35f * std::sin(b), 1.0f});
}

File make_floor()
{
    File f;
    const int leaning_u = f.texture(4, true, [](int, int) { return glm::u8vec4(171, 128, 247, 255); });   // 20 degrees towards +u
    const int leaning_up = f.texture(4, true, [](int, int) { return glm::u8vec4(128, 171, 247, 255); });  // 20 degrees, picture's up
    const int colour = f.texture(4, true, [](int, int) { return glm::u8vec4(188, 128, 64, 255); });
    const int metal_rough = f.texture(4, true, [](int, int) { return glm::u8vec4(0, 153, 51, 255); });    // roughness 0.6, metalness 0.2
    const Look looks[12] = {
        {.base = vec3(0.5f), .roughness = 1.0f},
        {.base = vec3(0.9f), .roughness = 0.5f},
        {.base = {0.8f, 0.2f, 0.1f}, .roughness = 0.3f},
        {.base = vec3(0.0f), .roughness = 0.2f},
        {.base = vec3(1.0f), .metallic = 1.0f, .roughness = 0.3f},
        {.base = {1.0f, 0.77f, 0.34f}, .metallic = 1.0f, .roughness = 0.2f},
        {.base = vec3(0.9f), .metallic = 1.0f, .roughness = 0.6f},
        {.base = vec3(0.9f), .metallic = 1.0f, .roughness = 1.0f},
        {.base = {0.3f, 0.6f, 0.9f}, .metallic = 0.5f, .roughness = 0.5f},
        {.base = vec3(0.8f), .roughness = 0.6f, .normal_texture = leaning_u},
        {.base = vec3(0.9f), .metallic = 1.0f, .roughness = 0.3f, .normal_texture = leaning_up},
        {.base = vec3(1.0f), .metallic = 1.0f, .roughness = 1.0f, .base_texture = colour, .metal_rough_texture = metal_rough},
    };
    for (int i = 0; i < 12; ++i) {
        f.add(sheet({float(i % 4) - 2.0f, 0.0f, float(i / 4) - 0.5f}, {1, 0, 0}, {0, 0, -1}), looks[i], "tile");
    }
    return f;
}

File make_furnace()
{
    File f;
    const Look plastic = {.roughness = 0.0f}, metal = {.metallic = 1.0f, .roughness = 0.0f};
    f.add(box({-1.2f, 0.6f, 0.0f}, vec3(0.8f), 30.0f), plastic, "plastic box");
    f.add(box({-0.1f, 0.5f, -0.6f}, vec3(0.8f), 20.0f), metal, "metal box");
    f.add(box({1.1f, 0.5f, 0.0f}, {1.0f, 0.7f, 0.8f}, -15.0f, true), plastic, "open plastic box");
    f.add(box({0.1f, -0.7f, 0.4f}, {1.2f, 0.5f, 0.8f}, 10.0f, true), metal, "open metal box");
    return f;
}

// Rough white metal returns everything only if the light that bounces between
// its microfacets is put back.
File make_furnace_rough()
{
    File f;
    const auto metal = [](float roughness) { return Look{.metallic = 1.0f, .roughness = roughness}; };
    f.add(box({-1.2f, 0.6f, 0.0f}, vec3(0.8f), 30.0f), metal(0.4f), "box, roughness 0.4");
    f.add(box({-0.1f, 0.5f, -0.6f}, vec3(0.8f), 20.0f), metal(0.6f), "box, roughness 0.6");
    f.add(box({1.1f, 0.5f, 0.0f}, {1.0f, 0.7f, 0.8f}, -15.0f), metal(0.8f), "box, roughness 0.8");
    f.add(box({0.1f, -0.7f, 0.4f}, {1.2f, 0.5f, 0.8f}, 10.0f, true), metal(1.0f), "open box, roughness 1");
    return f;
}

File make_sphere()
{
    File f;
    f.add(ball({0, 0, 0}, 1.0f, 3, true, false), {.base = {0.5f, 0.3f, 0.7f}, .roughness = 1.0f, .emission = {0.5f, 0.7f, 0.3f}}, "sphere");
    return f;
}

File make_squares()
{
    File f;
    f.add(sheet({-0.5f, 0.0f, 0.5f}, {1, 0, 0}, {0, 0, -1}), {.base = {0.8f, 0.5f, 0.3f}, .roughness = 1.0f, .emission = {0.1f, 0.2f, 0.4f}}, "lower");
    f.add(sheet({-0.5f, 1.0f, -0.5f}, {1, 0, 0}, {0, 0, 1}), {.base = {0.6f, 0.9f, 0.8f}, .roughness = 0.8f, .emission = {1.0f, 0.5f, 0.2f}}, "upper");
    return f;
}

// A ball that glows and is the body of a lamp. What a small convex thing sends out in all directions together is what its surface sends, a quarter
// of that for each direction on average (Cauchy).
void lamp_with_body(File& f, vec3 place, float radius, vec3 glows)
{
    const Mesh mesh = ball(vec3(0), radius, 3, false, false);
    float area = 0;
    for (size_t i = 0; i < mesh.indices.size(); i += 3) {
        const vec3 a = mesh.positions[mesh.indices[i]], b = mesh.positions[mesh.indices[i + 1]], c = mesh.positions[mesh.indices[i + 2]];
        area += 0.5f * glm::length(glm::cross(b - a, c - a));
    }
    constexpr float kCandelaPerUnit = 13;                       // as in base/model_data.h
    const float most = std::max({glows.r, glows.g, glows.b});
    const vec3 colour = glows / most;
    f.next(f.lights, std::format("{{\"type\": \"point\", \"color\": [{}, {}, {}], \"intensity\": {}, \"extras\": {{\"radius\": {}}}}}", colour.r, colour.g, colour.b, most * area / 4 * kCandelaPerUnit, radius));
    f.add(mesh, {.base = vec3(0.0f), .roughness = 1.0f, .emission = glows}, "lamp",
          std::format("\"translation\": [{}, {}, {}], \"extensions\": {{\"KHR_lights_punctual\": {{\"light\": {}}}}}", place.x, place.y, place.z, f.light_count++));
}

File make_bodies()
{
    File f;
    f.add(sheet({-1.5f, 0, 1}, {1, 0, 0}, {0, 0, -2}), {.base = {0.7f, 0.6f, 0.5f}, .roughness = 0.9f}, "rough floor");
    f.add(sheet({-0.5f, 0, 1}, {1, 0, 0}, {0, 0, -2}), {.base = vec3(0.05f), .roughness = 0.07f}, "wet floor");
    f.add(sheet({0.5f, 0, 1}, {1, 0, 0}, {0, 0, -2}), {.base = {0.9f, 0.7f, 0.4f}, .metallic = 1.0f, .roughness = 0.3f}, "metal floor");
    f.add(sheet({-1.5f, 0, -1}, {3, 0, 0}, {0, 1.5f, 0}), {.base = {0.5f, 0.6f, 0.7f}, .roughness = 0.6f}, "wall");
    lamp_with_body(f, {-0.35f, 0.75f, -0.45f}, 0.12f, {14, 11, 7});
    lamp_with_body(f, {0.75f, 0.45f, -0.1f}, 0.08f, {6, 12, 18});
    return f;
}

File make_mirror()
{
    File f;
    f.add(sheet({-1.0f, 0.0f, 1.0f}, {2, 0, 0}, {0, 0, -2}), {.base = {0.9f, 0.6f, 0.3f}, .metallic = 1.0f, .roughness = 0.0f}, "mirror");
    const vec3 colours[4] = {{1, 0.1f, 0.1f}, {0.1f, 2, 0.1f}, {0.1f, 0.1f, 3}, {1, 1, 0.1f}};   // lower left, lower right, upper left, upper right
    for (int i = 0; i < 4; ++i) {
        f.add(sheet({float(i % 2) - 1.0f, 0.2f + float(i / 2), -1.5f}, {1, 0, 0}, {0, 1, 0}),
              {.base = vec3(0.0f), .metallic = 1.0f, .roughness = 0.0f, .emission = colours[i]}, "board");
    }
    return f;
}

File make_corner()
{
    File f;
    f.add(sheet({-2, 0, 2}, {4, 0, 0}, {0, 0, -4}), {.base = vec3(0.7f), .roughness = 0.9f}, "floor");
    f.add(sheet({-2, 0, -2}, {4, 0, 0}, {0, 2.5f, 0}), {.base = {0.75f, 0.08f, 0.06f}, .roughness = 0.9f}, "red wall");
    f.add(sheet({-2, 0, 2}, {0, 0, -4}, {0, 2.5f, 0}), {.base = {0.08f, 0.6f, 0.1f}, .roughness = 0.9f}, "green wall");
    f.add(box({-0.6f, 0.55f, -0.6f}, {1.0f, 1.1f, 1.0f}, 25.0f), {.base = vec3(0.85f), .roughness = 0.5f}, "white box");
    return f;
}

// '#' is solid. Nothing maps the pattern onto itself.
constexpr const char* kHoles[8] = {"########", "#....###", "#.######", "#...##.#", "#.######", "#.###..#", "#####..#", "########"};

File make_sheet()
{
    File f;
    const int checks = f.texture(8, true, [](int x, int y) {
        return (x + y) % 2 ? glm::u8vec4(230, 200, 120, 255) : glm::u8vec4(60, 90, 170, 255);
    });
    const int holes = f.texture(64, true, [](int x, int y) { return glm::u8vec4(220, 120, 60, kHoles[y / 8][x / 8] == '#' ? 255 : 0); });
    const int bumps = f.texture(64, false, bumps_at);
    f.add(sheet({-2, 0, 2}, {4, 0, 0}, {0, 0, -4}), {.base = vec3(1.0f), .roughness = 0.8f, .base_texture = checks}, "floor");
    f.add(sheet({-0.4f, 1.3f, 0.7f}, {1.6f, 0, 0}, {0, 0.7f, -1.3f}), {.roughness = 0.7f, .base_texture = holes, .masked = true}, "sheet with holes");
    // It turns its back to the camera, and its normals lean upwards. Turned round
    // for the back they lean to the ground. If that is forgotten, seen_normal
    // folds them out of the sheet, but then they still lean to the sky. On a back
    // with upright normals the two are the same.
    Mesh back = sheet({-0.75f, 0.0f, 0.5f}, {-0.6f, 0, 0}, {0, 0.6f, 0});
    back.normals.assign(back.positions.size(), glm::normalize(vec3(0, 0.6f, -1)));
    f.add(back, {.base = {0.7f, 0.7f, 0.7f}, .roughness = 0.8f}, "back of a sheet");
    f.add(sheet({-1.5f, 0.0f, -1.6f}, {3, 0, 0}, {0, 1.5f, 0}), {.base = {0.8f, 0.75f, 0.6f}, .roughness = 0.5f, .normal_texture = bumps}, "bumpy wall");
    f.add(ball({1.1f, 0.5f, 0.0f}, 0.5f, 3, false, true), {.base = {0.3f, 0.5f, 0.8f}, .roughness = 0.4f}, "smooth ball");
    return f;
}

// Where an object is stretched, the two axes of its normal map are not at
// right angles any more unless they lie along the stretching. So here the
// texture lies askew.
File make_relief()
{
    File f;
    const int bumps = f.texture(64, false, bumps_at);
    const auto askew = [](Mesh mesh) {
        mesh.uvs.clear();
        for (vec3 p : mesh.positions) mesh.uvs.push_back(vec2(p.x + p.y, p.x - p.y) * 0.8f);
        return mesh;
    };
    f.add(sheet({-2.5f, 0, 1.5f}, {5, 0, 0}, {0, 0, -4}), {.base = vec3(0.6f), .roughness = 0.9f}, "floor");
    const Look plaster = {.base = {0.8f, 0.75f, 0.65f}, .roughness = 0.4f, .normal_texture = bumps};
    f.add(askew(sheet({-0.5f, 0, 0}, {1, 0, 0}, {0, 1, 0})), plaster, "stretched wall",
          "\"translation\": [-1.15, 0.1, -1], \"scale\": [2, 1, 1]");
    f.add(askew(sheet({-0.5f, 0, 0}, {1, 0, 0}, {0, 1, 0})), plaster, "the same mirrored",
          "\"translation\": [1.15, 0.1, -1], \"scale\": [-2, 1, 1]");
    f.add(askew(ball({0, 0, 0}, 0.4f, 3, false, true)), {.base = {0.9f, 0.6f, 0.4f}, .metallic = 1.0f, .roughness = 0.4f, .normal_texture = bumps},
          "stretched ball", "\"translation\": [0, 0.7, 0], \"scale\": [2, 0.8, 1]");
    return f;
}

File make_bumps()
{
    File f;
    const int bumps = f.texture(64, false, bumps_at);
    const Look strips[3] = {{.base = vec3(1.0f), .metallic = 1.0f, .roughness = 0.12f, .normal_texture = bumps},
                            {.base = vec3(1.0f), .metallic = 1.0f, .roughness = 0.4f, .normal_texture = bumps},
                            {.base = vec3(1.0f), .metallic = 1.0f, .roughness = 0.7f, .normal_texture = bumps}};
    const char* const names[3] = {"smooth", "rougher", "rough"};
    for (int i = 0; i < 3; ++i) {
        Mesh strip = sheet({-1.5f + float(i), 0, 0}, {1, 0, 0}, {0, 0, -20});
        for (vec2& uv : strip.uvs) uv.y *= 20;
        f.add(strip, strips[i], names[i]);
    }
    // Real models have a few triangles like this one, whose normals contradict
    // them altogether: seen from above, they point away and into the ground.
    Mesh wrong = sheet({-0.35f, 0, 0.35f}, {0.7f, 0, 0}, {0, 0, -0.3f});
    wrong.normals.assign(wrong.positions.size(), glm::normalize(vec3(0.3f, -0.5f, -1.0f)));
    f.add(wrong, {.base = vec3(1.0f), .metallic = 1.0f, .roughness = 0.12f}, "normals the wrong way round");
    return f;
}

// Tiles of 16 texels with joints between them, twenty to the metre. About half
// are gold leaf, the others blue glaze. The average of the two is neither.
File make_mosaic()
{
    constexpr int kSize = 1024, kTile = 16;
    const auto chance = [](int x, int y) {    // of a tile, 0 to 255
        uint32_t h = uint32_t(x / kTile) * 0x9E3779B1u ^ uint32_t(y / kTile) * 0x85EBCA77u;
        h = (h ^ (h >> 15)) * 0xC2B2AE3Du;
        return int((h ^ (h >> 13)) >> 7 & 255);
    };
    const auto joint = [](int x, int y) { return x % kTile < 2 || y % kTile < 2; };
    File f;
    const int colour = f.texture(kSize, false, [&](int x, int y) {
        if (joint(x, y)) return glm::u8vec4(70, 64, 58, 255);
        return chance(x, y) < 128 ? glm::u8vec4(255, 214, 140, 255) : glm::u8vec4(20, 45, 110, 255);
    });
    const int metal_rough = f.texture(kSize, false, [&](int x, int y) {
        if (joint(x, y)) return glm::u8vec4(0, 255, 0, 255);
        return chance(x, y) < 128 ? glm::u8vec4(0, 90, 255, 255) : glm::u8vec4(0, 60, 0, 255);
    });
    // No tile lies quite even.
    const int leaning = f.texture(kSize, false, [&](int x, int y) {
        if (joint(x, y)) return stored_normal({0, 0, 1});
        const int c = chance(x + 7 * kTile, y + 3 * kTile);
        return stored_normal({float(c % 16) / 15.0f * 0.3f - 0.15f, float(c / 16) / 15.0f * 0.3f - 0.15f, 1.0f});
    });
    const Look tiles = {.metallic = 1.0f, .roughness = 1.0f, .base_texture = colour, .metal_rough_texture = metal_rough, .normal_texture = leaning};
    const Look plain = {.base = vec3(0.8f), .roughness = 0.9f};
    f.add(sheet({-1.6f, 0, 1.6f}, {3.2f, 0, 0}, {0, 0, -3.2f}), tiles, "floor");
    f.add(sheet({-1.6f, 0, -1.6f}, {3.2f, 0, 0}, {0, 3.2f, 0}), tiles, "back wall");
    f.add(sheet({-1.6f, 0, 1.6f}, {0, 0, -3.2f}, {0, 3.2f, 0}), plain, "left wall");
    f.add(sheet({-1.6f, 2.6f, -1.6f}, {3.2f, 0, 0}, {0, 0, 1.6f}), plain, "ceiling");
    f.add(box({0.7f, 0.6f, -0.3f}, {0.8f, 1.2f, 0.8f}, 30.0f), {.base = vec3(0.9f), .metallic = 1.0f, .roughness = 0.1f}, "mirror");
    f.add(box({-0.6f, 0.4f, -0.5f}, {0.7f, 0.8f, 0.7f}, 20.0f), plain, "white box");
    return f;
}

// Seen from +z. Three corners each: a sheet that covers all there is to see.
File make_layers(int count)
{
    File f;
    const int hole = f.texture(4, true, [](int, int) { return glm::u8vec4(255, 255, 255, 0); });
    Mesh mesh;
    for (int i = 0; i < count; ++i) {
        const float z = -0.001f * float(i);
        for (vec3 p : {vec3(-30, -10, z), vec3(30, -10, z), vec3(0, 50, z)}) {
            mesh.indices.push_back(uint16_t(mesh.positions.size()));
            mesh.positions.push_back(p);
            mesh.uvs.push_back({0.5f, 0.5f});
        }
    }
    f.add(mesh, {.base_texture = hole, .masked = true}, "layers");
    return f;
}

File make_blocks(const Look (&looks)[4])
{
    File f;
    f.add(sheet({-2.5f, 0, 1.5f}, {5, 0, 0}, {0, 0, -4}), {.base = {0.6f, 0.5f, 0.4f}, .roughness = 0.8f}, "floor");
    f.add(sheet({-2.5f, 0, -1.7f}, {5, 0, 0}, {0, 1.6f, 0}), {.base = {0.2f, 0.45f, 0.7f}, .roughness = 0.7f}, "wall");
    for (int i = 0; i < 4; ++i) {
        f.add(box({-1.65f + 1.1f * float(i), 0.45f, i % 2 ? -0.5f : -0.1f}, {0.7f, 0.9f, 0.7f}, 20.0f + 17.0f * float(i)), looks[i], "block");
    }
    return f;
}

File make_panel()
{
    File f;
    const float w = 1.5f, h = 2.4f;
    f.add(sheet({-w, 0, w}, {2 * w, 0, 0}, {0, 0, -2 * w}), {.base = vec3(0.6f), .roughness = 0.6f}, "floor");
    f.add(sheet({-w, h, -w}, {2 * w, 0, 0}, {0, 0, 2 * w}), {.base = vec3(0.8f)}, "ceiling");
    f.add(sheet({-w, 0, -w}, {2 * w, 0, 0}, {0, h, 0}), {.base = vec3(0.75f)}, "back wall");
    f.add(sheet({w, 0, w}, {-2 * w, 0, 0}, {0, h, 0}), {.base = vec3(0.75f)}, "front wall");
    f.add(sheet({-w, 0, w}, {0, 0, -2 * w}, {0, h, 0}), {.base = {0.7f, 0.1f, 0.08f}}, "red wall");
    f.add(sheet({w, 0, -w}, {0, 0, 2 * w}, {0, h, 0}), {.base = {0.1f, 0.5f, 0.12f}}, "green wall");
    f.add(sheet({-0.6f, 2.2f, -0.6f}, {1.2f, 0, 0}, {0, 0, 1.2f}), {.base = vec3(0.5f), .emission = {5.0f, 4.2f, 3.0f}}, "panel");
    f.add(box({-0.55f, 0.6f, -0.6f}, {0.7f, 1.2f, 0.7f}, 20.0f), {.base = vec3(0.8f), .roughness = 0.9f}, "white box");
    f.add(box({0.55f, 0.35f, 0.0f}, {0.7f, 0.7f, 0.7f}, -25.0f), {.base = {0.95f, 0.8f, 0.5f}, .metallic = 1.0f, .roughness = 0.3f}, "metal box");
    return f;
}

File make_lamps()
{
    File f;
    const int picture = f.texture(4, true, [](int x, int y) {
        return x == y ? glm::u8vec4(255, 230, 120, 255) : (x + y) % 3 == 0 ? glm::u8vec4(60, 90, 220, 255) : glm::u8vec4(0, 0, 0, 255);
    });
    const int holes = f.texture(64, true, [](int x, int y) { return glm::u8vec4(255, 255, 255, kHoles[y / 8][x / 8] == '#' ? 255 : 0); });
    f.add(sheet({-1.6f, 0, 1.6f}, {3.2f, 0, 0}, {0, 0, -3.2f}), {.base = vec3(0.7f), .roughness = 0.8f}, "floor");
    f.add(sheet({-1.6f, 0, -1.6f}, {3.2f, 0, 0}, {0, 2, 0}), {.base = {0.8f, 0.75f, 0.65f}}, "back wall");
    f.add(sheet({-1.6f, 0, 1.6f}, {0, 0, -3.2f}, {0, 2, 0}), {.base = {0.35f, 0.5f, 0.75f}, .roughness = 0.35f}, "blue wall");
    f.add(box({0.1f, 0.35f, -0.5f}, vec3(0.7f), 30.0f), {.base = vec3(0.8f), .roughness = 0.6f}, "white box");
    f.add(box({-0.85f, 0.25f, 0.35f}, vec3(0.5f), -20.0f), {.base = {0.95f, 0.8f, 0.5f}, .metallic = 1.0f, .roughness = 0.25f}, "metal box");
    // Low and bright, near the floor; a ball stretched by its node; a sheet
    // whose node mirrors it; one with a picture; one with holes; a large dim one.
    f.add(box({1.15f, 0.2f, 0.35f}, {0.12f, 0.3f, 0.12f}, 15.0f), {.base = vec3(0.3f), .emission = {40, 22, 9}}, "bright lamp");
    f.add(ball({-0.6f, 2.0f, -1.2f}, 0.1f, 1, false, false), {.base = vec3(0.5f), .emission = {4, 14, 11}}, "stretched ball", "\"scale\": [1.5, 0.75, 0.8]");
    f.add(sheet({-0.3f, 1.45f, -0.3f}, {0.25f, 0, 0}, {0, 0.1f, 0.2f}), {.base = vec3(0.5f), .emission = {25, 5, 12}}, "mirrored sheet", "\"scale\": [-1, 1, 1]");
    f.add(sheet({0.9f, 0.9f, -1.5f}, {0.45f, 0, 0}, {0, 0.45f, 0}), {.base = vec3(0.4f), .emission = vec3(9), .emission_texture = picture}, "picture");
    f.add(sheet({-1.4f, 1.3f, 0.2f}, {0, 0.5f, 0}, {0.35f, 0, 0.35f}),
          {.base = vec3(0.6f), .emission = {6, 5, 3}, .base_texture = holes, .masked = true}, "sheet with holes");
    f.add(sheet({0.5f, 1.9f, -1.0f}, {1, 0, 0}, {0, 0, 1}), {.base = vec3(0.6f), .emission = vec3(0.3f)}, "dim sheet");
    return f;
}

// Used things, for the renderers to agree on: a plastered wall whose foot goes down from a pavement over the kerb onto the road, with a sill, an
// iron door, crates of which only the lower one stands on the ground, and a mirror that shows some of it again. Below the roof most light has
// met one of the walls before.
File make_worn()
{
    File f;
    const Look plaster = {.base = {0.45f, 0.31f, 0.14f}, .roughness = 0.7f, .age = 0.85f, .pale = 0.30f, .porosity = 0.9f};
    const Look iron = {.base = {0.05f, 0.15f, 0.40f}, .roughness = 0.4f, .age = 0.80f, .pale = 0.10f, .rust = 0.70f};
    const Look plastic = {.base = {0.62f, 0.42f, 0.03f}, .roughness = 0.5f, .age = 0.60f, .pale = 0.10f};
    f.add(sheet({-1.6f, 0, 1.6f}, {3.2f, 0, 0}, {0, 0, -3.2f}), {.base = vec3(0.20f), .roughness = 0.9f}, "road");
    f.add(box({-0.6f, 0.056f, -0.2f}, {2.0f, 0.112f, 2.4f}, 0), {.base = {0.40f, 0.38f, 0.35f}, .roughness = 0.8f}, "pavement");
    f.add(box({0, 0.95f, -1.3f}, {3.2f, 2.2f, 0.2f}, 0), plaster, "wall");
    f.add(box({-1.7f, 0.95f, 0.1f}, {0.2f, 2.2f, 2.6f}, 0), plaster, "side wall");
    f.add(sheet({-1.6f, 2.06f, 0.25f}, {3.2f, 0, 0}, {0, 0, -1.45f}), {.base = vec3(0.6f)}, "roof");
    f.add(box({-0.75f, 1.40f, -1.15f}, {0.9f, 0.05f, 0.14f}, 0), {.base = vec3(0.5f)}, "sill", "", "-0.75, 1.375, -1.2, 0.45, 1.2, 0, -0.35, 1.36, -1.2, 0.02, 0.9, 1");
    f.add(box({0.10f, 0.112f + 0.65f, -1.18f}, {0.6f, 1.3f, 0.06f}, 0), iron, "door");
    f.add(box({0, 0.15f, 0}, {0.45f, 0.30f, 0.35f}, 0), plastic, "crate", "\"translation\": [-0.95, 0.112, -0.35], \"rotation\": [0, 0.21644, 0, 0.976296]");
    f.add(box({0, 0.15f, 0}, {0.45f, 0.30f, 0.35f}, 0), plastic, "crate on it", "\"translation\": [-0.95, 0.412, -0.35], \"rotation\": [0, 0.0871557, 0, 0.9961947]");
    f.add(sheet({1.55f, 0.1f, -1.1f}, {0, 0, 1.6f}, {0, 1.5f, 0}), {.base = vec3(0.9f), .metallic = 1.0f, .roughness = 0.04f}, "mirror");
    f.add(sheet({-0.4f, 2.0f, 0.4f}, {0.6f, 0, 0}, {0, 0, 0.6f}), {.base = vec3(0.5f), .emission = {9, 8, 6.5f}}, "lamp");
    return f;
}

// Must match add_pane_probes in src/base/reference/exact.cpp.
File make_panes()
{
    File f;
    const vec3 tint = {0.9f, 0.6f, 0.3f};
    f.add(sheet({-1, 0, 1}, {2, 0, 0}, {0, 0, -2}), {.base = {0.5f, 0.4f, 0.3f}}, "ground in the sun");
    f.add(sheet({-3, 1, 3}, {6, 0, 0}, {0, 0, -6}), {.base = tint, .roughness = 0.0f, .pane = 1.5f}, "pane above it");
    f.add(sheet({98, -2, -2}, {4, 0, 0}, {0, 4, 0}), {.base = vec3(0), .metallic = 1.0f, .emission = {2, 1, 0.5f}}, "glowing wall");
    f.add(sheet({98, -2, -1}, {4, 0, 0}, {0, 4, 0}), {.roughness = 0.0f, .pane = 1.5f}, "pane before it");
    f.add(sheet({98, -2, -0.9f}, {2, 0, 0}, {0, 4, 0}), {.roughness = 0.0f, .pane = 1.8f}, "second pane");
    f.add(sheet({199, -1, 0}, {2, 0, 0}, {0, 2, 0}), {.base = tint, .roughness = 0.0f, .pane = 1.33f}, "pane alone");
    f.add(sheet({299.5f, 0, 0.5f}, {1, 0, 0}, {0, 0, -1}), {.base = {0.5f, 0.4f, 0.3f}}, "ground below a lamp");
    f.add(sheet({298, 1, 2}, {4, 0, 0}, {0, 0, -4}), {.base = tint, .roughness = 0.0f, .pane = 1.5f}, "pane below the lamp");
    f.add(sheet({299.5f, 2, 0.5f}, {1, 0, 0}, {0, 0, -1}), {.base = vec3(0), .metallic = 1.0f, .emission = {8, 6, 4}}, "lamp");
    f.add(sheet({399.5f, 0, 0.5f}, {1, 0, 0}, {0, 0, -2}), {.base = {0.9f, 0.8f, 0.6f}, .metallic = 1.0f, .roughness = 0.3f}, "metal below a lamp");
    f.add(sheet({399.5f, 0.3f, 0.5f}, {1, 0, 0}, {0, 0, -2}), {.roughness = 0.0f, .pane = 1.5f}, "pane close above it");
    f.add(sheet({399.5f, 0.5f, 0.5f}, {1, 0, 0}, {0, 0, -2}), {.base = vec3(0), .metallic = 1.0f, .emission = {3, 2, 1}}, "large lamp");
    return f;
}

File make_glass()
{
    // Not quite smooth: the sun in a smooth pane is a patch of light on a wall
    // that paths hardly ever find, and then with enormous weight. Smooth ones
    // are in `panes`.
    File f;
    const glm::u8vec4 colours[4] = {{235, 60, 40, 255}, {40, 160, 90, 255}, {60, 90, 230, 255}, {250, 220, 120, 255}};
    const int picture = f.texture(4, true, [&](int x, int y) { return colours[(x + 2 * y) % 4]; });
    f.add(sheet({-1.6f, 0, 1.6f}, {3.2f, 0, 0}, {0, 0, -3.2f}), {.base = vec3(0.7f), .roughness = 0.8f}, "floor");
    f.add(sheet({-1.6f, 0, -1.6f}, {3.2f, 0, 0}, {0, 2, 0}), {.base = {0.8f, 0.75f, 0.65f}}, "back wall");
    f.add(sheet({-1.6f, 0, 1.6f}, {0, 0, -3.2f}, {0, 2, 0}), {.base = {0.35f, 0.5f, 0.75f}, .roughness = 0.35f}, "blue wall");
    f.add(box({-0.75f, 0.3f, -0.8f}, vec3(0.6f), 30.0f), {.base = {0.95f, 0.8f, 0.5f}, .metallic = 1.0f, .roughness = 0.25f}, "metal box");
    f.add(box({0.6f, 0.35f, -0.9f}, vec3(0.7f), 15.0f), {.base = {0.8f, 0.25f, 0.2f}, .roughness = 0.6f}, "red box");
    f.add(sheet({-1.3f, 0.05f, -0.2f}, {1.05f, 0, 0.35f}, {0, 1.2f, 0}), {.base = {0.95f, 0.7f, 0.35f}, .roughness = 0.2f, .pane = 1.5f}, "amber pane");
    f.add(sheet({0.15f, 0.02f, -0.3f}, {1.0f, 0, 0}, {0, 1.0f, 0}), {.roughness = 0.2f, .pane = 1.5f}, "clear pane");
    f.add(sheet({0.15f, 0.02f, -0.25f}, {1.0f, 0, 0}, {0, 1.0f, 0}), {.base = vec3(0.95f), .roughness = 0.2f, .pane = 1.9f}, "second pane");
    f.add(sheet({-1.0f, 1.7f, 1.0f}, {1.6f, 0, 0}, {0, 0.1f, -1.6f}), {.roughness = 0.2f, .base_texture = picture, .pane = 1.5f}, "pane with a picture");
    f.add(sheet({0.75f, 0.02f, 0.9f}, {0.75f, 0, -0.5f}, {0.1f, 0.6f, 0.15f}), {.base = {0.7f, 0.9f, 0.85f}, .roughness = 0.3f, .pane = 1.5f}, "rough pane");
    f.add(box({-0.35f, 0.12f, 0.75f}, {0.1f, 0.2f, 0.1f}, 15.0f), {.base = vec3(0.3f), .emission = {14, 8, 4}}, "lamp");
    f.add(box({-0.35f, 0.21f, 0.75f}, {0.3f, 0.4f, 0.3f}, 15.0f), {.base = {0.9f, 0.95f, 1.0f}, .roughness = 0.2f, .pane = 1.5f}, "hood over it");
    return f;
}

// Leaves for the exact answers, far from each other; and at x = 400 a mixture: a floor without a skin, a wall, three leaves that shade it and each other, one
// of them with a picture, and a lamp behind the last.
File make_leaves()
{
    File f;
    const vec3 tint = {1.4f, 1.2f, 0.5f};
    const auto lying = [](float x, float size) { return sheet({x - size, 0, size}, {2 * size, 0, 0}, {0, 0, -2 * size}); };
    f.add(lying(0, 1), {.base = {0.25f, 0.5f, 0.1f}, .roughness = 0.5f, .leaf = 0.4f, .leaf_tint = tint}, "leaf");
    f.add(lying(100, 1), {.base = {0.3f, 0.25f, 0.2f}, .roughness = 0.4f, .bare = true}, "soil");
    f.add(lying(200, 1), {.leaf = 0.5f, .bare = true}, "white leaf");
    f.add(lying(300, 1), {.base = {0.8f, 0.2f, 0.1f}, .leaf = 0.4f, .leaf_tint = tint, .bare = true}, "red leaf");
    const int veins = f.texture(8, true, [](int x, int y) { return x == 3 || (x + y) % 4 == 0 ? glm::u8vec4(190, 210, 110, 255) : glm::u8vec4(90, 150, 50, 255); });
    f.add(lying(400, 1.5f), {.base = {0.45f, 0.4f, 0.3f}, .roughness = 0.4f, .bare = true}, "floor");
    f.add(sheet({398.5f, 0, -1.5f}, {3, 0, 0}, {0, 2, 0}), {.base = vec3(0.6f), .roughness = 0.8f}, "wall");
    f.add(sheet({399.2f, 0.9f, 0.3f}, {0.9f, 0.1f, 0.1f}, {0, 0.25f, -0.9f}), {.roughness = 0.35f, .base_texture = veins, .leaf = 0.45f, .leaf_tint = tint}, "leaf above");
    f.add(sheet({399.3f, 0.1f, -0.2f}, {0.7f, 0, 0.25f}, {0, 0.7f, 0.1f}), {.base = {0.3f, 0.55f, 0.12f}, .roughness = 0.5f, .leaf = 0.5f, .leaf_tint = tint}, "leaf upright");
    f.add(sheet({400.45f, 0.1f, 0.0f}, {0.6f, 0, -0.2f}, {0, 0.8f, 0}), {.base = {0.7f, 0.3f, 0.2f}, .leaf = 0.3f, .bare = true}, "petal");
    f.add(sheet({400.6f, 0.4f, -0.5f}, {0.3f, 0, 0}, {0, 0.3f, 0}), {.base = vec3(0.5f), .emission = {7, 6, 4}}, "lamp");
    return f;
}

// Things without a skin where no leaves are, as hair in a street: a floor and a dark ball, and beside them a wall and a box that mirror.
// The colours are steps of the G-buffer's 8 bits: rounded, the dark ones would be 2 % off.
File make_bare()
{
    File f;
    const vec3 dark = {0.051269f, 0.031896f, 0.020289f};
    f.add(sheet({-1.5f, 0, 1.5f}, {3, 0, 0}, {0, 0, -3}), {.base = {0.456411f, 0.401978f, 0.300544f}, .roughness = 0.4f, .bare = true}, "floor");
    f.add(sheet({-1.5f, 0, -1.5f}, {3, 0, 0}, {0, 2, 0}), {.base = vec3(0.597202f), .roughness = 0.8f}, "wall");
    f.add(ball({-0.45f, 0.5f, 0}, 0.5f, 3, false, true), {.base = dark, .roughness = 0.4f, .bare = true}, "hair");
    f.add(box({0.65f, 0.35f, 0.1f}, vec3(0.7f), 20.0f), {.base = dark, .roughness = 0.4f}, "lacquer");
    f.add(sheet({-0.2f, 1.5f, -1.0f}, {0.4f, 0, 0}, {0, 0.4f, 0}), {.base = vec3(0.5f), .emission = {7, 6, 4}}, "lamp");
    return f;
}

// Standing upright, with as few sides as said, each a flat piece between normals that point away from the axis. Must match add_round_probes in
// src/base/reference/exact.cpp.
Mesh pillar(vec3 foot, float radius, float height, int sides, float first_degrees)
{
    Mesh mesh;
    for (int i = 0; i <= sides; ++i) {
        const float a = glm::radians(first_degrees + 360.0f * float(i % sides) / float(sides));
        const vec3 n = {std::sin(a), 0, std::cos(a)};
        for (const float y : {0.0f, height}) mesh.positions.push_back(foot + n * radius + vec3(0, y, 0)), mesh.normals.push_back(n);
    }
    for (int i = 0; i < sides; ++i) {
        const auto k = uint16_t(2 * i);
        for (const int c : {0, 2, 3, 0, 3, 1}) mesh.indices.push_back(uint16_t(k + c));
    }
    return mesh;
}

// Round things from few triangles (base/roundness.h) in the sun, seen across its light. The sun stands at 47 degrees.
File make_round()
{
    File f;
    constexpr float kSun = 47.49f;
    const auto facing = [](float degrees) { return vec3(std::sin(glm::radians(degrees)), 0, std::cos(glm::radians(degrees))); };
    f.add(pillar({100, 0, 0}, 0.5f, 2, 8, kSun + 100.0f - 22.5f), {.base = {0.5f, 0.4f, 0.3f}, .roughness = 0.6f}, "pillar far away");
    f.add(sheet({-2, 0, 1.6f}, {4, 0, 0}, {0, 0, -3.6f}), {.base = {0.456411f, 0.401978f, 0.300544f}, .roughness = 0.8f}, "floor");
    // It is turned by its object, so its normals have to be turned as well. The side one looks at faces away from the sun by 10 degrees. A lath stands
    // 5 cm before the next one: its shadow must not get lost.
    const vec3 foot = {-0.185f, 0, 0.065f}, before = facing(kSun - 55.0f), beside = facing(kSun + 35.0f);
    f.add(pillar({0, 0, 0}, 0.3f, 0.8f, 8, 0), {.base = vec3(0.597202f), .roughness = 0.6f}, "pillar", "\"translation\": [-0.185, 0, 0.065], \"rotation\": [0, -0.6088325, 0, 0.7932989]");
    f.add(sheet(foot + before * (0.3f * std::cos(glm::radians(22.5f)) + 0.05f) - beside * 0.03f, beside * 0.06f, {0, 0.8f, 0}), {.base = {0.208637f, 0.162029f, 0.120f}}, "lath");
    // Nearly edge-on to the sun, bent one way along and the other way across.
    Mesh cloth;
    constexpr int kAlong = 5, kUp = 4;
    const vec3 out = facing(kSun - 84.0f), along = {out.z, 0, -out.x};
    for (int j = 0; j <= kUp; ++j) {
        for (int i = 0; i <= kAlong; ++i) {
            const float x = (float(i) / kAlong - 0.5f) * 1.3f, y = (float(j) / kUp - 0.5f) * 1.1f;
            cloth.positions.push_back(vec3(0.03f, 0.7f, -1.15f) + along * x + vec3(0, y, 0) + out * (0.42f * (y * y - x * x) + 0.03f * std::sin(9 * x)));
            cloth.normals.push_back(glm::normalize(out - along * (-0.84f * x + 0.27f * std::cos(9 * x)) - vec3(0, 0.84f * y, 0)));
        }
    }
    for (int j = 0; j < kUp; ++j) {
        for (int i = 0; i < kAlong; ++i) {
            const int k = j * (kAlong + 1) + i;
            for (const int c : {0, 1, kAlong + 2, 0, kAlong + 2, kAlong + 1}) cloth.indices.push_back(uint16_t(k + c));
        }
    }
    f.add(cloth, {.base = {0.597202f, 0.208637f, 0.162029f}, .roughness = 0.9f}, "cloth");
    // A box with the normals of a ball and no roundness: rays that started a hand's breadth above its sides would know nothing of the lath beside it. In
    // one mesh with a knob and a ball, which are round, or nobody would ask about it at all.
    Mesh crate = box({0, 0.25f, 0}, vec3(0.5f), kSun - 75.0f);
    for (const vec3 p : crate.positions) crate.normals.push_back(glm::normalize(p - vec3(0, 0.25f, 0)));
    for (const Mesh& round : {ball({0.05f, 0.52f, 0}, 0.12f, 1, false, true), ball({0.98f, 0.25f, -0.8f}, 0.25f, 1, false, true)}) {
        append(crate, round);
        crate.normals.insert(crate.normals.end(), round.normals.begin(), round.normals.end());
    }
    crate.uvs.clear();
    f.add(crate, {.base = {0.208637f, 0.332452f, 0.428690f}, .roughness = 0.7f}, "ball, and box shaded round", "\"translation\": [-0.17, 0, 1.02]");
    f.add(sheet(vec3(-0.17f, 0, 1.02f) + facing(kSun - 75.0f) * 0.29f + facing(kSun + 15.0f) * 0.15f, facing(kSun + 15.0f) * 0.12f, {0, 0.44f, 0}), {.base = {0.208637f, 0.162029f, 0.120f}}, "lath beside it");
    // With its back to the sun, and that is dull: a mirror in the sun is a patch of light on the floor that paths hardly ever find.
    const vec3 to_mirror = {1.07f, 0.1f, -1.08f}, wide = {0.45f, 0, 0.78f}, high = {0, 1.4f, 0};
    f.add(sheet(to_mirror, wide, high), {.base = vec3(0.9f), .metallic = 1.0f, .roughness = 0.0f}, "mirror");
    f.add(sheet(to_mirror + vec3(0.009f, 0, -0.005f), wide, high), {.base = {0.208637f, 0.162029f, 0.120f}}, "back of the mirror");
    return f;
}

// Must match add_clear_probes in src/base/reference/exact.cpp.
File make_clear()
{
    File f;
    const auto glow = [](vec3 light) { return Look{.base = vec3(0), .metallic = 1.0f, .emission = light}; };
    f.add(sheet({-9, -4, -2}, {9, 0, 0}, {0, 8, 0}), glow({2, 1, 0.5f}), "left half of a wall");
    f.add(sheet({0, -4, -2}, {9, 0, 0}, {0, 8, 0}), glow({0.5f, 1, 3}), "right half");
    f.add(box({0, 0, -0.85f}, {18, 8, 0.3f}, 0.0f), {.base = {0.99f, 0.97f, 0.94f}, .clear = 1.5f}, "slab before it");
    f.add(ball({100, 0, 0}, 0.5f, 3, false, true), {.clear = 1.5f}, "ball");
    f.add(box({103, 0, 0}, vec3(0.8f), 20.0f), {.clear = 1.7f}, "block");
    f.add(box({300, -0.5f, 0}, {200, 1, 200}, 0.0f), {.base = {0.985f, 0.995f, 0.999f}, .clear = 1.33f}, "water");
    f.add(sheet({200.5f, -0.4f, 99.5f}, {199, 0, 0}, {0, 0, -199}), {.base = {0.8f, 0.6f, 0.4f}}, "bottom");
    f.add(box({500, -0.5f, 0}, {20, 1, 20}, 0.0f), {.base = {0.985f, 0.995f, 0.999f}, .clear = 1.33f}, "more water");
    f.add(sheet({490.5f, -0.4f, 9.5f}, {19, 0, 0}, {0, 0, -19}), glow({3, 2, 1}), "what glows in it");
    return f;
}

// A closed shape turned about the vertical through `foot`: from the middle of its underside
// (radius, height) outwards and up, and back to the middle.
Mesh turned(vec3 foot, const std::vector<vec2>& outline, int around)
{
    Mesh mesh;
    for (size_t i = 0; i < outline.size(); ++i) {
        const vec2 before = outline[i > 0 ? i - 1 : 0], after = outline[std::min(i + 1, outline.size() - 1)], way = glm::normalize(after - before);
        for (int k = 0; k <= around; ++k) {
            const float a = 2 * 3.14159265f * float(k % around) / float(around);
            const vec3 out = {std::cos(a), 0, std::sin(a)};
            mesh.positions.push_back(foot + out * outline[i].x + vec3(0, outline[i].y, 0));
            mesh.normals.push_back(glm::normalize(out * way.y - vec3(0, way.x, 0)));
            mesh.uvs.push_back({float(k) / float(around), float(i)});
        }
    }
    for (size_t i = 0; i + 1 < outline.size(); ++i) {
        for (int k = 0; k < around; ++k) {
            const uint16_t a = uint16_t(i * (around + 1) + k), b = uint16_t(a + around + 1);
            if (outline[i].x > 0) mesh.indices.insert(mesh.indices.end(), {a, b, uint16_t(a + 1)});
            if (outline[i + 1].x > 0) mesh.indices.insert(mesh.indices.end(), {uint16_t(a + 1), b, uint16_t(b + 1)});
        }
    }
    return mesh;
}

// Closed bodies that bend light: a ball, a tumbler, a block of green glass, and a tank with water
// in which something lies. The lamp is large, because what gets through glass is found by chance.
File make_bottles()
{
    File f;
    f.add(sheet({-1.6f, 0, 1.6f}, {3.2f, 0, 0}, {0, 0, -3.2f}), {.base = vec3(0.7f), .roughness = 0.8f}, "floor");
    f.add(sheet({-1.6f, 0, -1.2f}, {3.2f, 0, 0}, {0, 2, 0}), {.base = {0.8f, 0.7f, 0.55f}}, "back wall");
    f.add(sheet({-1.6f, 0, 1.6f}, {0, 0, -2.8f}, {0, 2, 0}), {.base = {0.3f, 0.5f, 0.75f}, .roughness = 0.6f}, "blue wall");
    f.add(sheet({-0.6f, 1.9f, -0.9f}, {1.4f, 0, 0}, {0, 0, 1.4f}), {.base = vec3(0.4f), .emission = {2.4f, 1.9f, 1.3f}}, "lamp");
    f.add(ball({-0.85f, 0.3f, 0.1f}, 0.3f, 4, false, true), {.clear = 1.5f}, "ball");
    // Wall and bottom 3 and 5 cm thick, narrower at the foot.
    f.add(turned({-0.1f, 0.002f, 0.45f}, {{0, 0}, {0.16f, 0}, {0.17f, 0.01f}, {0.215f, 0.49f}, {0.21f, 0.50f}, {0.195f, 0.50f}, {0.19f, 0.49f}, {0.145f, 0.07f}, {0.12f, 0.05f}, {0, 0.05f}}, 48),
          {.base = {0.985f, 0.99f, 0.99f}, .clear = 1.52f}, "tumbler");
    f.add(box({0.75f, 0.252f, -0.55f}, {0.4f, 0.5f, 0.25f}, 25.0f), {.base = {0.93f, 0.985f, 0.95f}, .clear = 1.6f}, "green block");
    f.add(box({0.85f, 0.02f, 0.45f}, {0.86f, 0.04f, 0.66f}, 0.0f), {.base = {0.75f, 0.6f, 0.35f}}, "bottom of the tank");
    for (const auto& [middle, size] : {std::pair{vec3(0.44f, 0.18f, 0.45f), vec3(0.04f, 0.36f, 0.66f)}, {vec3(1.26f, 0.18f, 0.45f), vec3(0.04f, 0.36f, 0.66f)},
                                       {vec3(0.85f, 0.18f, 0.14f), vec3(0.86f, 0.36f, 0.04f)}, {vec3(0.85f, 0.18f, 0.76f), vec3(0.86f, 0.36f, 0.04f)}}) {
        f.add(box(middle, size, 0.0f), {.base = {0.75f, 0.6f, 0.35f}}, "wall of the tank");
    }
    f.add(box({0.95f, 0.10f, 0.40f}, vec3(0.13f), 30.0f), {.base = {0.8f, 0.15f, 0.1f}}, "in the water");
    f.add(box({0.85f, 0.16f, 0.45f}, {0.82f, 0.30f, 0.62f}, 0.0f), {.base = {0.988f, 0.996f, 0.998f}, .clear = 1.33f}, "water");
    return f;
}

// Seen from the origin, along -z. Behind them it is dark, so that a lamp in an eye is the brightest thing there is.
File make_eyes()
{
    File f;
    f.add(sheet({-1.5f, -0.6f, -2.6f}, {3, 0, 0}, {0, 1.2f, 0}), {.base = vec3(0.05f), .roughness = 0.9f}, "wall");
    for (int i = 0; i < 27; ++i) {
        const vec3 at = {-0.96f + 0.24f * float(i % 9), -0.2f + 0.2f * float(i / 9), -2.2f};
        f.add(ball(at, 0.04f, 2, false, true), {.base = vec3(0.04f), .roughness = 0.06f}, "eye");
    }
    f.add(turned({1.2f, -0.5f, -2.2f}, {{0, 0}, {0.04f, 0}, {0.04f, 1}, {0, 1}}, 32), {.base = vec3(0.6f), .metallic = 1.0f, .roughness = 0.1f}, "pipe");
    for (const vec3 at : {vec3(-1.5f, 1.2f, 0.8f), vec3(-0.4f, 1.6f, 0.3f), vec3(0.7f, 1.1f, 1.0f), vec3(1.6f, 0.5f, 0.2f)}) {
        f.add(ball(at, 0.03f, 1, false, false), {.base = vec3(0), .emission = {500, 400, 280}}, "lamp");
    }
    return f;
}

// A pool 1.6 x 1 m and 45 cm deep, with squares painted on its ground and a board that shades half of it. Its
// surface moves as assets/models/pool/water.txt says.
File make_pool()
{
    File f;
    const int squares = f.texture(16, true, [](int x, int y) { return (x + y) % 2 ? glm::u8vec4(230, 220, 190, 255) : glm::u8vec4(60, 140, 150, 255); });
    const Look stone = {.base = {0.6f, 0.55f, 0.5f}}, tiles = {.base_texture = squares};
    f.add(sheet({-0.8f, -0.35f, 0.5f}, {1.6f, 0, 0}, {0, 0, -1}), tiles, "ground");
    f.add(sheet({-0.8f, -0.35f, -0.5f}, {1.6f, 0, 0}, {0, 0.5f, 0}), stone, "wall");
    f.add(sheet({0.8f, -0.35f, 0.5f}, {-1.6f, 0, 0}, {0, 0.5f, 0}), stone, "wall");
    f.add(sheet({-0.8f, -0.35f, 0.5f}, {0, 0, -1}, {0, 0.5f, 0}), stone, "wall");
    f.add(sheet({0.8f, -0.35f, -0.5f}, {0, 0, 1}, {0, 0.5f, 0}), stone, "wall");
    for (const glm::vec4 r : {glm::vec4(-2, 0.5f, 4, 1.5f), {-2, -2, 4, 1.5f}, {-2, -0.5f, 1.2f, 1}, {0.8f, -0.5f, 1.2f, 1}}) {       // corner in x and z, width, depth
        f.add(sheet({r.x, 0.15f, r.y + r.w}, {r.z, 0, 0}, {0, 0, -r.w}), stone, "floor");
    }
    f.add(box({-0.9f, 0.9f, 0}, {1.0f, 0.04f, 3.0f}, 0.0f), {.base = {0.7f, 0.4f, 0.25f}}, "board");
    f.add(box({0, -0.13f, 0}, {1.61f, 0.46f, 1.01f}, 0.0f), {.base = {0.988f, 0.9975f, 0.9978f}, .clear = 1.333f}, "water");
    return f;
}

// Black, so that nothing is seen but what the surface mirrors.
File make_water()
{
    File f;
    const Look strips[3] = {{.base = vec3(0.0f), .roughness = 0.05f},
                            {.base = vec3(0.0f), .roughness = 0.09f},     // 0.1 would be stored as 26 of 255: no mirror any more
                            {.base = {1.0f, 0.77f, 0.34f}, .metallic = 1.0f, .roughness = 0.09f}};
    const char* const names[3] = {"water", "rougher water", "gold"};
    for (int i = 0; i < 3; ++i) f.add(sheet({-1.5f + float(i), 0, 0}, {1, 0, 0}, {0, 0, -20}), strips[i], names[i]);
    return f;
}

File make_puddles()
{
    constexpr float kSide = 0.12f;
    const auto places = [](int odd) {
        Mesh mesh;
        for (int z = 0; z < 32; ++z) {
            for (int x = 0; x < 32; ++x) {
                if ((x + z) % 2 == odd) append(mesh, sheet({(float(x) - 16) * kSide, 0, -float(z) * kSide}, {kSide, 0, 0}, {0, 0, -kSide}));
            }
        }
        return mesh;
    };
    File f;
    f.add(places(0), {.base = vec3(0.0f), .roughness = 0.05f}, "puddles");
    f.add(places(1), {.base = vec3(0.0f), .roughness = 0.3f}, "wet ground");
    return f;
}

// A lake as small as it can be: ground that goes down into it, stones at its edge, and a far shore of two colours. Its place is assets/models/pond, beside a water.txt with a wind in it.
File make_pond()
{
    File f;
    f.add(sheet({-160, 1, 18}, {320, 0, 0}, {0, -12, -216}), {.base = {0.42f, 0.38f, 0.30f}, .porosity = 1.0f}, "ground");
    // One half is found by rays, the other is so far away (kFarShoreFrom in base/lake.h) that it comes from the panorama.
    f.add(sheet({-100, -6, -78}, {100, 0, 0}, {0, 20, 0}), {.base = {0.10f, 0.22f, 0.06f}}, "left half of the shore");
    f.add(sheet({0, -12, -190}, {160, 0, 0}, {0, 38, 0}), {.base = {0.50f, 0.42f, 0.33f}}, "right half");
    for (int i = 0; i < 60; ++i) {
        const float across = float(i * 37 % 60) / 60 * 9 - 4.5f, out = float(i * 23 % 60) / 60 * 5 - 1.5f, size = 0.05f + 0.09f * float(i * 7 % 11) / 11;
        const float tone = 0.18f + 0.4f * float(i * 5 % 7) / 7;
        f.add(ball({across, -out / 18 + 0.3f * size, -out}, size, 2, false, true), {.base = {tone, 0.92f * tone, 0.8f * tone}, .roughness = 0.7f, .porosity = 1.0f}, "stone");
    }
    f.add(box({0, -7, -91}, {310, 14, 214}, 0.0f), {.base = {0.99702f, 0.99914f, 0.99839f}, .clear = 1.333f}, "lake");
    return f;
}

File make_far()
{
    File f;
    f.add(box({-15, -1, -40}, {30, 2, 90}, 0.0f), {.base = vec3(0.2f), .clear = 1.33f}, "black water");
    f.add(sheet({0, 0, 5}, {30, 0, 0}, {0, 0, -90}), {.base = vec3(1.0f), .metallic = 1.0f, .roughness = 0.0f}, "polished metal");
    f.add(sheet({-500, 0, -1500}, {1000, 0, 0}, {0, 120, 0}), {.base = vec3(0.05f)}, "wall");
    return f;
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc == 4 && std::string(argv[1]) == "--layers") {
        const int count = std::atoi(argv[2]);
        if (count > 0 && count <= 20000) return make_layers(count).write(argv[3]) ? 0 : 1;
    }
    if (argc != 2) {
        std::printf("usage: make_reference_scenes <dir> | --layers <1 to 20000> <file.gltf>\n");
        return 2;
    }
    const std::filesystem::path dir = argv[1];
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const Look smooth[4] = {{.base = {1.0f, 0.77f, 0.34f}, .metallic = 1.0f, .roughness = 0.1f},
                            {.base = {0.7f, 0.1f, 0.1f}, .roughness = 0.1f},
                            {.base = {0.9f, 0.9f, 0.9f}, .metallic = 1.0f, .roughness = 0.3f},
                            {.base = {0.2f, 0.6f, 0.3f}, .roughness = 0.5f}};
    const Look rough[4] = {{.base = {1.0f, 0.77f, 0.34f}, .metallic = 1.0f, .roughness = 0.5f},
                           {.base = {0.95f, 0.95f, 0.95f}, .metallic = 1.0f, .roughness = 0.7f},
                           {.base = {0.95f, 0.64f, 0.54f}, .metallic = 1.0f, .roughness = 1.0f},
                           {.base = {0.8f, 0.8f, 0.8f}, .metallic = 0.5f, .roughness = 0.8f}};
    const bool ok = make_floor().write(dir / "floor.gltf") && make_furnace().write(dir / "furnace.gltf") &&
                    make_furnace_rough().write(dir / "furnace_rough.gltf") &&
                    make_sphere().write(dir / "sphere.gltf") && make_squares().write(dir / "squares.gltf") &&
                    make_mirror().write(dir / "mirror.gltf") && make_bodies().write(dir / "bodies.gltf") && make_corner().write(dir / "corner.gltf") &&
                    make_sheet().write(dir / "sheet.gltf") && make_blocks(smooth).write(dir / "metals.gltf") &&
                    make_blocks(rough).write(dir / "rough.gltf") && make_panel().write(dir / "panel.gltf") &&
                    make_relief().write(dir / "relief.gltf") && make_mosaic().write(dir / "mosaic.gltf") &&
                    make_lamps().write(dir / "lamps.gltf") && make_water().write(dir / "water.gltf") &&
                    make_puddles().write(dir / "puddles.gltf") && make_bumps().write(dir / "bumps.gltf") &&
                    make_panes().write(dir / "panes.gltf") && make_glass().write(dir / "glass.gltf") &&
                    make_clear().write(dir / "clear.gltf") && make_leaves().write(dir / "leaves.gltf") && make_bare().write(dir / "bare.gltf") && make_round().write(dir / "round.gltf") && make_worn().write(dir / "worn.gltf") && make_bottles().write(dir / "bottles.gltf") && make_far().write(dir / "far.gltf") && make_eyes().write(dir / "eyes.gltf") &&
                    make_pool().write(dir / "pool.gltf") && make_pond().write(dir / "pond.gltf");       // their places are assets/models/pool and pond, beside a water.txt
    const auto environment = [&](const char* name, float light) {
        const std::vector<float> pixels(16 * 8 * 3, light);
        std::vector<uint8_t> bytes;
        stbi_write_hdr_to_func(
            [](void* out, void* data, int n) {
                auto* to = static_cast<std::vector<uint8_t>*>(out);
                to->insert(to->end(), static_cast<uint8_t*>(data), static_cast<uint8_t*>(data) + n);
            },
            &bytes, 16, 8, 3, pixels.data());
        std::ofstream out(dir / name, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
        out.close();
        return bool(out);
    };
    return ok && environment("white.hdr", 1.0f) && environment("black.hdr", 0.0f) ? 0 : 1;
}
