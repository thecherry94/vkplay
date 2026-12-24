#include "person.h"

#include "base/log.h"
#include "base/platform.h"

#include <ufbx.h>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <map>
#include <memory>
#include <string_view>

using glm::mat3, glm::mat4, glm::vec2, glm::vec3;

namespace {

// More than any person of a game has. A file that asks for more is damaged, or not a person.
constexpr size_t kMostVertices = 1u << 20, kMostJoints = 1024, kMostPoses = 100'000, kMostBytes = 256u << 20;
constexpr float kLargest = 100;        // metres

struct Close {
    void operator()(ufbx_scene* scene) const { ufbx_free_scene(scene); }
};
using Scene = std::unique_ptr<ufbx_scene, Close>;

template <class... Args> std::nullopt_t refuse(const std::filesystem::path& file, std::format_string<Args...> why, Args&&... args)
{
    log_error("cannot use '{}': {}", path_text(file), std::format(why, std::forward<Args>(args)...));
    return std::nullopt;
}

Scene open(const std::filesystem::path& file)
{
    std::vector<uint8_t> bytes;
    if (!read_file(file, bytes)) {
        log_error("cannot read '{}'", path_text(file));
        return nullptr;
    }
    ufbx_load_opts options{};
    options.target_axes = ufbx_axes_right_handed_y_up;
    options.target_unit_meters = 1;
    options.space_conversion = UFBX_SPACE_CONVERSION_MODIFY_GEOMETRY;
    options.generate_missing_normals = true;
    options.temp_allocator.memory_limit = options.result_allocator.memory_limit = kMostBytes;
    ufbx_error error;
    Scene scene(ufbx_load_memory(bytes.data(), bytes.size(), &options, &error));
    if (!scene) log_error("cannot use '{}': {}", path_text(file), error.description.data);
    return scene;
}

// People in FBX files look along +Z, ours along -Z: half a turn.
vec3 to_vec(ufbx_vec3 v) { return {-static_cast<float>(v.x), static_cast<float>(v.y), -static_cast<float>(v.z)}; }

// A rotation and a place, without the size that bones often carry around. Empty: useless numbers.
std::optional<mat4> to_place(const ufbx_matrix& m)
{
    mat3 turn(to_vec(m.cols[0]), to_vec(m.cols[1]), to_vec(m.cols[2]));
    const vec3 at = to_vec(m.cols[3]);
    for (int k = 0; k < 3; ++k) {
        const float length = glm::length(turn[k]);
        if (!(length > 1e-6f && length < 1e6f)) return std::nullopt;
        turn[k] /= length;
    }
    if (!(glm::determinant(turn) > 0.99f) || !(glm::length(at) < kLargest)) return std::nullopt;   // NaN fails too
    mat4 place(turn);
    place[3] = glm::vec4(at, 1);
    return place;
}

// Names go into paths and into our own files: letters, digits, spaces and a few signs, and not without end.
bool harmless(std::string_view name)
{
    return name.size() <= 100 && name.find("..") == std::string_view::npos && std::all_of(name.begin(), name.end(), [](unsigned char c) { return std::isalnum(c) || c == ' ' || c == '_' || c == '-' || c == '.'; });
}

// The strongest four of a vertex, adding up to 1. Empty: there is none.
std::optional<Hold> hold_of(const ufbx_skin_deformer& skin, uint32_t vertex, const std::vector<int>& joint_of)
{
    if (vertex >= skin.vertices.count) return std::nullopt;
    const ufbx_skin_vertex& v = skin.vertices.data[vertex];   // ufbx sorts them, the heaviest first
    Hold hold;
    hold.weights = glm::vec4(0);
    float sum = 0;
    for (uint32_t i = 0, k = 0; i < v.num_weights && k < 4; ++i) {
        const ufbx_skin_weight& w = skin.weights.data[v.weight_begin + i];
        if (!(w.weight > 0) || joint_of[w.cluster_index] < 0) continue;
        hold.joints[static_cast<int>(k)] = joint_of[w.cluster_index], hold.weights[static_cast<int>(k)] = static_cast<float>(w.weight), sum += static_cast<float>(w.weight);
        ++k;
    }
    if (!(sum > 0)) return std::nullopt;
    hold.weights /= sum;
    return hold;
}

}   // namespace

int Person::joint(const std::string& name) const
{
    const auto found = std::find_if(joints.begin(), joints.end(), [&](const PersonJoint& j) { return j.name == name; });
    return found == joints.end() ? -1 : static_cast<int>(found - joints.begin());
}

// book-begin: read-person
std::optional<Person> read_person(const std::filesystem::path& file)
{
    const Scene scene = open(file);
    if (!scene) return std::nullopt;
    Person person;
    std::map<const ufbx_node*, int> number;
    // The joints: whatever skin hangs from, and all between that and the root. ufbx names parents first.
    std::map<const ufbx_node*, bool> wanted;
    for (const ufbx_skin_cluster* cluster : scene->skin_clusters) {
        for (const ufbx_node* n = cluster->bone_node; n && !n->is_root; n = n->parent) wanted[n] = true;
    }
    for (const ufbx_node* node : scene->nodes) {
        if (!wanted.contains(node)) continue;
        const auto place = to_place(node->node_to_world);
        if (!place) return refuse(file, "the joint '{}' has no usable place", node->name.data);
        if (!harmless(node->name.data)) return refuse(file, "a joint has a strange name");
        if (person.joint(node->name.data) >= 0) return refuse(file, "two joints are called '{}'", node->name.data);
        const auto above = number.find(node->parent);
        number[node] = static_cast<int>(person.joints.size());
        person.joints.push_back({node->name.data, above == number.end() ? -1 : above->second, *place});
    }
    if (person.joints.empty() || person.joints.size() > kMostJoints) return refuse(file, "it has {} joints", person.joints.size());

    std::map<std::string, PersonPart> parts;
    size_t vertices = 0;
    for (const ufbx_mesh* mesh : scene->meshes) {
        if (mesh->skin_deformers.count == 0 || mesh->instances.count == 0) continue;
        const ufbx_skin_deformer& skin = *mesh->skin_deformers.data[0];
        std::vector<int> joint_of;
        for (const ufbx_skin_cluster* cluster : skin.clusters) joint_of.push_back(cluster->bone_node ? number.at(cluster->bone_node) : -1);
        const ufbx_matrix to_world = mesh->instances.data[0]->geometry_to_world, normal_to_world = ufbx_matrix_for_normals(&to_world);
        std::vector<uint32_t> corners(mesh->max_face_triangles * 3);
        std::map<std::pair<std::string, std::array<int, 6>>, uint32_t> known;   // corners that look the same become one vertex
        for (size_t f = 0; f < mesh->faces.count; ++f) {
            const uint32_t material = mesh->face_material.count ? mesh->face_material.data[f] : 0;
            const std::string name = material < mesh->materials.count ? mesh->materials.data[material]->name.data : "";
            if (!harmless(name)) return refuse(file, "a material has a strange name");
            PersonPart& part = parts[name];
            part.material = name;
            const uint32_t triangles = ufbx_triangulate_face(corners.data(), corners.size(), mesh, mesh->faces.data[f]);
            for (uint32_t i = 0; i < 3 * triangles; ++i) {
                const uint32_t c = corners[i], v = mesh->vertex_indices.data[c];
                const vec3 at = to_vec(ufbx_transform_position(&to_world, mesh->vertices.data[v])), normal = to_vec(ufbx_transform_direction(&normal_to_world, ufbx_get_vertex_vec3(&mesh->vertex_normal, c)));
                const ufbx_vec2 uv = mesh->vertex_uv.exists ? ufbx_get_vertex_vec2(&mesh->vertex_uv, c) : ufbx_vec2{};
                if (!(glm::length(at) < kLargest) || !(glm::length(normal) > 1e-6f && glm::length(normal) < 1e6f) || !(std::abs(uv.x) < 1000 && std::abs(uv.y) < 1000)) return refuse(file, "a vertex has useless numbers");
                const glm::ivec3 n = glm::ivec3(glm::round(glm::normalize(normal) * 200.0f));
                const std::array<int, 6> key = {static_cast<int>(v), n.x, n.y, n.z, static_cast<int>(std::lround(uv.x * 65536)), static_cast<int>(std::lround(uv.y * 65536))};
                const auto [it, added] = known.try_emplace({name, key}, static_cast<uint32_t>(part.mesh.vertices.size()));
                if (added) {
                    if (++vertices > kMostVertices) return refuse(file, "it has more than {} vertices", kMostVertices);
                    const auto hold = hold_of(skin, v, joint_of);
                    if (!hold) return refuse(file, "a vertex hangs from no joint");
                    part.mesh.vertices.push_back({at, glm::normalize(normal), vec2(uv.x, 1 - uv.y)});
                    part.holds.push_back(*hold);
                }
                part.mesh.indices.push_back(it->second);
            }
        }
    }
    for (auto& [name, part] : parts) person.parts.push_back(std::move(part));
    if (person.parts.empty()) return refuse(file, "nothing in it is bent by joints");
    return person;
}
// book-end: read-person

std::optional<Recording> read_recording(const std::filesystem::path& file, const Person& person, float other)
{
    const Scene scene = open(file);
    if (!scene) return std::nullopt;
    Recording recording;
    recording.rate = static_cast<float>(scene->settings.frames_per_second);
    if (!(recording.rate >= 1 && recording.rate <= 1000)) return refuse(file, "it has {} poses a second", recording.rate);
    std::vector<uint32_t> node_of;
    for (const PersonJoint& joint : person.joints) {
        const ufbx_node* node = ufbx_find_node(scene.get(), joint.name.c_str());
        if (!node) return refuse(file, "it does not know the joint '{}'", joint.name);
        node_of.push_back(node->typed_id);
    }
    const double begin = scene->anim->time_begin, length = scene->anim->time_end - begin;
    if (!(length > 0 && length * recording.rate < kMostPoses)) return refuse(file, "it lasts {} seconds", length);
    const int count = static_cast<int>(std::lround(length * recording.rate)) + 1;
    for (int i = 0; i < count; ++i) {
        ufbx_error error;
        const Scene now(ufbx_evaluate_scene(scene.get(), scene->anim, begin + i / static_cast<double>(recording.rate), nullptr, &error));
        if (!now) return refuse(file, "{}", error.description.data);
        JointPlaces& pose = recording.poses.emplace_back();
        for (size_t j = 0; j < node_of.size(); ++j) {
            const auto place = to_place(now->nodes.data[node_of[j]]->node_to_world);
            if (!place) return refuse(file, "the joint '{}' has no usable place", person.joints[j].name);
            pose.push_back(*place);
        }
        for (size_t j = 0; j < node_of.size(); ++j) {
            const int above = person.joints[j].above;
            if (above < 0) continue;
            const float here = glm::distance(vec3(pose[j][3]), vec3(pose[static_cast<size_t>(above)][3])), there = glm::distance(vec3(person.joints[j].bind[3]), vec3(person.joints[static_cast<size_t>(above)].bind[3]));
            if (std::abs(here - there) > other) return refuse(file, "it was made for somebody else: '{}' is {:.0f} mm from the joint above, not {:.0f}", person.joints[j].name, 1000 * here, 1000 * there);
        }
    }
    return recording;
}

// book-begin: read-tga
std::optional<PersonPicture> read_tga(const std::filesystem::path& file)
{
    std::vector<uint8_t> bytes;
    if (!read_file(file, bytes)) return refuse(file, "it cannot be read");
    if (bytes.size() < 18) return refuse(file, "it is too short");
    const auto word = [&](size_t at) { return static_cast<uint32_t>(bytes[at]) | static_cast<uint32_t>(bytes[at + 1]) << 8; };
    // Byte 1: a table of colours, 2: the kind of picture, 16: bits a pixel, 17: which corner comes first.
    const uint32_t width = word(12), height = word(14), size = bytes[16] / 8u;
    if (bytes[1] != 0 || bytes[2] != 2 || (bytes[16] != 24 && bytes[16] != 32) || (bytes[17] & 0x10)) return refuse(file, "only TGA pictures of 24 or 32 bits, not compressed, are read");
    if (width == 0 || height == 0 || width > 8192 || height > 8192) return refuse(file, "it has {} x {} pixels", width, height);
    const size_t start = 18 + static_cast<size_t>(bytes[0]), count = static_cast<size_t>(width) * height;
    if (bytes.size() < start + count * size) return refuse(file, "it ends too early");
    PersonPicture picture{width, height, std::vector<uint8_t>(count * 4, 255)};
    const bool from_top = bytes[17] & 0x20;
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t* row = bytes.data() + start + static_cast<size_t>(from_top ? y : height - 1 - y) * width * size;
        for (uint32_t x = 0; x < width; ++x) {
            uint8_t* to = &picture.rgba[(static_cast<size_t>(y) * width + x) * 4];
            to[0] = row[x * size + 2], to[1] = row[x * size + 1], to[2] = row[x * size];   // stored as blue, green, red
            if (size == 4) to[3] = row[x * size + 3];
        }
    }
    return picture;
}
// book-end: read-tga

vec3 bent(const Person& person, const JointPlaces& places, const Hold& hold, vec3 position)
{
    vec3 sum(0);
    for (int k = 0; k < 4; ++k) {
        if (hold.weights[k] == 0) continue;
        const size_t j = static_cast<size_t>(hold.joints[k]);
        sum += hold.weights[k] * vec3(places[j] * glm::inverse(person.joints[j].bind) * glm::vec4(position, 1));
    }
    return sum;
}

Poser::Poser(const Person& p) : person(p)
{
    for (size_t j = 0; j < p.joints.size(); ++j) {
        below.emplace_back();
        for (int up = static_cast<int>(j); up >= 0; up = p.joints[static_cast<size_t>(up)].above) below[static_cast<size_t>(up)].push_back(static_cast<int>(j));
    }
}

void Poser::turn(JointPlaces& at, size_t j, const glm::quat& by, vec3 around) const
{
    const mat4 move = glm::translate(mat4(1), around) * glm::mat4_cast(by) * glm::translate(mat4(1), -around);
    for (const int k : below[j]) at[static_cast<size_t>(k)] = move * at[static_cast<size_t>(k)];
}

void Poser::reach(JointPlaces& at, size_t upper, size_t lower, size_t end, vec3 goal, vec3 towards) const
{
    const vec3 a = at[upper][3], b = at[lower][3], c = at[end][3];
    const float la = glm::distance(a, b), lb = glm::distance(b, c), span = std::clamp(glm::distance(a, goal), std::abs(la - lb) + 0.001f, la + lb - 0.0005f);
    const vec3 d = glm::normalize(goal - a), out = glm::normalize(towards - d * glm::dot(towards, d));
    const float cosine = (la * la + span * span - lb * lb) / (2 * la * span);
    const vec3 middle = a + la * (cosine * d + std::sqrt(std::max(1 - cosine * cosine, 0.0f)) * out);
    // The bone turns with the plane of the bend, otherwise the sleeve would twist.
    const vec3 was = (b - a) - glm::normalize(c - a) * glm::dot(b - a, glm::normalize(c - a));
    const auto frame = [](vec3 along, vec3 side) { const vec3 x = glm::normalize(along), z = glm::normalize(glm::cross(x, side)); return mat3(x, glm::cross(z, x), z); };
    turn(at, upper, glm::quat_cast(frame(middle - a, out) * glm::transpose(frame(b - a, glm::length(was) > 0.01f ? was : towards))));
    const vec3 elbow = at[lower][3];
    turn(at, lower, glm::quat(glm::normalize(vec3(at[end][3]) - elbow), glm::normalize(a + span * d - elbow)));
}
