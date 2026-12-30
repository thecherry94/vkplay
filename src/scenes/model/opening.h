// From the file to the first picture. While the scene uploads the model and waits for the card, other threads make what needs only the
// file: where rain can fall, the list of lamps, triangles in one piece, shaders. The scene takes each of them when it needs it.
#pragma once

#include "base/ages.h"
#include "base/camera.h"
#include "base/compact_triangles.h"
#include "base/day_sky.h"
#include "base/dlss_rr.h"
#include "base/drips.h"
#include "base/laps.h"
#include "base/light_list.h"
#include "base/model_data.h"
#include "base/pipeline_batch.h"
#include "base/rain_map.h"
#include "base/texture_finisher.h"
#include "base/texture_stream.h"
#include "base/world_file.h"
#include "scenes/model/things_script.h"

#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

struct ModelSettings;
struct Model;
struct SceneAccel;
struct FastTriangles;

struct Weather {
    RainMap map;
    std::vector<Drip> drips;
    Laps laps;
};
struct StartedReconstruction {
    std::unique_ptr<RayReconstruction> started;
    std::string why_not;
};

// Exists until the first `resize` has used it up. Whoever throws it away earlier waits for all that is still being made from its data, and with
// the scene's layouts: so do that before anything else is destroyed.
struct Opening {
    explicit Opening(Gpu& gpu, std::function<void(const std::string&)> says) : tell(std::move(says)), pipelines(std::in_place, gpu) {}

    std::function<void(const std::string&)> tell;         // SceneInit::tell
    Laps laps;                                            // what took how long
    ModelData data;
    std::future<Weather> weather;
    std::future<LightListMade> lamps;
    std::future<AgesFound> ages;                          // only if something is old
    std::future<CompactTriangles> triangles;              // only if somebody wants them
    std::future<DayMade> day;                             // needs nothing but the settings
    std::future<StartedReconstruction> reconstruction;    // likewise
    ThingsScript things;                                  // what will come and go, and what its meshes are called
    std::map<std::string, uint32_t> thing_meshes;
    bool streams = false;                                 // only the coarse levels were read, the others come while one walks
    std::filesystem::path textures = VKPLAY_TEXTURE_CACHE; // the folder of the compressed ones
    std::optional<PipelineBatch> pipelines;               // as long as it is there, pipelines are only noted down
};

// The model that was asked for: a path as given, or one inside the assets folder. False if there is none. If it is a list of several (world_file.h), `file` is
// the home among them: what lies beside it as text (people, steam, fires, water) belongs to the scene.
bool opening_find(const std::filesystem::path& wanted, const std::filesystem::path& assets, std::filesystem::path& file, WorldFile& world);
// NVIDIA's library reads its network from the disk. That takes as long as all the rest.
void opening_start_reconstruction(Opening& opening, Gpu& gpu);
// The file, the people in it, its copies. interactive: somebody waits for the first picture.
bool opening_read(Opening& opening, const Gpu& gpu, const WorldFile& world, const std::filesystem::path& file, const ModelSettings& settings, bool interactive, bool arrivals = false);     // arrivals: meshes will come while it runs
// Reserves the places that a script asks for, if there is one, and those for what grows. After everything else about the model is known, and before anybody uses it.
// runs: what a program wants instead of a script. only_patterns: the objects of the file have only told their names, and go.
bool opening_things(Opening& opening, const std::filesystem::path& script, std::span<const ThingsScript::Run> runs, const std::optional<MeshRoom>& room, bool only_patterns, ShareTriangles share, uint64_t card);
// Begins all that is made from the data. flames: those that light the scene from the start. in_one_piece: triangles are wanted that way.
void opening_begin(Opening& opening, const std::vector<LightTriangle>& flames, bool in_one_piece, const ModelSettings& settings);
// Textures that were shown uncompressed first are compressed from now on, while frames are drawn. Takes them out of the data.
// stream: may be null; else it hears of each that is ready, and shows it.
void opening_finish_textures(Opening& opening, std::optional<TextureFinisher>& finisher, TextureStream* stream);

// What lies in the card's memory, by kind. tools/measure/copies.py reads this line.
void log_sizes(Gpu& gpu, const Model& model, const SceneAccel& accel, const FastTriangles& triangles, const LightList& lights);

// A place from which the whole model is in view, or, for a building one can
// stand in, a place inside.
CameraPose pose_for(const std::filesystem::path& file, glm::vec3 min, glm::vec3 max);
