// What a model's data weighs on the GPU, before and after packing, what the
// packing costs in precision, and how long loading takes. No GPU.
//   data_stats [--repeat <n>] [--cache <folder>] <file>...
// Without --cache every texture is compressed anew each time.
#include "base/image.h"
#include "base/mesh_order.h"
#include "base/model.h"

#include <meshoptimizer.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {

constexpr double kMiB = 1024.0 * 1024.0;

template <typename Work>
double milliseconds(int repeat, const Work& work)   // median
{
    std::vector<double> times;
    for (int i = 0; i < repeat; ++i) {
        const auto start = std::chrono::steady_clock::now();
        work();
        times.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    std::sort(times.begin(), times.end());
    return times[times.size() / 2];
}

double angle(glm::vec3 a, glm::vec3 b)   // degrees; exact for tiny angles too
{
    const glm::dvec3 x = glm::normalize(glm::dvec3(a)), y = glm::normalize(glm::dvec3(b));
    return glm::degrees(2 * std::asin(std::min(glm::length(x - y) / 2, 1.0)));
}

// Vertices computed per triangle, and vertices computed per vertex there is
// (1 is the least possible), for a cache of 16 as a rough model of a GPU.
void print_order(const char* label, const ModelData& m)
{
    double computed = 0, triangles = 0, vertices = 0, fetched = 0;
    for (const Primitive& p : m.primitives) {
        const uint32_t* indices = m.indices.data() + p.first_index;
        const auto cache = meshopt_analyzeVertexCache(indices, p.index_count, p.vertex_count, 16, 0, 0);
        computed += cache.vertices_transformed;
        triangles += p.index_count / 3;
        vertices += p.vertex_count;
        fetched += meshopt_analyzeVertexFetch(indices, p.index_count, p.vertex_count, kPositionBytes).bytes_fetched;
    }
    std::printf("  %-22s %8.0f vertices, %.3f computed per triangle, %.3f per vertex, %.2f MiB of positions fetched\n", label,
                vertices, computed / triangles, computed / vertices, fetched / kMiB);
}

void print_vertices(const ModelData& m, const PackedVertices& packed)
{
    double normal = 0, tangent = 0, uv = 0;
    size_t wide = 0;
    for (size_t k = 0; k < m.primitives.size(); ++k) {
        const Primitive& p = m.primitives[k];
        glm::vec2 size(1.0f);
        const MaterialData& material = m.materials[p.material];
        for (int t : {material.tex_base_color, material.tex_metal_rough, material.tex_normal, material.tex_occlusion, material.tex_emissive}) {
            if (t >= 0) size = glm::max(size, glm::vec2(m.textures[t].width, m.textures[t].height));
        }
        if (packed.parts[k].wide_uv) wide += p.vertex_count;
        for (uint32_t i = 0; i < p.vertex_count; ++i) {
            const ModelVertex &was = m.vertices[p.first_vertex + i], is = vertex_unpack(packed, p, packed.parts[k], i);
            normal = std::max(normal, angle(was.normal, is.normal));
            tangent = std::max(tangent, angle(was.tangent, is.tangent));
            uv = std::max({uv, std::abs(double(was.u) - is.u) * size.x, std::abs(double(was.v) - is.v) * size.y});
        }
    }
    std::printf("  largest errors: normal %.5f degrees, tangent %.5f degrees, texture coordinate %.4f texels; %zu vertices keep "
                "float coordinates\n", normal, tangent, uv, wide);
}

struct Quality {
    size_t textures = 0, texels = 0, bytes = 0, plain_bytes = 0;
    double squares = 0, worst = 1e9;
    size_t values = 0;
    double angles = 0;
    size_t inward = 0;                   // texels that point into the surface: filler nobody looks at
};

void print_textures(const ModelData& raw, const ModelData& baked)
{
    std::map<std::string, Quality> kinds;
    for (size_t i = 0; i < raw.textures.size(); ++i) {
        const TextureData &was = raw.textures[i], &is = baked.textures[i];
        const uint8_t uses = was.role.uses;
        std::string kind = uses & kUseMask ? "colour with holes" : uses & kUseColor ? "colour" : uses & kUseNormal ? "normal"
                           : uses & kUseMetalRough ? (uses & kUseOcclusion ? "rough, metal, occlusion" : "rough, metal") : "occlusion";
        kind += std::string(" ") + format_name(is.baked.format);
        const int channels = uses & kUseColor ? (uses & kUseMask ? 0b1111 : 0b0111) : uses & kUseNormal ? 0b0011
                             : (uses & kUseMetalRough ? 0b0110 : 0) | (uses & kUseOcclusion ? 0b0001 : 0);
        const std::vector<uint8_t> pixels = texture_decode(is.baked, 0);
        Quality& q = kinds[kind];
        double squares = 0;
        size_t values = 0;
        for (size_t p = 0; p < pixels.size(); p += 4) {
            if (uses == kUseNormal) {
                // Against the direction the file means.
                const glm::vec3 n = glm::normalize(glm::vec3(was.rgba[p], was.rgba[p + 1], was.rgba[p + 2]) / 127.5f - 1.0f);
                if (n.z < 0) {
                    ++q.inward;
                    continue;
                }
                const glm::vec2 xy = glm::vec2(pixels[p], pixels[p + 1]) / 127.5f - 1.0f;
                q.angles += angle(n, {xy, std::sqrt(std::max(1.0f - glm::dot(xy, xy), 0.0f))});
                for (int c = 0; c < 2; ++c) squares += std::pow((n[c] - xy[c]) * 127.5, 2);
                values += 2;
                continue;
            }
            for (int c = 0; c < 4; ++c) {
                if (!(channels >> c & 1)) continue;
                squares += std::pow(double(was.rgba[p + c]) - pixels[p + c], 2);
                ++values;
            }
        }
        q.worst = std::min(q.worst, squares > 0 ? 10 * std::log10(255.0 * 255.0 * double(values) / squares) : 99.0);
        q.squares += squares;
        q.values += values;
        q.texels += pixels.size() / 4;
        q.bytes += is.baked.bytes.size();
        q.plain_bytes += texture_image_layout(TextureFormat::Rgba8, false, was.width, was.height).bytes.size();
        ++q.textures;
    }
    for (const auto& [kind, q] : kinds) {
        const double psnr = q.squares > 0 ? 10 * std::log10(255.0 * 255.0 * double(q.values) / q.squares) : 99.0;
        std::printf("  %-28s %3zu textures, %7.2f -> %6.2f MiB, PSNR %.1f dB (worst texture %.1f)", kind.c_str(), q.textures,
                    double(q.plain_bytes) / kMiB, double(q.bytes) / kMiB, psnr, q.worst);
        if (q.angles > 0) std::printf(", mean angle off %.2f degrees, %.1f %% of the texels point inwards and are left out",
                                       q.angles / double(q.texels - q.inward), 100.0 * double(q.inward) / double(q.texels));
        std::printf("\n");
    }
}

}   // namespace

int main(int argc, char** argv)
{
    int repeat = 1;
    PictureSettings pictures = {.bake = true};
    std::vector<std::string> files;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--repeat") == 0 && i + 1 < argc) repeat = std::max(1, std::atoi(argv[++i]));
        else if (std::strcmp(argv[i], "--cache") == 0 && i + 1 < argc) pictures.cache = argv[++i];
        else files.push_back(argv[i]);
    }
    if (files.empty()) {
        std::printf("usage: data_stats [--repeat <n>] [--cache <folder>] <file>...\n");
        return 2;
    }
    for (const std::string& file : files) {
        ModelData raw, m;
        bool ok = true;
        const double raw_ms = milliseconds(repeat, [&] { ok = ok && model_load(file, raw); });
        const double first_ms = milliseconds(1, [&] { ok = ok && model_load(file, m, pictures); });
        const double baked_ms = milliseconds(repeat, [&] { ok = ok && model_load(file, m, pictures); });
        if (!ok) return 1;
        std::printf("%s\n  loading: pictures as they are %.0f ms; compressed %.0f ms the first time, %.0f ms again (median of %d)\n",
                    file.c_str(), raw_ms, first_ms, baked_ms, repeat);
        print_textures(raw, m);

        const size_t old_vertices = raw.vertices.size() * sizeof(ModelVertex);
        print_order("order of the file", m);
        ModelData ordered;
        std::vector<ModelData> copies(repeat, m);
        size_t next = 0;
        const double order_ms = milliseconds(repeat, [&] { mesh_order_optimize(copies[next++]); });
        ordered = std::move(copies.back());
        copies.clear();
        print_order("order for the GPU", ordered);
        PackedVertices packed;
        const double pack_ms = milliseconds(repeat, [&] { vertices_pack(ordered, packed); });
        const std::string problem = vertices_problem(ordered, packed);
        if (!problem.empty()) {
            std::printf("  WRONG: %s\n", problem.c_str());
            return 1;
        }
        print_vertices(ordered, packed);
        std::printf("  vertices %.2f -> %.2f MiB (%.2f of it positions), indices %.2f MiB, materials %zu -> %zu bytes, objects %zu -> %zu bytes\n",
                    double(old_vertices) / kMiB, double(packed.words.size()) * 4 / kMiB, double(ordered.vertices.size()) * kPositionBytes / kMiB,
                    double(ordered.indices.size()) * 4 / kMiB, m.materials.size() * 80, m.materials.size() * sizeof(GpuMaterial),
                    m.instances.size() * 144, m.instances.size() * sizeof(GpuInstance));
        std::printf("  ordering %.0f ms, packing %.0f ms\n", order_ms, pack_ms);
    }
    return 0;
}
