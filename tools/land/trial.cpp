// Before anything was decided: the same plants in different forms, so that the card can say what each costs.
//
//   leaves <form>    25 lime trees of the same shape, 11 metres apart, as
//       six      leaves of six triangles, each tree in one piece
//       two      leaves of two triangles, as large
//       card     a picture with holes for each shoot, two triangles
//       boughs   as six, but each bough is an object of its own, as if it moved by itself
//       few      a quarter of the leaves, each four times as large, two triangles
//       bends    as six, but the tree in the middle is bent by its boughs, and its structure refitted, in each frame
//   meadow <form>    60 by 60 metres of tall grass, 11 kinds of squares, as
//       1 2 4 8  squares of that many metres
//       thin     squares of 2 m; a third of the blades, wider
//       one      squares of 2 m, blades of two pieces
//   Any of them with "+sways" at its end: every object turns by two degrees and back, each at its own time. That says what it costs if everything moves by its matrix.
#include "land.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>

namespace land {

bool write_card(const std::filesystem::path& out, const MeshData& shoot, vec2 low, vec2 high);

namespace {

// The boughs of a tree: what hangs on the first wood thinner than `thin`. 0: the trunk and the thick wood.
std::vector<int> bough_of(const Tree& t, float thin, int& count)
{
    std::vector<int> bough(t.nodes.size(), 0);
    count = 1;
    for (size_t n = 1; n < t.nodes.size(); ++n) {
        const int above = bough[static_cast<size_t>(t.below[n])];
        bough[n] = above > 0 ? above : t.radius[n] < thin ? count++ : 0;
    }
    return bough;
}

}   // namespace

// A piece of the land that is small enough for tests: twelve by twelve metres of thin meadow, a bush that stands alone and is bent by itself, three birches that share
// one bent mesh, two oaks that only lean, and a stone that does neither.
bool write_patch(const std::filesystem::path& dir)
{
    ModelFile& f = file();
    Rng rng(31);
    f.object("ground", {{"soil", finish(sheet(16, 16, [](float u, float v) { return vec3(60 * u - 30, 0, 30 - 60 * v); }, [](float u, float v) { return vec2(u, v) * 30.0f; }))}});
    std::vector<int> squares;
    for (int i = 0; i < 4; ++i) {
        std::vector<Part> parts;
        sward(parts, i % 2 ? Sward::Tall : Sward::Flowers, 1, 700 + static_cast<uint64_t>(i), 0.22f, Look::Near);
        squares.push_back(f.mesh("meadow", parts));
        f.bends_in_wind(squares.back(), 1);
    }
    for (int i = 0; i < 144; ++i) {
        stand("meadow", squares[rng.next() % 4], {.at = {static_cast<float>(i % 12) - 5.5f, 0, static_cast<float>(i / 12) - 5.5f}, .turn = turned(90.0f * static_cast<float>(rng.next() % 4)), .lean = {0.05f, 0}}, 0.85f);
    }
    const auto tree = [&](const TreeKind& kind, int detail, bool bends, std::vector<vec3> places, float size) {
        const int mesh = f.mesh(kind.name, tree_parts(grow(kind, 1), kDetails[detail]));
        if (bends) f.bends_in_wind(mesh, 2);
        for (const vec3 at : places) stand(kind.name, mesh, {.at = at, .turn = turned(rng.in(0, 360)), .scale = vec3(size)}, 0.1f);
    };
    tree(kBush, 1, true, {{3, 0, -1}}, 0.8f);
    tree(kBirch, 2, true, {{-7, 0, -9}, {0, 0, -11}, {8, 0, -8}}, 0.5f);
    tree(kOak, 3, false, {{-14, 0, -15}, {13, 0, -16}}, 0.6f);
    f.object("stone", {{"soil", rounded_box({0.8f, 0.5f, 0.6f}, 0.05f, {1.0f})}}, at(-2, 0.25f, 1));
    all_stand();
    if (!f.write(dir, "patch", "make_land")) return false;
    // Two cats beside the meadow (--set people=1): things with joints and things in the wind, in one scene.
    std::ofstream(dir / "people.txt", std::ios::binary) << "cast assets/models/cat/cat.gltf        # looked for in all folders above this one: tests make this scene inside the checkout\n"
                                                           "person walks cat\n  round 7.4 0 3.6  7.4 0 1.0  8.2 0 0.2  9.2 0 0.2  10.0 0 1.0  10.0 0 3.6  9.2 0 4.4  8.2 0 4.4\n"
                                                           "person sits cat\n  from 8.6 0 2.4 200\n  stands sit_look sit_wash\n";
    return std::filesystem::exists(dir / "people.txt");
}

bool write_trial(const std::string& whole_form, const std::filesystem::path& dir)
{
    ModelFile& f = file();
    const bool sways = whole_form.ends_with("+sways"), bends = whole_form == "leaves bends";
    const std::string form = whole_form.substr(0, whole_form.size() - (sways ? 6 : 0));
    const std::vector<float> times = {0, 1, 2, 3, 4};
    std::vector<Turning> turnings;
    const auto place = [&](const char* name, int mesh, const mat4& at) {
        if (!sways) return f.node(name, mesh, at);
        Turning t{f.node_that_moves(name, mesh, at), {}, std::vector<glm::quat>(times.size(), glm::quat(0, 0, 0, 0))};
        for (float time : times) t.values.push_back(glm::normalize(glm::angleAxis(0.035f * std::sin(time * kPi / 2 + at[3].x * 0.3f), vec3(0, 0, 1)) * glm::quat_cast(glm::mat3(at))));
        turnings.push_back(t);
    };
    const bool grass = form.starts_with("meadow ");
    f.object("ground", {{"soil", finish(sheet(16, 16, [](float u, float v) { return vec3(200 * u - 100, 0, 100 - 200 * v); }, [](float u, float v) { return vec2(u, v) * 100.0f; }))}});
    if (sways || bends) f.next_file("_moving");
    Rng rng(11);
    if (grass) {
        const std::string what = form.substr(7);
        const float size = what == "1" ? 1.0f : what == "4" ? 4.0f : what == "8" ? 8.0f : 2.0f, wide = 60;
        std::vector<int> squares;
        const int kinds = size < 4 ? 11 : 5;
        for (int i = 0; i < kinds; ++i) {
            std::vector<Part> parts;
            sward(parts, i % 3 == 2 ? Sward::Flowers : Sward::Tall, size, 100 + static_cast<uint64_t>(i), what == "thin" ? 0.33f : 1, what == "one" ? Look::Far : Look::Near);
            squares.push_back(f.mesh("square", parts));
        }
        for (float z = size / 2; z < wide; z += size) {
            for (float x = size / 2; x < wide; x += size) {
                place("meadow", squares[rng.next() % squares.size()], at(x - wide / 2, 0, z - wide / 2) * turn_y(90.0f * static_cast<float>(rng.next() % 4)));
            }
        }
    } else {
        const std::string what = form.substr(7);
        const Tree tree = grow(kLime, 1);
        const Detail detail = {.folded = what == "six" || what == "boughs" || what == "bends", .share = what == "few" ? 0.25f : 1.0f};
        std::printf("%zu pieces of wood, %zu shoots, %zu leaves\n", tree.nodes.size(), tree.shoots.size(), tree.shoots.size() * static_cast<size_t>(tree.kind.per_shoot));
        std::vector<int> pieces;
        std::vector<BentPart> bent;             // of the tree in the middle
        std::vector<Joint> joints;
        if (what == "boughs" || what == "bends") {
            int count = 0;
            float thin = 0.035f;
            std::vector<int> bough = bough_of(tree, thin, count);
            while (what == "bends" && count > 250) bough = bough_of(tree, thin *= 1.1f, count);       // a joint's number has 8 bits
            std::vector<Tree> alone(static_cast<size_t>(count));
            // Shoots stand at nodes; that says to which bough each belongs.
            std::map<std::tuple<float, float, float>, int> at_node;
            for (size_t n = 0; n < tree.nodes.size(); ++n) at_node[{tree.nodes[n].x, tree.nodes[n].y, tree.nodes[n].z}] = bough[n];
            for (Tree& a : alone) a.kind = tree.kind;
            for (const Shoot& s : tree.shoots) alone[static_cast<size_t>(at_node[{s.at[3].x, s.at[3].y, s.at[3].z}])].shoots.push_back(s);
            for (int b = 0; b < count; ++b) {
                std::vector<int> number(tree.nodes.size(), -1);
                Tree& a = alone[static_cast<size_t>(b)];
                for (size_t n = 0; n < tree.nodes.size(); ++n) {
                    if (bough[n] != b) continue;
                    const int below = tree.below[n];
                    if (b > 0 && a.nodes.empty()) number[static_cast<size_t>(below)] = 0, a.nodes.push_back(tree.nodes[static_cast<size_t>(below)]), a.below.push_back(-1), a.radius.push_back(tree.radius[n]);
                    number[n] = static_cast<int>(a.nodes.size());
                    a.nodes.push_back(tree.nodes[n]), a.below.push_back(below < 0 ? -1 : number[static_cast<size_t>(below)]), a.radius.push_back(tree.radius[n]);
                }
                std::vector<Part> parts = {{"bark", wood(a, detail)}, {"leaves", foliage(a, detail)}};
                std::erase_if(parts, [](const Part& p) { return p.mesh.indices.empty(); });
                if (what == "boughs" && !parts.empty()) pieces.push_back(f.mesh("bough", parts));
                if (what == "boughs") continue;
                const mat4 base = at(a.nodes[0].x, a.nodes[0].y, a.nodes[0].z);
                Turning t{f.pivot("bough", base), {}, std::vector<glm::quat>(times.size(), glm::quat(0, 0, 0, 0))};
                for (float time : times) t.values.push_back(glm::angleAxis(b == 0 ? 0.0f : 0.035f * std::sin(time * kPi / 2 + a.nodes[0].x), vec3(0, 0, 1)));
                turnings.push_back(t);
                joints.push_back({t.node, base});
                for (const Part& p : parts) bent.push_back({p.material, p.mesh, std::vector<Hold>(p.mesh.vertices.size(), Hold{.joints = glm::ivec4(b, 0, 0, 0)})});
            }
            std::printf("%d boughs\n", count);
        }
        if (what != "boughs") {
            std::vector<Part> parts = {{"bark", wood(tree, detail)}};
            if (what == "card") {
                const MeshData shoot = shoot_mesh(tree.kind, 3, 0, {}, 7);
                vec2 low(1e9f), high(-1e9f);
                for (const Vertex& v : shoot.vertices) low = glm::min(low, vec2(v.position.x, v.position.z)), high = glm::max(high, vec2(v.position.x, v.position.z));
                if (!write_card(dir / "textures", shoot, low, high)) return false;
                MeshData card, all;
                card.vertices = {{{low.x, 0, low.y}, {0, 1, 0}, {0, 0}}, {{high.x, -0.05f, low.y}, {0, 1, 0}, {1, 0}}, {{high.x, -0.05f, high.y}, {0, 1, 0}, {1, 1}}, {{low.x, 0, high.y}, {0, 1, 0}, {0, 1}}};
                card.indices = {0, 2, 1, 0, 3, 2};
                for (const Shoot& s : tree.shoots) append(all, moved(card, s.at));
                f.material({.name = "shoot card", .roughness = 0.46f, .base = "land_shoot.png", .both_sides = true, .holes = true, .sheltered = true});
                parts.push_back({"shoot card", all});
            } else {
                parts.push_back({"leaves", foliage(tree, detail)});
            }
            pieces.push_back(f.mesh("tree", parts));
        }
        for (int i = 0; i < 25; ++i) {
            const mat4 stands = at(11.0f * static_cast<float>(i % 5 - 2), 0, 11.0f * static_cast<float>(i / 5 - 2)) * turn_y(rng.in(0, 360));
            if (what == "bends") {
                if (i == 12) f.bent_node("tree that bends", f.bent_mesh("tree that bends", bent), f.skin(joints));
                else f.node("tree", pieces[0], stands);
                continue;
            }
            for (int piece : pieces) place("tree", piece, stands);
        }
    }
    if (!turnings.empty()) f.animation("wind", times, turnings);
    std::printf("%zu triangles stored, %zu shown, %d meshes, %d objects\n", f.triangles_stored, f.triangles_shown, f.mesh_count, f.node_count);
    return f.write(dir, "trial", "make_land");
}

}   // namespace land
