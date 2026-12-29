// A world put together from several models: a town in a valley, and a second one behind the hill. A text file says what stands where.
//
// The first place is the home. What moves there moves, and what lies beside its model as text (people, steam, fires) is there as
// well. Of all other places only what rests and what the wind bends is taken: what would sway on its hook hangs still, and nobody walks.
#pragma once

#include "base/model_data.h"

#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// book-begin: world-lines
// place <file> x y z [yaw] [without=<object>,...]     in metres, and degrees to the left. <file>: a glTF file, from the folder of this one or from the assets folder.
// without: these objects of it stay away, but not their pictures: they arrive later, from the same file (meshes.h), and find those here.
struct WorldPlace {
    std::string file;
    glm::vec3 at = {};
    float yaw = 0;
    std::vector<std::string> without = {};
    bool operator==(const WorldPlace&) const = default;
};
constexpr size_t kMostWorldPlaces = 64;
constexpr float kFarthestPlace = 4096;       // from the middle, along each axis: farther out numbers get too coarse for shadows (model_copies.h)
constexpr size_t kMostWorldObjects = 1u << 20;      // as for a single file
// # starts a comment. On false `line` is the one that is wrong, or 0 if there is no place at all, and `out` stays as it was. The first
// place is where everything that moves is counted from, so it must be at 0 0 0 and not turned.
bool parse_world(std::string_view text, std::vector<WorldPlace>& out, uint32_t& line);
// book-end: world-lines

struct WorldFile {
    struct Model {
        std::filesystem::path file;
        std::vector<glm::mat4> places;
        std::vector<std::string> without = {};
    };
    std::vector<Model> models;               // each file once, the home first
};
// Whether this is a list of places and not a model: a text file.
bool is_world(const std::filesystem::path& file);
// Logs the reason and returns false if it cannot be read, or if a file it names is not there.
bool world_read(const std::filesystem::path& file, const std::filesystem::path& assets, WorldFile& out);

// Puts another model there, at each of these places. The same picture, the same material or the same mesh is stored once, whichever files
// they come from. Returns why that is not possible, or nothing; then `to` must not be used. every_picture: also those that nothing of it wears.
std::string model_join(ModelData& to, const ModelData& from, std::span<const glm::mat4> places, bool every_picture = false);

// All models of a world as one, read side by side.
// grows: with the map of what grows on one of them (growing.h).
bool world_load(const WorldFile& world, ModelData& out, const PictureSettings& pictures, uint32_t animation = kAllAnimations, bool grows = false);
