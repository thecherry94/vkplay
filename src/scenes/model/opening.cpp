#include "scenes/model/opening.h"

#include "scenes/model/model_settings.h"

#include "base/accel.h"
#include "base/assets.h"
#include "base/growing.h"
#include "base/log.h"
#include "base/platform.h"
#include "base/model.h"
#include "base/model_copies.h"
#include "base/people.h"

#include <algorithm>
#include <cmath>

constexpr const char* kDefaultModel = "models/test_scene.gltf";

bool opening_find(const std::filesystem::path& wanted, const std::filesystem::path& assets, std::filesystem::path& file, WorldFile& world)
{
    file = wanted;
    std::error_code ec;
    if (file.empty() || !std::filesystem::is_regular_file(file, ec)) {
        const std::string relative = file.empty() ? kDefaultModel : file.string();
        if (!asset_path(assets, relative.c_str(), file)) return false;
    }
    if (!is_world(file)) return true;
    if (!world_read(file, assets, world)) return false;
    file = world.models.front().file;
    return true;
}

void opening_start_reconstruction(Opening& opening, Gpu& gpu)
{
    opening.reconstruction = std::async(std::launch::async, [&gpu] {
        StartedReconstruction made;
        made.started = dlss_rr_create(gpu, made.why_not, false);
        return made;
    });
}

bool opening_read(Opening& opening, const Gpu& gpu, const WorldFile& world, const std::filesystem::path& file, const ModelSettings& settings, bool interactive, bool arrivals)
{
    const auto mistake = static_cast<uint32_t>(settings.mistake);
    // What arrives later shares its pictures with the scene, as long as those stay as they are on the card. By distance they do not: each mesh would bring its own, and there is no room for so many. On 2026-12-30
    // sharper plates made it 360 MiB, a window went over to that by itself, and nine of twelve stations stayed away.
    opening.streams = settings.stream == kStreamIfLarge ? interactive && !arrivals : settings.stream != 0;
    const PictureSettings pictures = {.bake = true, .compress = settings.compress_textures && gpu.bc_textures, .cache = opening.textures,
                                      .impatient = settings.impatient.value_or(interactive), .coarse = opening.streams ? 64u : 0u};
    std::future<PeopleRead> others;
    if (settings.people) others = std::async(std::launch::async, people_read, file, pictures);
    if (world.models.empty() ? !model_load(file, opening.data, pictures, settings.animation) : !world_load(world, opening.data, pictures, settings.animation, settings.grow)) return false;
    if (world.models.empty() && settings.grow) growth_read(file, opening.data);
    if (settings.people) people_join(opening.data, others.get(), settings.rain > 0.0f, mistake);    // damaged: it has said so, and nobody is there
    if (opening.streams && settings.stream == kStreamIfLarge && textures_as_a_whole(opening.data) <= kWorthStreaming) {
        opening.streams = false;
        if (!textures_load_rest(opening.data, opening.textures)) log_warn("some textures stay coarse: their files are gone");
    }
    opening.laps.lap("file");
    if (!model_copies(opening.data, settings.copies, mistake)) return false;
    opening.laps.lap("copies");
    if (!settings.round) for (Primitive& p : opening.data.primitives) p.rise = 0.0f;
    if (settings.blades_bend) for (MeshRange& mesh : opening.data.meshes) if (mesh.windy == Windy::Grass) mesh.windy = Windy::Blades;
    return true;
}

bool opening_things(Opening& opening, const std::filesystem::path& script, std::span<const ThingsScript::Run> runs, const std::optional<MeshRoom>& room, bool only_patterns, ShareTriangles share, uint64_t card)
{
    std::vector<uint8_t> text;
    std::string problem;
    std::vector<ComingWish> wishes;
    if (!script.empty()) {
        problem = read_file(script, text) ? things_read({reinterpret_cast<const char*>(text.data()), text.size()}, opening.things) : "it cannot be read";
    }
    if (problem.empty() && !runs.empty()) {
        if (!script.empty()) problem = "this scene says itself what comes and goes";
        opening.things.runs.assign(runs.begin(), runs.end());
        opening.things.room = room;
    }
    if (problem.empty() && !things_wishes(opening.things, opening.data, wishes, opening.thing_meshes)) return false;
    if (only_patterns) opening.data.nodes.clear();
    for (ComingWish& wish : growth_wishes(opening.data)) wishes.push_back(std::move(wish));
    if (problem.empty() && wishes.empty() && !opening.things.room) return true;
    if (problem.empty()) problem = comings_reserve(opening.data, wishes);
    if (problem.empty() && opening.things.room) {
        if (const std::string why = meshes_room_problem(compact_question(opening.data, share, card), opening.things.room->triangles); !why.empty()) {
            if (room) return log_error("what this scene is made of cannot arrive: {}", why), false;
            log_warn("no mesh will arrive in this scene: {}", why);
            opening.things.room.reset();
        }
    }
    if (problem.empty() && opening.things.room) problem = meshes_reserve(opening.data, *opening.things.room);
    if (!problem.empty()) log_error("things: '{}': {}", path_text(script), problem);
    return problem.empty();
}

// book-begin: beside
void opening_begin(Opening& opening, const std::vector<LightTriangle>& flames, bool in_one_piece, const ModelSettings& settings)
{
    const ModelData& data = opening.data;
    opening.weather = std::async(std::launch::async, [&data, mistake = static_cast<uint32_t>(settings.mistake)] {
        Weather made;
        made.map = rain_map_build(data, mistake);
        made.laps.lap("rain map");
        made.drips = drips_find(data, made.map, mistake);
        made.laps.lap("drips");
        return made;
    });
    opening.lamps = std::async(std::launch::async, [&data, flames] { return light_list_make(data, flames); });
    if (ages_wanted(data)) opening.ages = std::async(std::launch::async, [&data, mistake = static_cast<uint32_t>(settings.mistake)] { return ages_find(data, mistake); });
    if (!in_one_piece) return;
    opening.triangles = std::async(std::launch::async, [&data, share = settings.share_triangles, mistake = static_cast<uint32_t>(settings.mistake)] {
        CompactTriangles made;
        if (!compact_triangles(data, made, share, mistake)) return made;
        if (const std::string problem = compact_triangles_problem(data, made); !problem.empty()) {
            log_error("the triangles in one piece are not used: {}", problem);      // slower, but safe
            made = {};
        }
        return made;
    });
}
// book-end: beside

void opening_finish_textures(Opening& opening, std::optional<TextureFinisher>& finisher, TextureStream* stream)
{
    std::vector<TextureFinisher::Texture> unfinished;
    for (UncompressedTexture& t : opening.data.uncompressed) unfinished.push_back({std::move(opening.data.textures[t.number].baked), t.format, std::move(t.key), t.number});
    if (unfinished.empty()) return;
    std::function<void(const TextureFinisher::Texture&)> done;
    if (stream) done = [stream](const TextureFinisher::Texture& t) { stream->now_cached(t.number, t.key, t.format); };
    finisher.emplace().start(std::move(unfinished), opening.textures, std::move(done));
}

void log_sizes(Gpu& gpu, const Model& model, const SceneAccel& accel, const FastTriangles& triangles, const LightList& lights)
{
    const auto mib = [](std::initializer_list<const GpuBuffer*> buffers) {
        VkDeviceSize bytes = 0;
        for (const GpuBuffer* buffer : buffers) bytes += buffer->buffer ? buffer->size : 0;
        return static_cast<double>(bytes) / (1024.0 * 1024.0);
    };
    double top = mib({&accel.tlas_memory}), textures = 0;
    for (const AccelTurn& turn : accel.turns) top += mib({&turn.memory, &turn.scratch});
    for (const GpuImage& image : model.textures) {
        VmaAllocationInfo info = {};
        vmaGetAllocationInfo(gpu.allocator, image.allocation, &info);
        textures += static_cast<double>(info.size) / (1024.0 * 1024.0);
    }
    log_info("on the card in MiB: structures {:.2f}, top level {:.2f}, triangles in one piece {:.2f}, vertices {:.2f}, indices {:.2f}, objects {:.2f}, "
             "textures {:.2f}, lamps {:.2f}, lamp regions {:.2f}",
             mib({&accel.blas_memory, &accel.micromap_memory, &accel.bent.memory, &accel.bent.scratch}), top, mib({&triangles.triangles, &triangles.first}),
             mib({&model.vertices, &model.rest}), mib({&model.indices}), mib({&model.instances, &model.materials}), textures,
             mib({&lights.lights, &lights.table, &lights.first}), mib({&lights.regions, &lights.groups, &lights.group_of, &lights.members, &lights.slots}));
    const GpuMemory memory = gpu_memory(gpu);
    constexpr double kMiB = 1024.0 * 1024.0;
    log_info("with all else {:.0f} MiB of the card are ours, before the images for the picture; the driver would give us {:.0f}", static_cast<double>(memory.taken) / kMiB, static_cast<double>(memory.allowed) / kMiB);
}

CameraPose pose_for(const std::filesystem::path& file, glm::vec3 min, glm::vec3 max)
{
    if (file.stem() == "Sponza") return {.position = {-8.0f, 1.7f, 0.3f}, .yaw = -90.0f, .pitch = 5.0f};
    const glm::vec3 centre = (min + max) * 0.5f;
    const float radius = std::max(glm::length(max - min) * 0.5f, 0.01f);
    CameraPose pose;
    pose.pitch = -15.0f;
    pose.position = centre - camera_forward(pose) * (radius / std::sin(glm::radians(pose.fov_y * 0.5f)));
    return pose;
}
