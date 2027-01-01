// A file that becomes one mesh, and whose numbers are shifted to where it will lie among others: read back as the card would.
#include "base/arrival.h"
#include "base/meshes.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <string_view>
#include <cstdio>
#include <random>

namespace {

int g_failures = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
            ++g_failures;                                                        \
        }                                                                        \
    } while (0)

// A triangle in the world: its material's colour and its corners, the lowest first, without turning it around.
struct Seen {
    glm::vec4 colour;
    std::array<glm::vec3, 3> at;
    float faces;                            // whether its corners' normals look to its front
};
Seen seen(glm::vec4 colour, std::array<glm::vec3, 3> at, glm::vec3 normal)
{
    const glm::vec3 front = glm::cross(at[1] - at[0], at[2] - at[0]);
    const auto less = [](const glm::vec3& a, const glm::vec3& b) { return std::tie(a.x, a.y, a.z) < std::tie(b.x, b.y, b.z); };
    std::ranges::rotate(at, std::ranges::min_element(at, less));
    return {colour, at, glm::dot(front, normal)};
}
bool before(const Seen& a, const Seen& b)
{
    for (int i = 0; i < 4; ++i) if (a.colour[i] != b.colour[i]) return a.colour[i] < b.colour[i];
    // To the last bit: with room for rounding this would be no order, and sorting by it a matter of luck.
    for (int k = 0; k < 3; ++k) for (int i = 0; i < 3; ++i) if (a.at[k][i] != b.at[k][i]) return a.at[k][i] < b.at[k][i];
    return false;
}

std::vector<Seen> in_the_model(const ModelData& m)
{
    std::vector<Seen> all;
    for (const Instance& instance : m.instances) {
        const Primitive& p = m.primitives[instance.primitive];
        const glm::mat3 linear(instance.world);
        const float mirrored = glm::determinant(linear) < 0 ? -1.0f : 1.0f;
        for (uint32_t i = 0; i + 2 < p.index_count; i += 3) {
            std::array<glm::vec3, 3> at;
            glm::vec3 normal(0);
            for (uint32_t k = 0; k < 3; ++k) {
                const ModelVertex& v = m.vertices[p.first_vertex + m.indices[p.first_index + i + k]];
                at[k] = instance.world * glm::vec4(v.position, 1), normal += glm::transpose(glm::inverse(linear)) * v.normal;
            }
            // Seen from the front, a thing in a mirror runs the other way round.
            if (mirrored < 0) std::swap(at[1], at[2]);
            all.push_back(seen(m.materials[p.material].base_color, at, normal));
        }
    }
    return all;
}

// The buffers of a card with much else in them, and the arrival at a place in the middle.
std::vector<Seen> on_the_card(const Arrival& a, const Arrival& before_shift, const ArrivalRoom& at, std::mt19937& random)
{
    const ArrivalRoom needs = arrival_needs(before_shift);
    PackedVertices card;
    card.words.resize(size_t{at.attributes} + needs.attributes + 100);
    std::vector<uint32_t> indices(size_t{at.indices} + needs.indices + 100);
    for (uint32_t& w : card.words) w = static_cast<uint32_t>(random());
    for (uint32_t& i : indices) i = static_cast<uint32_t>(random());
    const auto positions = a.packed.words.begin() + size_t{needs.vertices} * kPositionWords;
    std::copy(a.packed.words.begin(), positions, card.words.begin() + size_t{at.vertices} * kPositionWords);
    std::copy(positions, a.packed.words.end(), card.words.begin() + at.attributes);
    std::ranges::copy(a.data.indices, indices.begin() + at.indices);

    std::vector<Seen> all;
    CHECK(a.rows.size() == a.data.primitives.size() && a.first_triangle.size() == a.rows.size());
    for (size_t part = 0; part < a.rows.size(); ++part) {
        const GpuInstance& row = a.rows[part];
        const Primitive& p = a.data.primitives[part];
        const uint32_t material = (row.material_flags & (kCoarseMesh - 1)) - at.materials;
        CHECK(row.first_vertex == p.first_vertex && row.first_index == p.first_index && row.first_attribute == a.packed.parts[part].first_attribute && material < a.data.materials.size());
        CHECK(p.material - at.materials == material && a.first_triangle[part] >= at.triangles);
        for (uint32_t i = 0; i + 2 < p.index_count; i += 3) {
            std::array<glm::vec3, 3> corners;
            glm::vec3 normal(0);
            for (uint32_t k = 0; k < 3; ++k) {
                const ModelVertex v = vertex_unpack(card, p, a.packed.parts[part], indices[row.first_index + i + k]);
                corners[k] = v.position, normal += v.normal;
            }
            const CompactTriangle& t = a.triangles[a.first_triangle[part] - at.triangles + i / 3];
            CHECK(std::bit_cast<float>(t.corner_n0.x) == corners[0].x && std::bit_cast<float>(t.corner_n0.y) == corners[0].y && t.uv2_density_material.w == at.materials + material && t.tangents.w == 1);
            all.push_back(seen(a.data.materials[material].base_color, corners, normal));
        }
    }
    return all;
}

void same_triangles(const char* name, ModelData model, uint32_t most = kMostTrianglesInOne)
{
    std::mt19937 random(4);
    std::vector<Seen> right = in_the_model(model), got;
    std::vector<Arrival> pieces;
    const std::string why = arrival_from(std::move(model), pieces, most);
    if (!why.empty()) std::printf("%s: %s\n", name, why.c_str());
    CHECK(why.empty() && (pieces.size() == 1) == (right.size() <= most));
    size_t parts = 0;
    for (const Arrival& whole : pieces) {
        Arrival shifted = whole;
        const ArrivalRoom at = {.vertices = 1000, .attributes = 3 * 1000 + 3 * static_cast<uint32_t>(whole.data.vertices.size()) + 777, .indices = 5000, .triangles = 321, .materials = 45};
        arrival_shift(shifted, at);
        const std::vector<Seen> own = on_the_card(shifted, whole, at, random);
        CHECK(!own.empty() && own.size() <= most && whole.data.materials.size() == pieces[0].data.materials.size());
        got.insert(got.end(), own.begin(), own.end());
        parts += whole.rows.size();
        // Whoever draws it once more beside the picture gets the triangles of which its structure is built.
        ArrivedMesh there;
        there.pieces.emplace_back().arrival = shifted;
        const MeshShape shape = shape_of(there);
        const std::vector<AccelPart>& built = shifted.plan.meshes[0].parts;
        CHECK(!shape.parts.empty() && std::ranges::equal(shape.parts, built, [](const MeshShape::Part& a, const AccelPart& b) { return a.first_index == b.first_index && a.index_count == b.index_count && a.first_vertex == b.first_vertex; }));
    }
    std::ranges::sort(right, before), std::ranges::sort(got, before);
    CHECK(right.size() == got.size());
    size_t wrong = 0, turned = 0;
    for (size_t i = 0; i < std::min(right.size(), got.size()); ++i) {
        wrong += before(right[i], got[i]) || before(got[i], right[i]);
        turned += right[i].faces * got[i].faces < 0 && std::abs(right[i].faces) > 1e-6f;
    }
    std::printf("%s: %zu triangles in %zu pieces with %zu parts, %zu elsewhere, %zu turned around\n", name, got.size(), pieces.size(), parts, wrong, turned);
    CHECK(wrong == 0 && turned == 0);
}

// Two materials, five things of them, one in a mirror, one flat, one turned and stretched.
ModelData few_things()
{
    ModelData m;
    m.materials.resize(3);
    m.materials[0].base_color = {1, 0, 0, 1}, m.materials[1].base_color = {0, 1, 0, 1}, m.materials[2].base_color = {0, 0, 1, 1};     // nothing wears the third
    for (uint32_t mesh = 0; mesh < 2; ++mesh) {
        const auto first = static_cast<uint32_t>(m.vertices.size());
        for (int i = 0; i < 4; ++i) m.vertices.push_back({.position = {i & 1, i >> 1, 0.2f * static_cast<float>(mesh * i)}, .u = static_cast<float>(i & 1), .normal = {0, 0, 1}, .v = static_cast<float>(i >> 1), .tangent = {1, 0, 0, 1}});
        m.primitives.push_back({.first_index = static_cast<uint32_t>(m.indices.size()), .index_count = 6, .first_vertex = first, .vertex_count = 4, .material = mesh, .min = {0, 0, 0}, .max = {1, 1, 0.6f}});
        for (const uint32_t i : {0u, 1u, 3u, 0u, 3u, 2u}) m.indices.push_back(i);
        m.meshes.push_back({mesh, 1});
    }
    const glm::mat4 one(1.0f);
    m.nodes = {{.mesh = 0}, {.mesh = 1, .world = glm::translate(one, glm::vec3(3, 0, 1))}, {.mesh = 0, .world = glm::scale(glm::translate(one, glm::vec3(0, 5, 0)), glm::vec3(-1, 1, 1))},
               {.mesh = 1, .world = glm::scale(glm::rotate(one, 1.0f, glm::vec3(0, 1, 0)), glm::vec3(2, 0.5f, 1))}, {.mesh = 0, .world = glm::translate(one, glm::vec3(0, 0, 9))}};
    model_moving_last(m);
    return m;
}

void refusals()
{
    const auto refused = [](auto change) {
        ModelData m = few_things();
        change(m);
        std::vector<Arrival> a;
        return !arrival_from(std::move(m), a).empty();
    };
    CHECK(!refused([](ModelData&) {}));
    CHECK(refused([](ModelData& m) { m.materials[1].pane = 1.5f; }) && refused([](ModelData& m) { m.materials[0].clear = 1.3f; }) && !refused([](ModelData& m) { m.materials[2].pane = 1.5f; }));
    CHECK(refused([](ModelData& m) { m.meshes[1].windy = Windy::Grass; }) && refused([](ModelData& m) { m.moving_instances = 1; }) && refused([](ModelData& m) { m.skins.emplace_back(); }));
    CHECK(refused([](ModelData& m) { m = {}; }) && refused([](ModelData& m) { m.nodes.clear(), m.instances.clear(); }));
    std::vector<Arrival> a;
    CHECK(!arrival_read("no/such/file.gltf", {}, a).empty());
}

}   // namespace

// One object out of several, by its name.
void one_of_them(const char* file)
{
    ModelData whole;
    CHECK(model_load(file, whole));
    size_t all = 0;
    for (const NodeData& node : whole.nodes) {
        std::vector<Arrival> out;
        const std::string why = arrival_read(file, {}, out, kMostTrianglesInOne, node.name);
        CHECK(why.empty() && !out.empty());
        size_t triangles = 0, right = 0;
        for (const Arrival& a : out) for (const Primitive& p : a.data.primitives) triangles += p.index_count / 3;
        const MeshRange& mesh = whole.meshes[node.mesh];
        for (uint32_t i = 0; i < mesh.primitive_count; ++i) right += whole.primitives[mesh.first_primitive + i].index_count / 3;
        CHECK(triangles == right && triangles > 0);
        all += triangles;
    }
    std::printf("%s: %zu objects one by one, %zu triangles\n", file, whole.nodes.size(), all);
    std::vector<Arrival> none;
    CHECK(!arrival_read(file, {}, none, kMostTrianglesInOne, "nobody").empty());
}

// And a picture that is on the card already keeps its number.
void known_pictures(const char* file)
{
    const std::filesystem::path cache = "arrival-cache";
    std::filesystem::remove_all(cache);
    ModelData first, second;
    CHECK(model_load(file, first, {.bake = true, .cache = cache}) && !first.textures.empty());
    KnownTextures known;
    for (size_t i = 0; i < first.textures.size(); ++i)
        if (const TextureData& t = first.textures[i]; i != 1) known[t.cached] = {.number = static_cast<uint32_t>(40 + i), .width = t.width, .height = t.height, .sampler = t.sampler};
    CHECK(model_load(file, second, {.bake = true, .cache = cache, .known = &known}) && second.textures.size() == first.textures.size());
    for (size_t i = 0; i < second.textures.size(); ++i) {
        const TextureData &a = first.textures[i], &b = second.textures[i];
        const bool there = known.contains(a.cached);
        CHECK(a.width == b.width && a.height == b.height && (b.there != TextureData::kNotThere) == there && b.baked.bytes.empty() == there);
    }
    if (!known.empty()) {                       // the same picture, laid on in another way, is another entry of the table
        known.begin()->second.sampler.nearest = !known.begin()->second.sampler.nearest;
        ModelData third;
        CHECK(model_load(file, third, {.bake = true, .cache = cache, .known = &known}));
        CHECK(std::ranges::none_of(third.textures, [&](const TextureData& t) { return t.there == known.begin()->second.number; }));
    }
}

int main(int argc, char** argv)
{
    if (argc > 3 && std::string_view(argv[1]) == "objects") return one_of_them(argv[2]), known_pictures(argv[3]), g_failures;
    same_triangles("a few things", few_things());
    same_triangles("a few things", few_things(), 1);
    for (int i = 1; i < argc; ++i) {
        ModelData m;
        CHECK(model_load(argv[i], m));
        // Cut into pieces: the same triangles, each once.
        const auto all = static_cast<uint32_t>(in_the_model(m).size());
        for (const uint32_t most : {all / 13 + 1, all / 3 + 1}) same_triangles(argv[i], m, most);
        same_triangles(argv[i], std::move(m));
    }
    refusals();
    std::printf(g_failures == 0 ? "what arrives is what stands in the file\n" : "arrivals are WRONG\n");
    return g_failures == 0 ? 0 : 1;
}
