// Small glTF files for tests, put together from parts: honest and hostile.
#pragma once

#include "base/log.h"
#include "base/model_data.h"

#include <filesystem>
#include <format>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

inline fs::path g_out;        // where the small files go
inline std::string g_log;     // what the last load said

inline bool says(const std::string& what)
{
    return g_log.find(what) != std::string::npos;
}

inline size_t count_of(const std::string& text, const std::string& what)
{
    size_t n = 0;
    for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size())) ++n;
    return n;
}

// A file with one mesh, put together from parts.
struct File {
    std::string bin, views, accessors, attributes, primitives;
    std::string materials = "{}";
    std::string images = R"({"uri":"ldr_grid.png"})";
    std::string textures = R"({"source":0})";
    std::string nodes = R"({"mesh":0})", scene = "0";
    std::string top;      // more members of the whole
    int count = 0;

    std::string of_mesh;                    // more about the mesh, such as "\"extras\":{\"windy\":1},"
    int data(const void* bytes, size_t size, size_t n, const std::string& type, int component, bool normalized = false)
    {
        while (bin.size() % 4 != 0) bin += '\0';
        views += std::format("{}{{\"buffer\":0,\"byteOffset\":{},\"byteLength\":{}}}", count ? "," : "", bin.size(), size);
        accessors += std::format("{}{{\"bufferView\":{},\"componentType\":{},\"count\":{},\"type\":\"{}\"{}{}}}", count ? "," : "",
                                 count, component, n, type, normalized ? ",\"normalized\":true" : "",
                                 n < 1000 && type == "VEC3" ? ",\"min\":[-2,-2,-2],\"max\":[2,2,2]" : "");
        bin.append(static_cast<const char*>(bytes), size);
        return count++;
    }
    int floats(const std::vector<float>& v, int per_vertex)
    {
        const char* types[] = {"", "SCALAR", "VEC2", "VEC3", "VEC4"};
        return data(v.data(), v.size() * 4, v.size() / static_cast<size_t>(per_vertex), types[per_vertex], 5126);
    }
    File& attribute(const std::string& name, int accessor)
    {
        attributes += std::format("{}\"{}\":{}", attributes.empty() ? "" : ",", name, accessor);
        return *this;
    }
    // Ends a primitive with the attributes so far.
    File& primitive(const std::vector<uint32_t>& indices, int material = 0)
    {
        const int i = data(indices.data(), indices.size() * 4, indices.size(), "SCALAR", 5125);
        primitives += std::format("{}{{\"attributes\":{{{}}},\"indices\":{},\"material\":{}}}", primitives.empty() ? "" : ",",
                                  attributes, i, material);
        attributes.clear();
        return *this;
    }
    bool load(ModelData& m) const
    {
        std::ofstream(g_out / "ldr_file.bin", std::ios::binary) << bin;
        std::ofstream(g_out / "ldr_file.gltf", std::ios::binary)
            << "{\"asset\":{\"version\":\"2.0\"}," << top << "\"scene\":0,\"scenes\":[{\"nodes\":[" << scene << "]}],\"nodes\":[" << nodes << "],"
            << "\"meshes\":[{\"name\":\"thing\"," << of_mesh << "\"primitives\":[" << primitives << "]}],\"materials\":[" << materials << "],\"textures\":["
            << textures << "],\"images\":[" << images << "],\"buffers\":[{\"uri\":\"ldr_file.bin\",\"byteLength\":" << bin.size()
            << "}],\"bufferViews\":[" << views << "],\"accessors\":[" << accessors << "]}";
        log_open(g_out / "ldr_log.txt");
        const bool ok = model_load(g_out / "ldr_file.gltf", m);
        std::ifstream in(g_out / "ldr_log.txt", std::ios::binary);
        std::stringstream text;
        text << in.rdbuf();
        g_log = text.str();
        return ok;
    }
};

// A 1 m square facing +Z, lower left corner first, counter-clockwise.
inline const std::vector<float> kSquare = {0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0};
inline const std::vector<float> kUp = {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1};
inline const std::vector<float> kSquareUv = {0, 1, 1, 1, 1, 0, 0, 0};
inline const std::vector<uint32_t> kSquareIndices = {0, 1, 2, 0, 2, 3};

inline File square(const std::string& material)
{
    File f;
    f.materials = material;
    f.attribute("POSITION", f.floats(kSquare, 3)).attribute("NORMAL", f.floats(kUp, 3)).attribute("TEXCOORD_0", f.floats(kSquareUv, 2));
    f.primitive(kSquareIndices);
    return f;
}

// The same square, and nodes that are moved by keys.
struct MovingFile : File {
    std::string samplers, channels;
    int sampler_count = 0;

    MovingFile() : File(square("{}")) {}
    // Moves `path` of `node`; returns itself.
    MovingFile& keys(int node, const std::string& path, int input, int output, const char* interpolation = nullptr)
    {
        samplers += std::format("{}{{\"input\":{},\"output\":{}{}}}", sampler_count ? "," : "", input, output,
                                interpolation ? std::format(",\"interpolation\":\"{}\"", interpolation) : "");
        channels += std::format("{}{{\"sampler\":{},\"target\":{{{}\"path\":\"{}\"}}}}", sampler_count ? "," : "", sampler_count,
                                node < 0 ? std::string() : std::format("\"node\":{},", node), path);
        ++sampler_count;
        return *this;
    }
    // Ends an animation with the keys so far.
    std::string animations;
    MovingFile& clip(const std::string& name)
    {
        animations += std::format("{}{{\"name\":\"{}\",\"samplers\":[{}],\"channels\":[{}]}}", animations.empty() ? "" : ",", name, samplers, channels);
        samplers.clear();
        channels.clear();
        sampler_count = 0;
        top = "\"animations\":[" + animations + "],";
        return *this;
    }
};
