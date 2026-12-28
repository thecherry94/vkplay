// Writes a glTF file: materials, meshes, objects, one .bin beside it. For the
// programs that generate our scenes. Several files may share their beginning:
// what is added after next_file() is only in the files that follow.
#pragma once

#include "mesh_builder.h"

#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

struct Material {
    const char* name;
    glm::vec3 color = glm::vec3(1);
    float roughness = 1, metallic = 0;
    const char *base = nullptr, *normal = nullptr, *orm = nullptr;
    float normal_scale = 1;
    glm::vec3 emissive = glm::vec3(0);  // factor times strength
    const char* light = nullptr;        // emissive picture
    bool both_sides = false, holes = false;
    float pane = 0;                     // thin glass: its index of refraction; color is the tint
    float clear = 0;                    // a closed body that bends light, solid glass or water: likewise; color is what one centimetre of it leaves
    bool sheltered = false;             // rain does not get to it, wherever it goes
    float leaf = 0;                     // of the light that gets into it, this share comes out on the far side,
    glm::vec3 leaf_tint = glm::vec3(1); //   in its colour times this
    bool bare = false;                  // it has no skin that mirrors
};
// Cloth or paper so thin that this share of the light comes out on the far side. Seen from the side of the light it
// stays as it was given: its colour is raised by what gets away, as far as cloth can be that white.
Material thin(Material cloth, float share);

struct Part {
    std::string material;
    MeshData mesh;
};

// How one object turns: at each key of its animation a rotation, and how fast
// it changes there (per second). In between a cubic spline; without slopes straight
// from one to the next. A single value: it is turned like that all the time.
struct Turning {
    int node;
    std::vector<glm::quat> values, slopes;
};
// The same for its place.
struct Shifting {
    int node;
    std::vector<glm::vec3> values, slopes;
};

// A joint of a skin: a node, and where it was when the mesh was made around it.
struct Joint {
    int node;
    glm::mat4 bind;
};
// Where a mesh leaves streaks on the wall behind it, which looks along its +Z (MeshMark in base/model_data.h): the middle of the edge that
// water runs off, half its width, how far down at most, and 1 for rust.
struct Streak {
    glm::vec3 at;
    float half_wide, length, rust = 0;
};
// How used a material looks, each 0 to 1 (base/ages.h): dirt; how much of its colour the weather has taken; how readily it rusts.
struct Years {
    float age, pale, rust = 0;
};
// On which joints of its skin a vertex hangs; the weights add up to 1.
struct Hold {
    glm::ivec4 joints = glm::ivec4(0);
    glm::vec4 weights = {1, 0, 0, 0};
};

// Part of a mesh that joints bend, if each vertex already knows what it hangs on.
struct BentPart {
    std::string material;
    MeshData mesh;
    std::vector<Hold> holds;
};

// One of many places of a mesh: see base/model_places.h for the slope and the lean.
struct Place {
    glm::vec3 at;
    glm::quat turn = glm::quat(1, 0, 0, 0);
    glm::vec3 scale = glm::vec3(1);
    glm::vec2 slope = {}, lean = {};
};

struct ModelFile {
    // In the first file, where nothing moves, every object stands by itself.
    // Those that follow say what hangs from what.
    struct Node {
        std::string still, moving;       // its members in the first file (empty: not there) and in the others
        int above = -1;                  // in the others: what it hangs from
        glm::mat4 at = glm::mat4(1);
        size_t since = 0;                // the first file that has it
    };
    std::vector<Node> nodes;
    std::vector<std::vector<uint8_t>> bins = {{}};   // one beside each file
    std::string views, accessors, meshes, materials, images, textures, skins, animations;
    int view_count = 0, accessor_count = 0, mesh_count = 0, node_count = 0, material_count = 0, image_count = 0, skin_count = 0, animation_count = 0;
    std::map<std::string, int> material_index, image_index;
    bool moves_from_the_start = false;       // set before anything is added: the first file has joints and movements as well
    size_t triangles_stored = 0, triangles_shown = 0;
    std::vector<size_t> mesh_triangles;
    std::set<std::string> smooth_materials;
    bool has_panes = false, has_clear = false, has_places = false, has_leaves = false;
    // How much of a material water gets into, 0 to 1, by name; once there is any, the others say 0
    // ("extras": {"porosity": x}, model_data.h). Empty: nothing is said.
    std::map<std::string, float> porosity;
    std::map<std::string, float> grain;      // likewise the size of stones that stick out of water, or of the drops on what is not porous, in metres
    std::map<std::string, Years> years;      // by name; without a word things look new
    // Which way a picture runs along +U (xyz) and on which side +V is (w, 1 or -1), for materials with a normal map whose pictures are laid on in a way that is known. Without it whoever reads the file
    // has to find out, triangle by triangle, and for a large part that is what everybody waits for.
    std::map<std::string, std::function<glm::vec4(const Vertex&)>> tangents;
    std::set<std::string> stone;             // bare rock, whose pictures are laid on from three sides ("extras": {"stone": 1})
    std::set<std::string> soft;              // materials that a body goes through ("extras": {"soft": 1}): leaves, cloth that hangs

    void material(const Material& m);
    // Parts of the same material become one. Returns the mesh's number.
    // `hold`: for a mesh that joints bend, asked for each corner's place.
    int mesh(const std::string& name, const std::vector<Part>& parts, const std::function<Hold(glm::vec3)>& hold = nullptr);
    int bent_mesh(const std::string& name, const std::vector<BentPart>& parts);
    // The same mesh with one material instead of another. Its corners are stored once.
    int repainted(const std::string& name, int mesh_number, const std::string& from, const std::string& to);
    // Several meshes as one, each with its corners where they were. All must have been made here.
    int combined(const std::string& name, const std::vector<int>& of);
    // `at` is its place in the world, also if it hangs from another node, `above`.
    void node(const std::string& name, int mesh_number, const glm::mat4& at = glm::mat4(1), int above = -1);
    // The mesh in all these places, as one node. sways: how far they give way to the wind (NodeData::sways).
    void many(const std::string& name, int mesh_number, const std::vector<Place>& places, float sways = 0);
    // Wind bends this mesh as well: 1 like grass, 2 like a tree, whose leaves begin with the end of their stalk and their tip, 3 like a conifer (Windy in base/model_data.h).
    void bends_in_wind(int mesh_number, int how);
    // Once for each mesh at most, and not for one that bends in the wind.
    void leaves_streaks(int mesh_number, const std::vector<Streak>& streaks);
    // The same for something that an animation may turn; `at` must not stretch it. Returns its number.
    int node_that_moves(const std::string& name, int mesh_number, const glm::mat4& at, int above = -1);
    // Only a point to hang others from, which an animation may turn. The first file does not have it.
    int pivot(const std::string& name, const glm::mat4& at, int above = -1);
    // A skeleton, and a mesh bent by it; its place is where the joints are.
    int skin(const std::vector<Joint>& joints);
    void bent_node(const std::string& name, int mesh_number, int skin_number);
    // Starts again after the last of `times` (seconds). All animations play at once. Not in the first file.
    void animation(const std::string& name, const std::vector<float>& times, const std::vector<Turning>& things, const std::vector<Shifting>& shifts = {});
    void object(const std::string& name, const std::vector<Part>& parts, const glm::mat4& at = glm::mat4(1));
    // From here on everything goes into another file, <name><suffix>, which has
    // all that came before as well and shares the .bin files with it.
    void next_file(const std::string& suffix);
    // <dir>/<name>.gltf and <name>.bin and those of next_file; `generator`:
    // the program, for the files' headers.
    bool write(const std::filesystem::path& dir, const std::string& name, const std::string& generator) const;
    // Only the last file, into a folder of its own. What it shares with the others stays in `shared`, a way there from `dir` that ends with a slash.
    bool write_last(const std::filesystem::path& dir, const std::string& shared, const std::string& name, const std::string& generator) const;

    // Goes on where a file of ours ends. Everything in it comes first and keeps its number, so nothing of it has
    // to be understood, only counted. Call it before anything is added; materials that are known by name already
    // take the number they have there. `shared`: the way to its folder from that of the new file, with a slash
    // at the end. `without`: objects of these names stay, but show nothing.
    bool begin_with(const std::filesystem::path& gltf, const std::string& shared, const std::set<std::string>& without = {});
    std::map<std::string, std::vector<int>> earlier_meshes;     // the numbers of its meshes, by name
    std::string pictures_from;      // the way to the folder with "textures" for pictures added from now on; ends with a slash, empty: beside the file
    // What began with another file: <dir>/<name>.gltf, and <name>.bin with only what is new; above 9 MB also <name>_2.bin and so on.
    bool write_after(const std::filesystem::path& dir, const std::string& name, const std::string& generator) const;

private:
    // What begin_with() found that has no list of its own above.
    struct Earlier {
        std::string roots, nodes, buffers;
        int node_count = 0, buffer_count = 0;
    } earlier;
    std::vector<std::string> mesh_texts;   // of the meshes made here
    // How far each of the lists went when a file was complete.
    struct End {
        std::string suffix;
        size_t views, accessors, meshes, materials, images, textures, skins, animations;
    };
    std::vector<End> ends;
    std::string suffix;                 // of the file being filled
    End end() const { return {suffix, views.size(), accessors.size(), meshes.size(), materials.size(), images.size(), textures.size(), skins.size(), animations.size()}; }
    int keys_accessor(const std::vector<float>& numbers, const char* type, size_t count, const std::string& extra = "");
    std::string json(const std::string& name, const std::string& generator, size_t file, const std::vector<End>& all, const std::string& shared = "") const;
    std::string primitive(const std::string& material_name, const MeshData& mesh, const std::vector<Hold>& holds);
    glm::mat4 below(int above, const glm::mat4& at) const;   // a place in the world, seen from `above`
    int view(const void* data, size_t size, int stride = 0);
    int accessor(int v, size_t count, const char* type, int component, const std::string& extra = "");
    int texture(const char* name);
    void extra_for_mesh(int mesh_number, const std::string& text);
    std::string extensions() const;        // that are used, but need not be known to read the file
};
