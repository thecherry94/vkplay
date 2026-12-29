// A 3D scene in ordinary memory, read from a glTF 2.0 file. No GPU involved.
#pragma once

#include "base/animation.h"
#include "base/skin.h"
#include "base/texture_bake.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <vector>

// Texture coordinates sit in the gaps so that the shader can read this as
// three float4.
struct ModelVertex {
    glm::vec3 position;
    float u;
    glm::vec3 normal;
    float v;
    glm::vec4 tangent;   // xyz: direction of growing u; w: +1 or -1, side of the bitangent
};

struct SamplerDesc {
    enum class Wrap : uint8_t { Repeat, Mirror, Clamp };
    Wrap u = Wrap::Repeat, v = Wrap::Repeat;
    bool nearest = false;   // hard pixels when magnified
    bool operator==(const SamplerDesc&) const = default;
};

struct TextureData {
    static constexpr uint32_t kNotThere = UINT32_MAX;
    std::vector<uint8_t> rgba;   // top row first; empty if `baked` is there
    uint32_t width = 0, height = 0;
    bool srgb = false;           // colours yes; normals, roughness and the like no
    SamplerDesc sampler;
    TextureRole role;            // what the materials read from it
    TextureImage baked;          // ready for the GPU, if model_load was asked for that
    std::string cached;          // the name of its file in the cache, if there is one (texture_cache.h)
    uint32_t there = kNotThere;  // it is on the card already, under this number of the texture table: then `baked` is empty (PictureSettings::known)
    uint8_t coarse = 0;          // `baked` begins with this level: the finer ones are fetched while one walks (texture_stream.h). width and height are those of level 0
};

constexpr float kMostRefraction = 3.9f;      // diamond has 2.4
// The defaults are glTF's for a primitive without a material.
struct MaterialData {
    glm::vec4 base_color = glm::vec4(1.0f);   // linear
    glm::vec3 emissive = glm::vec3(0.0f);     // linear, may exceed 1
    float metallic = 1.0f, roughness = 1.0f;
    float normal_scale = 1.0f, occlusion_strength = 1.0f;
    // For rain, "extras": {"porosity": x, "grain": y}: how much of it water gets into, 0 to 1, otherwise a
    // guess; and the size in metres of stones that stick out of a film of water, too fine for its textures;
    // of what is not porous, the size of the largest drops on it (0: 15 mm).
    float porosity = 0.0f, grain = 0.0f;
    // "extras": {"stone": 1}: bare rock, whose pictures are laid on from three sides instead of by texture coordinates (traced.slang). Only view rays do so; for them it is told by `grain`, so such a scene has no rain.
    bool stone = false;
    // How used it looks, "extras": {"age": x, "pale": y, "rust": z}, each 0 to 1: dirt that sticks to it, how much of its colour the weather has
    // taken, and how readily it rusts where its paint is off (ages.h). Without a word: as new.
    float age = 0.0f, pale = 0.0f, rust = 0.0f;
    bool sheltered = false;                   // "sheltered": 1: rain never gets to it, wherever it goes: a face under a hood
    bool soft = false;                        // "soft": 1: a body goes through (walker.h): leaves, a curtain; without a word, whatever has holes
    bool alpha_mask = false;                  // pixels with alpha below the cutoff are holes
    float alpha_cutoff = 0.5f;
    bool double_sided = false;
    bool flickers = false;                    // its light changes while the program runs (particles.h)
    std::string name;                         // as the file has it, or empty
    float pane = 0.0f;                        // thin glass: its index of refraction, 1 to kMostRefraction; base_color is the tint. 0: anything else
    float clear = 0.0f;                       // a closed body that bends light, solid glass or water: likewise; base_color is what a centimetre of it leaves of the light
    float leaf = 0.0f;                        // of the light that gets into it, this share comes out on the far side (KHR_materials_diffuse_transmission)
    glm::vec3 leaf_tint = glm::vec3(1.0f);    //   in the base colour times this
    bool bare = false;                        // it has no skin that mirrors, whatever the angle (KHR_materials_specular, 0): a meadow far away
    int tex_base_color = -1, tex_metal_rough = -1, tex_normal = -1, tex_occlusion = -1, tex_emissive = -1;   // -1: none
    bool operator==(const MaterialData&) const = default;
};

// A run of triangles with one material. Indices count from first_vertex.
struct Primitive {
    uint32_t first_index = 0, index_count = 0;
    uint32_t first_vertex = 0, vertex_count = 0;
    uint32_t material = 0;
    glm::vec3 min = {}, max = {};   // bounds, before the instance's transform
    float rise = 0.0f;              // how far the smooth surface lies above its triangles over a good part of it, if they are too few for a round thing (coarse_rise in roundness.h)
};

struct Instance {
    uint32_t primitive = 0;
    glm::mat4 world = glm::mat4(1.0f);
    bool reserved = false;          // NodeData::reserved
};

// Pixels of clear bodies carry the number of their material in half a float (clear.slang), which is exact up to here.
constexpr uint32_t kMostClearMaterial = 1000;
// Those of leaves and of what is bare as well, below 0 and without a fraction.
constexpr uint32_t kMostLeafMaterial = 2046;

// The primitives one mesh of the file became. All of them are panes, or all clear bodies, or none is either:
// a mesh of the file with several kinds became as many, each placed by a node of its own.
// windy: what wind does to it ("extras": {"windy": 1}, 2 or 3 at the mesh, sway.h). Grass: a square of it leans and trembles, as a whole. All others are bent vertex by vertex: leaves of a Tree turn
// on their stalks; of a Conifer nothing does, its needles sit on twigs. Blades: grass as it was until 2026-12-26, each blade for itself (--set blades_bend=1).
enum class Windy : uint8_t { No, Grass, Blades, Tree, Conifer };
constexpr bool bends(Windy windy) { return windy >= Windy::Blades; }
struct MeshRange {
    uint32_t first_primitive = 0, primitive_count = 0;
    Windy windy = Windy::No;
    uint32_t first_mark = 0, mark_count = 0;       // in ModelData::marks
};
// Where a mesh leaves streaks on the wall behind it, which looks along the mesh's +Z: "extras": {"marks": [x, y, z, half_wide, length, rust, ...]}, six
// numbers for each. `at` is on the wall, in the middle of the edge that water runs off.
struct MeshMark {
    glm::vec3 at = {};
    float half_wide = 0.0f, length = 0.0f;  // metres
    float rust = 0.0f;                      // 0: dirt, 1: rust, as below a bolt
};
constexpr uint32_t kMostMeshMarks = 32;

constexpr float kMostSway = 2.0f;
// One placed mesh. Its instances are first_instance + 0 .. primitive_count - 1,
// in the order of the mesh's primitives.
struct NodeData {
    uint32_t mesh = 0, first_instance = 0;
    glm::mat4 world = glm::mat4(1.0f);     // before anything has moved
    uint32_t moving = kNoNode;               // its MovingNode in ModelData::animation, if it can move
    uint32_t skin = kNoSkin;                 // of ModelData::skins, if it is deformed; its mesh is then its own, in the world
    float sways = 0.0f;                      // how far it gives way to the wind, as "extras": {"sways": x} at its node; 1: like grass, 0: not at all
    bool travels = false;                    // it can move and leaves its place, instead of only swaying or turning there
    std::string name = {};                   // as in the file, or empty
    float body = 0.0f;                       // not 0: what glows of it is the body of a lamp of this radius among ModelData::lamps, which gives its light
    uint32_t reserved = 0;                   // not 0: an empty place, of the run of this number, counted from 1: nothing is there until somebody puts it there while the scene runs (comings.h). Its mesh is one that may come
};

constexpr float kLampRadius = 0.02f;
// Lamps of our scenes glow with 10 to 30, which their exposure is made for. Held against real ones, light of 1 a metre away stands for so many candela.
constexpr float kCandelaPerUnit = 13.0f;
constexpr size_t kMostFileLamps = 448;       // some of the 512 of free_lamps.h are left for others: a torch, a script
// A lamp without triangles, as KHR_lights_punctual has them. It becomes a FreeLamp (free_lamps.h), so it goes where its node goes. It shines along the node's -z.
struct LampData {
    glm::vec3 light = glm::vec3(0);          // a metre away, straight ahead, in our units (kCandelaPerUnit)
    float radius = kLampRadius;              // "extras": {"radius": metres} at the light; the extension knows points only
    float cone = 0.0f, edge = 0.0f;          // as in FreeLamp
    glm::mat4 world = glm::mat4(1.0f);       // before anything has moved
    uint32_t moving = kNoNode;               // its MovingNode in ModelData::animation, if it can move
    std::string name = {};
    bool body = false;                       // something that glows is on its node, or hangs on it
};
// A texture that is still to be compressed for the cache.
struct UncompressedTexture {
    uint32_t number = 0;                   // in ModelData::textures
    TextureFormat format = TextureFormat::Bc7;
    std::string key;                       // its name in the cache
};

// Of the tables on the card that hold meshes: how much of each something takes, or the first number of its own in each.
struct ArrivalRoom {
    uint32_t vertices = 0, attributes = 0;      // attributes: 32-bit words
    uint32_t indices = 0, triangles = 0, materials = 0;
    bool operator==(const ArrivalRoom&) const = default;
};

struct GrowthMap;                       // growth_map.h

struct ModelData {
    std::vector<ModelVertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<Primitive> primitives;
    std::vector<MaterialData> materials;   // the file's, the default one, then copies with a vertex colour in them
    std::vector<TextureData> textures;
    std::vector<Instance> instances;
    std::vector<MeshRange> meshes;         // may be empty ranges, or never placed
    std::vector<MeshMark> marks;           // of the meshes, for ages.h
    std::vector<NodeData> nodes;           // only nodes that show something; those that can move come last, and of those the deformed ones
    uint32_t swaying_instances = 0;        // how many of `instances` lean with the wind; they come just before those that move
    uint32_t moving_instances = 0;         // how many of `instances` can move; they are the last ones
    uint32_t travelling_instances = 0;     // how many of these leave their place; the last ones again
    AnimationData animation;               // empty if nothing moves
    std::vector<LampData> lamps;           // without triangles
    // Meshes that are deformed. Skins whose joints never move are not here:
    // their meshes are ordinary ones, in the shape the joints give them.
    std::vector<SkinData> skins;
    std::vector<SkinnedPart> skinned;
    std::vector<ModelVertex> rest;         // undeformed, for `skinned`
    std::vector<SkinWeights> weights;      // of each of these
    uint32_t zero_area_triangles = 0;      // kept, but useless; in the meshes, not counted per placement
    std::vector<UncompressedTexture> uncompressed;      // see PictureSettings::impatient
    ArrivalRoom room;                      // to be left free in the tables, for meshes that arrive while the scene runs (meshes.h)
    std::shared_ptr<const GrowthMap> growth;            // what grows on it, if somebody has asked (growing.h); its meshes stand nowhere else
};

// Textures that are on the card and stay there, by their names in the cache.
struct KnownTexture {
    uint32_t number = 0, width = 0, height = 0;     // number: in the texture table
    SamplerDesc sampler;                            // which goes with the number
};
using KnownTextures = std::map<std::string, KnownTexture, std::less<>>;

// What becomes of the pictures.
struct PictureSettings {
    bool bake = false;               // false: TextureData::rgba, as in the file; true: TextureData::baked
    bool compress = true;            // baked: block-compressed, otherwise 8-bit RGBA
    std::filesystem::path cache;     // folder that keeps baked textures; empty: none is kept
    // Somebody is waiting: what is not in the cache yet comes uncompressed, up to kMostUncompressed, and
    // ModelData::uncompressed says what is left to be done (texture_finisher.h).
    bool impatient = false;
    // Not 0: of what is in the cache only the levels up to this many texels a side (TextureData::coarse), except where there are holes: rays look for those in the finest one.
    uint32_t coarse = 0;
    const KnownTextures* known = nullptr;           // whoever needs one of these gets its number, and nothing is unpacked
};
constexpr uint64_t kMostUncompressed = uint64_t{1} << 30;      // bytes; it lies in the card's memory until the program ends

// Reads a .gltf or .glb file with everything it refers to. Triangles only.
// What a file leaves out is computed: normals, and tangents (MikkTSpace if
// there is a normal map, which may add vertices). Texture transforms, the
// choice of texture coordinates and colours that are the same for a whole
// primitive are worked into the vertices and materials. What we cannot show
// is left out with a warning, one per kind; if the file calls it required,
// or is missing or damaged, the reason is logged and the result is false.
// animation: plays only the one with this number in the file; without a number
// all play that do not get in each other's way, the first ones first.
constexpr uint32_t kAllAnimations = UINT32_MAX;
constexpr uint32_t kEveryAnimation = UINT32_MAX - 1;       // keeps all of them, also those that move the same node: to choose from (people.h)
bool model_load(const std::filesystem::path& file, ModelData& out, const PictureSettings& pictures = {}, uint32_t animation = kAllAnimations);

// Brings `nodes` into the order described there, and numbers the instances anew. For whoever has added to a model.
void model_moving_last(ModelData& data);
