// People from a cast, put into a scene as if its file had brought them along: bodies, clothes, joints.
#include "base/people.h"

#include "base/log.h"
#include "base/model_data.h"
#include "base/platform.h"
#include "base/share_work.h"

#include <algorithm>
#include <map>

namespace {

// What a cast's pieces are called in the scene.
struct Taken {
    const ModelData& cast;
    ModelData& scene;
    std::map<int, int> textures;

    int texture(int number)
    {
        if (number < 0) return number;
        const auto [known, is_new] = textures.try_emplace(number, static_cast<int>(scene.textures.size()));
        if (is_new) {
            scene.textures.push_back(cast.textures[static_cast<size_t>(number)]);
            for (UncompressedTexture t : cast.uncompressed) {
                if (t.number != static_cast<uint32_t>(number)) continue;
                t.number = static_cast<uint32_t>(known->second);
                scene.uncompressed.push_back(std::move(t));
            }
        }
        return known->second;
    }
    uint32_t material(uint32_t number, const PersonLine& p, bool dry, bool wet)
    {
        // Wet clothes are a material of their own, of the same name with "wet" behind it.
        const auto soaked = std::ranges::find(cast.materials, cast.materials[number].name + " wet", &MaterialData::name);
        MaterialData m = wet && soaked != cast.materials.end() ? *soaked : cast.materials[number];
        for (int* t : {&m.tex_base_color, &m.tex_metal_rough, &m.tex_normal, &m.tex_occlusion, &m.tex_emissive}) *t = texture(*t);
        // The name says which part of a body it is: "man_18 clothes".
        if (m.name.find(" clothes") != std::string::npos || m.name.ends_with(" fur")) m.base_color *= glm::vec4(p.tint, 1);
        if (m.name.find(" trousers") != std::string::npos) m.base_color *= glm::vec4(p.trousers, 1);
        if (m.name.ends_with(" hair")) m.base_color *= glm::vec4(p.hair, 1);
        m.sheltered = m.sheltered || dry;
        scene.materials.push_back(std::move(m));
        return static_cast<uint32_t>(scene.materials.size() - 1);
    }
    // The same triangles for everybody; their corners count from the first vertex.
    uint32_t indices(const Primitive& p)
    {
        const auto first = cast.indices.begin() + p.first_index;
        const auto at = static_cast<uint32_t>(scene.indices.size());
        scene.indices.insert(scene.indices.end(), first, first + p.index_count);
        return at;
    }
};

// Where a cast has something, and in which one it is.
struct Found {
    size_t cast = 0;
    const NodeData* node = nullptr;          // null: in none
};
Found find(const std::vector<ModelData>& casts, const std::string& name)
{
    for (size_t i = 0; i < casts.size(); ++i) {
        const auto node = std::ranges::find(casts[i].nodes, name, &NodeData::name);
        if (node != casts[i].nodes.end()) return {i, &*node};
    }
    return {};
}

// Appends the movements of one cast to those of all.
void add_moves(AnimationData& to, const AnimationData& from)
{
    const auto times = static_cast<uint32_t>(to.times.size()), values = static_cast<uint32_t>(to.values.size()), rest = static_cast<uint32_t>(to.rest.size()), nodes = static_cast<uint32_t>(to.nodes.size());
    to.times.insert(to.times.end(), from.times.begin(), from.times.end());
    to.values.insert(to.values.end(), from.values.begin(), from.values.end());
    to.rest.insert(to.rest.end(), from.rest.begin(), from.rest.end());
    to.names.insert(to.names.end(), from.names.begin(), from.names.end());
    for (MovingNode n : from.nodes) {
        if (n.parent != kNoNode) n.parent += nodes;
        if (n.pose != kNoNode) n.pose += rest;
        to.nodes.push_back(n);
    }
    for (AnimationClip clip : from.clips) {
        for (AnimationChannel& c : clip.channels) c.pose += rest, c.first_key += times, c.first_value += values;
        to.clips.push_back(std::move(clip));
    }
}

}   // namespace

void people_know(PeopleRead& read)
{
    read.people = std::make_shared<People>();
    for (const ModelData& cast : read.casts) add_moves(read.people->moves, cast.animation);
    if (const std::string problem = skeletons_find(*read.people); !problem.empty()) {
        log_warn("nobody is in the streets: {}", problem);
        read.damaged = true;
    }
}

namespace {

// Somebody from the text, once it is known what they will do.
struct Coming {
    PersonLine line;                         // for today's weather
    Found body, thing;
    bool unknown = false;                    // the cast does not have them, or has not learnt what they do
    uint32_t skeleton = 0;
    Person person;
    std::string problem;                     // why they stay away
};

// Puts one after the other into the scene.
struct Joining {
    ModelData& data;
    People& people;
    std::vector<Taken> taken;                // of each cast
    std::vector<uint32_t> first_node;        // of each cast, among all their joints
    uint32_t in_world = 0;                   // a moving node at the origin, for whoever is bent by joints and has no place of their own
    bool rains = false;
    uint32_t mistake = 0;

    std::vector<glm::mat4> add_joints(Coming& who);
    void add_body(const PersonLine& line, const Coming& who, const std::vector<glm::mat4>& worlds);
    void add_thing(const PersonLine& line, const Coming& who, const Found& thing, const std::vector<glm::mat4>& worlds);
    uint32_t add_mesh(const PersonLine& line, const MeshRange& source, Taken& from, const auto& add_vertices);
};

// book-begin: people-join
// Joints of their own, and a skin that hangs on them. Returns where these joints are when the clock starts, by their numbers in the scene: the
// vertices must be somewhere before they are first bent.
std::vector<glm::mat4> Joining::add_joints(Coming& who)
{
    AnimationData& a = data.animation;
    const Skeleton& s = people.skeletons[who.skeleton];
    who.person.first_node = static_cast<uint32_t>(a.nodes.size());
    for (uint32_t j = 0; j < s.count; ++j) {
        MovingNode n = people.moves.nodes[s.first + j];
        if (n.parent != kNoNode) n.parent = n.parent - s.first + who.person.first_node;
        // Every joint gets a pose: legs may stretch a little.
        n.pose = static_cast<uint32_t>(a.rest.size());
        n.fixed = glm::mat4(1.0f);
        a.rest.push_back(s.rest[j]);
        a.nodes.push_back(n);
        a.names.push_back(people.moves.names[s.first + j]);
    }
    people.persons.push_back(std::move(who.person));
    const Person& person = people.persons.back();

    SkinData own = taken[who.body.cast].cast.skins[who.body.node->skin];
    const uint32_t hangs_on = mistake == kBreakOneForAll ? people.persons[0].first_node : person.first_node;
    for (uint32_t& joint : own.joints) joint = first_node[who.body.cast] + joint - s.first + hangs_on;
    data.skins.push_back(std::move(own));

    std::vector<NodePose> poses = a.rest;
    std::vector<glm::mat4> worlds(a.nodes.size());
    person_poses(people, person, a.nodes, 0, poses);
    for (uint32_t i = person.first_node; i < person.first_node + s.count; ++i) {
        worlds[i] = (a.nodes[i].parent == kNoNode ? glm::mat4(1.0f) : worlds[a.nodes[i].parent]) * pose_matrix(poses[a.nodes[i].pose]);
    }
    return worlds;
}

// A mesh of a cast becomes one of the scene, for this person alone. add_vertices(p, number, first_vertex) appends the vertices of one
// primitive, which has this number and these vertices in the cast, and corrects the bounds of `p` if they are elsewhere now.
uint32_t Joining::add_mesh(const PersonLine& line, const MeshRange& source, Taken& from, const auto& add_vertices)
{
    const bool dry = line.carries.starts_with("umbrella");
    const MeshRange range{static_cast<uint32_t>(data.primitives.size()), source.primitive_count};
    for (uint32_t i = 0; i < source.primitive_count; ++i) {
        const uint32_t number = source.first_primitive + i;
        Primitive p = from.cast.primitives[number];
        const uint32_t first_vertex = p.first_vertex;
        p.material = from.material(p.material, line, dry, rains && line.drenched && !dry);
        p.first_index = from.indices(p);
        p.first_vertex = static_cast<uint32_t>(data.vertices.size());
        add_vertices(p, number, first_vertex);
        data.primitives.push_back(p);
    }
    data.meshes.push_back(range);
    return static_cast<uint32_t>(data.meshes.size() - 1);
}

// The body, bent as its joints are at the start.
void Joining::add_body(const PersonLine& line, const Coming& who, const std::vector<glm::mat4>& worlds)
{
    const ModelData& cast = taken[who.body.cast].cast;
    const auto skin_number = static_cast<uint32_t>(data.skins.size() - 1);
    const SkinData& skin = data.skins.back();
    std::vector<JointMatrix> now;
    for (size_t j = 0; j < skin.joints.size(); ++j) now.push_back(joint_matrix(worlds[skin.joints[j]], skin.inverse_bind[j]));
    const uint32_t number = add_mesh(line, cast.meshes[who.body.node->mesh], taken[who.body.cast], [&](Primitive& p, uint32_t in_cast, uint32_t) {
        const auto part = std::ranges::find(cast.skinned, in_cast, &SkinnedPart::primitive);
        data.skinned.push_back({static_cast<uint32_t>(data.primitives.size()), skin_number, static_cast<uint32_t>(data.rest.size()), 1.0f});
        for (uint32_t v = 0; v < p.vertex_count; ++v) {
            const ModelVertex& rest = cast.rest[part->first_rest + v];
            const SkinWeights& w = cast.weights[part->first_rest + v];
            data.rest.push_back(rest);
            data.weights.push_back(w);
            const ModelVertex there = skin_vertex(rest, w, now, 1.0f);
            data.vertices.push_back(there);
            p.min = v == 0 ? there.position : glm::min(p.min, there.position);
            p.max = v == 0 ? there.position : glm::max(p.max, there.position);
        }
    });
    data.nodes.push_back({.mesh = number, .moving = in_world, .skin = skin_number, .travels = true, .name = line.name});
}

// What they carry: it hangs on the hand, in whose coordinates the cast's file has it, and is not bent.
void Joining::add_thing(const PersonLine& line, const Coming& who, const Found& thing, const std::vector<glm::mat4>& worlds)
{
    AnimationData& a = data.animation;
    const Skeleton& s = people.skeletons[who.skeleton];
    uint32_t hand = 0;
    while (hand < s.count && people.moves.names[s.first + hand] != line.hand) ++hand;
    const uint32_t above = people.persons.back().first_node + hand;
    const auto moving = static_cast<uint32_t>(a.nodes.size());
    a.nodes.push_back({.parent = above, .fixed = thing.node->world});
    a.names.push_back(line.carries);
    Taken& from = taken[thing.cast];
    const uint32_t number = add_mesh(line, from.cast.meshes[thing.node->mesh], from, [&](Primitive& p, uint32_t, uint32_t first_vertex) {
        const auto first = from.cast.vertices.begin() + first_vertex;
        data.vertices.insert(data.vertices.end(), first, first + p.vertex_count);
    });
    data.nodes.push_back({.mesh = number, .world = worlds[above] * thing.node->world, .moving = moving, .travels = true, .name = line.name + " " + line.carries});
}
// book-end: people-join

}   // namespace

bool people_join(ModelData& data, const PeopleRead& read, bool rains, uint32_t mistake)
{
    if (read.damaged || read.casts.empty()) return !read.damaged;
    const std::vector<ModelData>& casts = read.casts;
    const std::shared_ptr<People>& people = read.people;
    AnimationData& a = data.animation;
    if (a.names.size() < a.nodes.size()) a.names.resize(a.nodes.size());
    Joining joining = {.data = data, .people = *people, .in_world = static_cast<uint32_t>(a.nodes.size()), .rains = rains, .mistake = mistake};
    a.nodes.push_back({});
    a.names.emplace_back();
    std::vector<uint32_t>& first_node = joining.first_node;
    first_node = {0};
    for (const ModelData& cast : casts) {
        joining.taken.push_back({cast, data, {}});
        first_node.push_back(first_node.back() + static_cast<uint32_t>(cast.animation.nodes.size()));
    }

    // Who has a body, and what they will do: that takes a while, and nobody has to wait for anybody else.
    std::vector<Coming> all(read.lines.people.size());
    const auto stays_home = [&](size_t n) { return !read.lines.people[n].comes[rains] && mistake != kBreakAllWeathers; };
    share_work(static_cast<uint32_t>(all.size()), work_threads(), [&](uint32_t n) {
        if (stays_home(n)) return;
        Coming& c = all[n];
        c.line = line_today(read.lines.people[n], rains);
        PersonLine& line = c.line;
        c.body = find(casts, line.body);
        c.unknown = !c.body.node;
        if (!c.body.node || c.body.node->skin == kNoSkin) return;
        // Something that the cast does not have is left at home.
        if (!line.carries.empty()) c.thing = find(casts, line.carries);
        if (!line.carries.empty() && !c.thing.node) line.carries.clear(), line.held.clear();
        const std::vector<uint32_t>& joints = casts[c.body.cast].skins[c.body.node->skin].joints;
        const std::vector<Skeleton>& s = people->skeletons;
        const auto ours = [&](uint32_t joint) { return first_node[c.body.cast] + joint - s[c.skeleton].first < s[c.skeleton].count; };     // below the first: a very large number
        while (c.skeleton < s.size() && !ours(joints[0])) ++c.skeleton;
        c.person.number = n;
        if (c.skeleton < s.size() && !std::ranges::all_of(joints, ours)) c.problem = "its body hangs on joints that are not its own";
        else if (c.skeleton < s.size() && !not_learnt(s[c.skeleton], line).empty()) c.unknown = true;
        else c.problem = person_plan(*people, line, c.skeleton, c.person, mistake);
    });

    uint32_t left_out = 0, unknown = 0;
    size_t joints = 0;
    for (size_t n = 0; n < all.size(); ++n) {
        if (stays_home(n)) continue;
        Coming& who = all[n];
        const PersonLine& line = who.line;
        const Found& thing = who.thing;
        unknown += who.unknown;
        if (who.unknown || !who.body.node || who.body.node->skin == kNoSkin) {
            ++left_out;
            continue;
        }
        if (who.problem.empty() && thing.node && thing.node->skin != kNoSkin) who.problem = "'" + line.carries + "' is somebody, not a thing";
        if (!who.problem.empty()) {
            log_warn("'{}' stays away: {}", line.name, who.problem);
            ++left_out;
            continue;
        }
        joints += people->skeletons[who.skeleton].count;
        const std::vector<glm::mat4> worlds = joining.add_joints(who);
        joining.add_body(line, who, worlds);
        if (thing.node) joining.add_thing(line, who, thing, worlds);
    }
    // If a cast is missing altogether, people_read has said so already.
    if (unknown > 0 && casts.size() >= read.lines.casts.size()) log_info("{} of {} people are not in this cast: it is older than people.txt. To get them, once: cmake -P scripts/fetch-people.cmake", unknown, all.size());
    if (people->persons.empty()) {
        a.nodes.pop_back();
        a.names.pop_back();
        return left_out == 0;
    }
    log_info("{} people in the streets, {} joints; {} stay away", people->persons.size(), joints, left_out);
    a.people = people;
    model_moving_last(data);
    return true;
}

PeopleRead people_read(const std::filesystem::path& model, const PictureSettings& pictures)
{
    PeopleRead read;
    const std::filesystem::path file = model.parent_path() / "people.txt";
    std::error_code error;
    if (model.empty() || !std::filesystem::is_regular_file(file, error)) return read;
    std::vector<uint8_t> bytes;
    uint32_t line = 0;
    if (!read_file(file, bytes) || !parse_people({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, read.lines, line)) {
        log_warn("nobody is in the streets: line {} of '{}' is none that base/people.h knows", line, path_text(file));
        read.damaged = true;
        return read;
    }
    for (const std::string& name : read.lines.casts) {
        // From the assets folder, which is somewhere above the model.
        std::filesystem::path found;
        for (std::filesystem::path up = std::filesystem::absolute(model, error).parent_path(); found.empty() && up.has_relative_path(); up = up.parent_path()) {
            if (std::filesystem::is_regular_file(up / name, error)) found = up / name;
        }
        if (found.empty()) {
            log_info("'{}' has not been fetched, so whoever is in it stays away. To get them, once: cmake -P scripts/fetch-people.cmake", name);
            continue;
        }
        if (!model_load(found, read.casts.emplace_back(), pictures, kEveryAnimation)) {
            read.damaged = true;
            return read;
        }
    }
    if (read.casts.empty()) return read;
    people_know(read);
    if (const PeopleLines& lines = read.lines; !lines.ground.empty() && !free_ground_read(model.parent_path() / lines.ground, lines.ground_corner, lines.ground_square, read.people->ground)) {
        log_warn("nobody can go round anybody: '{}', which people.txt names, cannot be read", lines.ground);
    }
    return read;
}

bool people_of_model(const std::filesystem::path& model, ModelData& data, const PictureSettings& pictures, bool rains, uint32_t mistake)
{
    return people_join(data, people_read(model, pictures), rains, mistake);
}
