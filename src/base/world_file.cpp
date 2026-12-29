#include "base/world_file.h"

#include "base/growing.h"

#include "base/log.h"
#include "base/platform.h"
#include "base/text_lines.h"
#include "base/texture_cache.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <format>
#include <future>
#include <numeric>
#include <unordered_map>

namespace fs = std::filesystem;

bool parse_world(std::string_view text, std::vector<WorldPlace>& out, uint32_t& line)
{
    std::vector<WorldPlace> places;
    const bool ok = each_line(text, line, [&](std::string_view rest) {
        const std::string_view word = next_word(rest);
        if (word.empty()) return true;
        WorldPlace p = {.file = std::string(next_word(rest))};
        float v[4] = {};
        size_t count = 0;
        if (const size_t at = rest.find("without="); at != std::string_view::npos) {
            std::string_view names = rest.substr(at + 8);
            rest = rest.substr(0, at);
            while (!names.empty() && (names.back() == ' ' || names.back() == '\r' || names.back() == '\t')) names.remove_suffix(1);
            if (names.empty() || places.empty()) return false;              // the first one is the home, and whole
            for (size_t end = 0; end != std::string_view::npos; names.remove_prefix(std::min(end + 1, names.size()))) {
                end = names.find(',');
                p.without.emplace_back(names.substr(0, end));
                if (p.without.back().empty() || p.without.back().find(' ') != std::string::npos) return false;
                if (end == std::string_view::npos) break;
            }
        }
        if (word != "place" || p.file.empty() || places.size() == kMostWorldPlaces || !next_numbers(rest, kFarthestPlace, v, count) || count < 3) return false;
        p.at = {v[0], v[1], v[2]};
        p.yaw = v[3];
        if (!within(p.yaw, -360, 360)) return false;
        if (places.empty() && (p.at != glm::vec3(0) || p.yaw != 0)) return false;
        places.push_back(std::move(p));
        return true;
    });
    if (!ok || places.empty()) return false;
    out = std::move(places);
    return true;
}

bool is_world(const fs::path& file) { return file.extension() == ".txt"; }

bool world_read(const fs::path& file, const fs::path& assets, WorldFile& out)
{
    const std::string name = path_text(file);
    std::vector<uint8_t> bytes;
    if (!read_file(file, bytes)) {
        log_error("cannot read '{}'", name);
        return false;
    }
    std::vector<WorldPlace> places;
    uint32_t line = 0;
    if (!parse_world({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, places, line)) {
        if (line > 0) log_error("{}, line {}: expected 'place <file> x y z [yaw] [without=<object>,...]', at most {} of them within {:.0f} m, the first at 0 0 0", name, line, kMostWorldPlaces, kFarthestPlace);
        else log_error("{} places nothing", name);
        return false;
    }
    out = {};
    for (const WorldPlace& p : places) {
        std::error_code error;
        fs::path model = file.parent_path() / path_from_text(p.file);
        if (!fs::is_regular_file(model, error)) model = assets / path_from_text(p.file);
        if (!fs::is_regular_file(model, error)) {
            log_error("{} places '{}', which is neither beside it nor in the assets folder", name, p.file);
            return false;
        }
        const glm::mat4 at = glm::rotate(glm::translate(glm::mat4(1.0f), p.at), glm::radians(p.yaw), glm::vec3(0, 1, 0));
        const auto known = std::ranges::find(out.models, model, &WorldFile::Model::file);
        if (known != out.models.end()) known->places.push_back(at);
        else out.models.push_back({model, {at}, p.without});
    }
    return true;
}

namespace {

// Finds what is there already by a checksum of its bytes, and then looks closely.
class Known {
public:
    template <typename Same>
    uint32_t find(uint64_t sum, const Same& same) const
    {
        const auto [from, to] = numbers_.equal_range(sum);
        for (auto it = from; it != to; ++it) if (same(it->second)) return it->second;
        return UINT32_MAX;
    }
    void add(uint64_t sum, uint32_t number) { numbers_.emplace(sum, number); }

private:
    std::unordered_multimap<uint64_t, uint32_t> numbers_;
};

uint64_t sum_of(const TextureData& t) { return hash_bytes(t.baked.bytes.empty() ? t.rgba : t.baked.bytes, t.width * 31ull + t.height); }
bool same(const TextureData& a, const TextureData& b)
{
    return a.width == b.width && a.height == b.height && a.srgb == b.srgb && a.sampler == b.sampler && a.baked.format == b.baked.format && a.coarse == b.coarse && (a.coarse == 0 || a.cached == b.cached) && a.baked.bytes == b.baked.bytes && a.rgba == b.rgba;
}

// The corners and indices of a part.
std::span<const ModelVertex> vertices_of(const ModelData& m, const Primitive& p) { return {m.vertices.data() + p.first_vertex, p.vertex_count}; }
std::span<const uint32_t> indices_of(const ModelData& m, const Primitive& p) { return {m.indices.data() + p.first_index, p.index_count}; }
template <typename T>
std::span<const uint8_t> bytes_of(std::span<const T> items) { return {reinterpret_cast<const uint8_t*>(items.data()), items.size_bytes()}; }

uint64_t sum_of(const ModelData& m, const MeshRange& mesh)
{
    uint64_t sum = mesh.primitive_count;
    for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
        const Primitive& p = m.primitives[mesh.first_primitive + i];
        sum = hash_bytes(bytes_of(indices_of(m, p)), hash_bytes(bytes_of(vertices_of(m, p)), sum));
    }
    return sum;
}
// materials: what those of `b` are called in `a`.
bool same_mesh(const ModelData& a, const MeshRange& x, const ModelData& b, const MeshRange& y, std::span<const uint32_t> materials)
{
    if (x.primitive_count != y.primitive_count || x.windy != y.windy) return false;
    for (uint32_t i = 0; i < x.primitive_count; ++i) {
        const Primitive &p = a.primitives[x.first_primitive + i], &q = b.primitives[y.first_primitive + i];
        if (p.material != materials[q.material] || p.index_count != q.index_count || p.vertex_count != q.vertex_count ||
            !std::ranges::equal(bytes_of(indices_of(a, p)), bytes_of(indices_of(b, q))) || !std::ranges::equal(bytes_of(vertices_of(a, p)), bytes_of(vertices_of(b, q)))) {
            return false;
        }
    }
    return true;
}

// Whoever walks, or is bent by a skin, is only at home.
bool stays(const NodeData& n) { return n.skin == kNoSkin && !n.travels; }

// These objects and lamps once more, at each of the places. mesh_now: what their meshes are called in `to`.
std::string place_all(ModelData& to, const std::vector<NodeData>& nodes, const std::vector<LampData>& lamps, std::span<const uint32_t> mesh_now, std::span<const glm::mat4> places)
{
    if (to.lamps.size() + lamps.size() * places.size() > kMostFileLamps) return std::format("more than {} lamps", kMostFileLamps);
    for (const glm::mat4& place : places) {
        for (LampData lamp : lamps) {
            lamp.world = place * lamp.world;
            lamp.moving = kNoNode;
            to.lamps.push_back(std::move(lamp));
        }
    }
    uint64_t objects = to.instances.size();
    for (const glm::mat4& place : places) {
        for (NodeData n : nodes) {
            if (!stays(n)) continue;
            n.mesh = mesh_now[n.mesh];
            objects += to.meshes[n.mesh].primitive_count;
            if (objects > kMostWorldObjects) return std::format("more than {} objects", kMostWorldObjects);
            n.world = place * n.world;
            n.moving = kNoNode;                  // hangs still
            to.nodes.push_back(std::move(n));
        }
    }
    model_moving_last(to);
    return {};
}

}   // namespace

// book-begin: join
std::string model_join(ModelData& to, const ModelData& from, std::span<const glm::mat4> places, bool every_picture)
{
    // Only what is needed: nobody who walks, and no picture that only they wear.
    std::vector<bool> placed(from.meshes.size()), worn(from.materials.size()), shown(from.textures.size());
    for (const NodeData& n : from.nodes) if (stays(n)) placed[n.mesh] = true;
    if (from.growth) {
        placed[from.growth->ground] = true;
        for (const uint32_t mesh : from.growth->meshes) placed[mesh] = true;
    }
    for (size_t m = 0; m < from.meshes.size(); ++m) {
        for (uint32_t i = 0; placed[m] && i < from.meshes[m].primitive_count; ++i) worn[from.primitives[from.meshes[m].first_primitive + i].material] = true;
    }

    Known textures, meshes;
    for (size_t t = 0; t < to.textures.size(); ++t) textures.add(sum_of(to.textures[t]), static_cast<uint32_t>(t));
    for (size_t m = 0; m < to.meshes.size(); ++m) meshes.add(sum_of(to, to.meshes[m]), static_cast<uint32_t>(m));

    std::vector<int> texture_now(from.textures.size(), -1);
    const auto texture = [&](int number) {
        if (number < 0) return number;
        int& now = texture_now[static_cast<size_t>(number)];
        if (now >= 0) return now;
        const TextureData& t = from.textures[static_cast<size_t>(number)];
        const uint64_t sum = sum_of(t);
        uint32_t there = textures.find(sum, [&](uint32_t n) { return same(to.textures[n], t); });
        if (there == UINT32_MAX) {
            there = static_cast<uint32_t>(to.textures.size());
            to.textures.push_back(t);
            textures.add(sum, there);
            for (UncompressedTexture u : from.uncompressed) {
                if (u.number != static_cast<uint32_t>(number)) continue;
                u.number = there;
                to.uncompressed.push_back(std::move(u));
            }
        }
        return now = static_cast<int>(there);
    };
    std::vector<uint32_t> material_now(from.materials.size(), 0);
    for (size_t t = 0; every_picture && t < from.textures.size(); ++t) texture(static_cast<int>(t));
    for (size_t i = 0; i < from.materials.size(); ++i) {
        if (!worn[i]) continue;
        MaterialData m = from.materials[i];
        for (int* t : {&m.tex_base_color, &m.tex_metal_rough, &m.tex_normal, &m.tex_occlusion, &m.tex_emissive}) *t = texture(*t);
        const auto there = std::ranges::find(to.materials, m);
        material_now[i] = static_cast<uint32_t>(there - to.materials.begin());
        if (there != to.materials.end()) continue;
        // Their numbers have to fit into the G-buffer.
        if (m.clear > 0.0f && to.materials.size() > kMostClearMaterial) return std::format("a clear material would have a number above {}", kMostClearMaterial);
        if ((m.leaf > 0.0f || m.bare) && to.materials.size() > kMostLeafMaterial) return std::format("a material of leaves would have a number above {}", kMostLeafMaterial);
        to.materials.push_back(std::move(m));
    }
    std::vector<uint32_t> mesh_now(from.meshes.size(), 0);
    for (size_t m = 0; m < from.meshes.size(); ++m) {
        if (!placed[m]) continue;
        MeshRange mesh = from.meshes[m];
        const uint64_t sum = sum_of(from, mesh);
        const uint32_t there = meshes.find(sum, [&](uint32_t n) { return same_mesh(to, to.meshes[n], from, mesh, material_now); });
        mesh_now[m] = there != UINT32_MAX ? there : static_cast<uint32_t>(to.meshes.size());
        if (there != UINT32_MAX) continue;
        const uint32_t first = mesh.first_primitive;
        mesh.first_primitive = static_cast<uint32_t>(to.primitives.size());
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) {
            Primitive p = from.primitives[first + i];
            const auto vertices = vertices_of(from, p);
            const auto indices = indices_of(from, p);
            if (to.vertices.size() + vertices.size() > UINT32_MAX / 4 || to.indices.size() + indices.size() > UINT32_MAX / 4) return "too many triangles";
            p.first_vertex = static_cast<uint32_t>(to.vertices.size());
            p.first_index = static_cast<uint32_t>(to.indices.size());
            p.material = material_now[p.material];
            to.vertices.insert(to.vertices.end(), vertices.begin(), vertices.end());
            to.indices.insert(to.indices.end(), indices.begin(), indices.end());
            to.primitives.push_back(p);
        }
        meshes.add(sum, mesh_now[m]);
        to.meshes.push_back(mesh);
    }

    to.zero_area_triangles += from.zero_area_triangles;
    if (from.growth && !places.empty()) {
        if (to.growth || places.size() > 1) return "things grow on two of its parts, and only one map of that is possible";
        GrowthMap map = *from.growth;
        if (std::string problem = growth_move(map, places[0], mesh_now); !problem.empty()) return problem;
        to.growth = std::make_shared<const GrowthMap>(std::move(map));
    }
    return place_all(to, from.nodes, from.lamps, mesh_now, places);
}
// book-end: join

bool world_load(const WorldFile& world, ModelData& out, const PictureSettings& pictures, uint32_t animation, bool grows)
{
    // Each file by itself, and all at once: the largest decides how long it takes.
    std::vector<ModelData> models(world.models.size());
    std::vector<std::future<bool>> read;
    for (size_t i = 0; i < models.size(); ++i) {
        read.push_back(std::async(std::launch::async, [&, i] {
            if (!model_load(world.models[i].file, models[i], pictures, animation)) return false;
            for (const std::string& name : world.models[i].without) {
                if (std::erase_if(models[i].nodes, [&](const NodeData& n) { return n.name == name; }) > 0) continue;
                log_error("'{}' has no object '{}' that could stay away", path_text(world.models[i].file), name);
                return false;
            }
            if (!world.models[i].without.empty()) model_moving_last(models[i]);
            if (grows) growth_read(world.models[i].file, models[i]);
            return true;
        }));
    }
    bool ok = true;
    for (std::future<bool>& r : read) ok = r.get() && ok;
    out = {};
    if (!ok) return false;
    out = std::move(models.front());
    for (size_t i = 0; i < models.size(); ++i) {
        const std::span<const glm::mat4> places = world.models[i].places;
        std::string problem;
        if (i > 0) {
            problem = model_join(out, models[i], places, !world.models[i].without.empty());
            models[i] = {};
        } else if (places.size() > 1) {                  // the home is there once already
            std::vector<uint32_t> same_meshes(out.meshes.size());
            std::iota(same_meshes.begin(), same_meshes.end(), 0u);
            problem = place_all(out, std::vector<NodeData>(out.nodes), std::vector<LampData>(out.lamps), same_meshes, places.subspan(1));
        }
        if (problem.empty()) continue;
        log_error("'{}' does not fit into the world: {}", path_text(world.models[i].file), problem);
        out = {};
        return false;
    }
    log_info("a world of {} models: {} triangles, {} objects, {} materials, {} textures", world.models.size(), out.indices.size() / 3, out.instances.size(), out.materials.size(),
             out.textures.size());
    return true;
}
