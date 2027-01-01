#include "scenes/model/model_scene.h"

#include "scenes/model/air_effects.h"
#include "scenes/model/enlarging.h"
#include "scenes/model/gbuffer_rays.h"
#include "scenes/model/lighting.h"
#include "scenes/model/model_frame.h"
#include "scenes/model/model_panel.h"
#include "scenes/model/model_settings.h"
#include "scenes/model/opening.h"
#include "scenes/model/raster.h"
#include "scenes/model/stage.h"
#include "scenes/model/surroundings.h"
#include "scenes/model/this_frame.h"

#include "base/accel.h"
#include "base/ages.h"
#include "base/auto_exposure.h"
#include "base/bloom.h"
#include "base/compute_images.h"
#include "base/day_sky.h"
#include "base/denoiser.h"
#include "base/fast_paths.h"
#include "base/file_lamps.h"
#include "base/find_rise.h"
#include "base/frame_stamps.h"
#include "base/frustum.h"
#include "base/gbuffer.h"
#include "base/growing.h"
#include "base/hdr_readback.h"
#include "base/light_list.h"
#include "base/lamp_script.h"
#include "base/local_tone.h"
#include "base/log.h"
#include "base/model.h"
#include "base/moving.h"
#include "base/moving_shadows.h"
#include "base/night_sky.h"
#include "base/panes.h"
#include "base/pathtracer.h"
#include "base/realtime_paths.h"
#include "base/roundness.h"
#include "base/skinning.h"
#include "base/texture_finisher.h"
#include "base/texture_stream.h"
#include "base/tonemap.h"
#include "base/unwatched.h"
#include "base/vk_util.h"
#include "base/lake.h"
#include "base/water.h"
#include "base/world_rays.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <exception>
#include <format>
#include <functional>
#include <future>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

// Deliberate mistakes of this file (--set break=N), for tests. Each part of a frame has more of its own.
constexpr int kBreakOldSky = 119;                   // a changed sky goes unnoticed
constexpr int kBreakGuessesDry = 442;               // guess_shaders overlooks the rain
constexpr int kBreakOldStructure = 100;             // rays meet things where they were a frame ago,
constexpr int kBreakNoRefit = 163;                  //   and bent ones as they were in the first frame. Structures stay valid, only old
constexpr int kBreakFogBeginsAnew = 174;            // whenever the bloom comes or goes
constexpr uint32_t kBreakDenoiserIgnoresCut = 66;
constexpr int kBreakLampsStay = 1011, kBreakEffectsStay = 1015;     // when the middle of the world moves
// No picture need show these two, but validation does: view rays do not wait until the top level of this frame is built, and the picture is
// put together before its light is there.
constexpr uint32_t kBreakNobodyWaits = 341;

// book-begin: sweep
// --set sweep=1: another one of these every frame, each timed under its own
// name. Measured in turns like this, all of them meet the same clock rates
// and temperatures. Micromaps cannot take part: they are built with the
// structures, so scripts/measure-rays.cmake runs the program with and without.
constexpr struct {
    const char* name;
    uint32_t features;
} kSweep[] = {
    {"reference", 0},
    {"fast", kFast},
    {"fast without bands", kFast & ~kBandsTogether},
    {"fast without triangles", kFast & ~kCompactHits},
    {"fast without cones", kFast & ~kTextureCones},
    {"fast without small groups", kFast & ~kSmallGroups},
    {"fast with roulette", kFast | kEarlyRoulette},
    {"only bands", kBandsTogether},
    {"only triangles", kCompactHits},
    {"only triangles, cones", kCompactHits | kTextureCones},
    {"only roulette", kEarlyRoulette},
};
// book-end: sweep

class ModelScene final : public Stage {
public:
    explicit ModelScene(StageWish wish) : wish_(std::move(wish)) {}
    bool create(Gpu& gpu, const SceneInit& init) override;
    bool resize(Gpu& gpu, VkExtent2D extent) override;
    bool draw(const SceneFrame& frame) override;
    void ui() override;
    bool set(std::string_view name, float value) override;
    CameraPose start_pose() const override { return start_; }
    bool answers_rays() const override { return true; }
    std::span<const WorldHit> answers(uint32_t slot) override { return world_rays_answers(*gpu_, world_rays_, slot); }
    uint32_t least_frames() const override;
    bool read_light(Gpu& gpu, FloatImage& out) override;
    void pressed(char letter) override
    {
        if (letter != 'L') return;
        settings_.torch = settings_.torch > 0 ? 0.0f : kTorchLight;
        log_info("torch {}", settings_.torch > 0 ? "on" : "off");
    }
    void destroy(Gpu& gpu) override;

    // For a scene that steers this one (stage.h).
    uint32_t mesh(std::string_view name) const override
    {
        const auto found = things_.meshes().find(std::string(name));
        return found == things_.meshes().end() ? UINT32_MAX : found->second;
    }
    Handle spawn(uint32_t run, uint32_t mesh, const glm::mat4& world, bool now) override { return comings_.spawn(run, mesh, world, 1, now); }
    Handle arrives(const std::filesystem::path& file, std::string_view object, uint32_t berth) override { return meshes_.load(file, object, berth); }
    Arriving how_far(Handle mesh) const override { return meshes_.ready(mesh) ? Arriving::Ready : meshes_.refused(mesh).empty() ? Arriving::Comes : Arriving::Never; }
    Handle spawn(uint32_t run, Handle mesh, const glm::mat4& world, bool now) override { return comings_.spawn(run, meshes_, mesh, world, 1, now); }
    bool leaves(Handle mesh) override { return comings_.forget(mesh) && (meshes_.unload(mesh), true); }
    bool finish_arriving() override { return meshes_.finish(*gpu_); }
    bool move(uint32_t run, Handle thing, const glm::mat4& world) override { return comings_.move(run, thing, world); }
    bool remove(uint32_t run, Handle thing, bool now) override { return comings_.remove(run, thing, now); }
    Lies lies(uint32_t mesh) const override { return lies_as(comings_.shape_of(mesh)); }
    Lies lies(Handle mesh) const override { const ArrivedMesh* arrived = meshes_.find(mesh); return lies_as(arrived ? shape_of(*arrived) : MeshShape{}); }
    FreeLamps& lamps() override { return free_lamps_; }
    Effects& effects() override { return effects_; }
    void bodies(const SpaceBodies& bodies) override { surroundings_say(sky_, bodies); }
    void air(const glm::vec3& middle, float radius, const glm::vec3& axis, float half_length, float density, float forward) override
    {
        settings_.fog.density = density, settings_.fog.forward = forward;
        settings_.fog.room = glm::vec4(middle, radius), settings_.fog.room_axis = glm::vec4(axis, half_length);
    }
    bool shift(glm::vec3 by) override
    {
        if (!wish_.only_patterns) return log_error("a world with things that stand in its file cannot be moved"), false;
        comings_.shift(by, moving_, static_cast<uint32_t>(settings_.mistake));
        if (settings_.mistake != kBreakLampsStay) lamps_shift(free_lamps_, by);
        if (settings_.mistake != kBreakEffectsStay) effects_shift(effects_, by);
        return true;
    }

private:
    // Whoever gets this draws with it. The numbers come out of the tables that are checked when a mesh is loaded; what does not lie in the buffers is left out all the same.
    Lies lies_as(MeshShape shape) const
    {
        std::erase_if(shape.parts, [&](const MeshShape::Part& p) { return (uint64_t{p.first_index} + p.index_count) * sizeof(uint32_t) > model_.indices.size || (uint64_t{p.first_vertex} + 1) * kPositionBytes > model_.vertices.size; });
        return {std::move(shape), model_.indices.buffer, model_.vertices.address};
    }

    // ---- From the file to the first picture
    bool create_all(Gpu& gpu, const SceneInit& init);
    bool create_passes(Gpu& gpu, VkFormat target, const std::filesystem::path& file);
    bool table_of_triangles(const Gpu& gpu, const ModelData& data) const;
    void guess_shaders(bool flames, bool in_one_piece);
    void fetch_textures(const SceneFrame& output);
    void take_ages(Gpu& gpu, const AgesFound& found, size_t instances);
    bool create_for_rays(Gpu& gpu);

    // ---- Images
    // What they are made for. Those of the bloom, of the tone by area and of the fog stand alone: nobody else has to begin again when they come or go.
    struct Images {
        EnlargingWish enlarging;
        bool realtime = false, sum = false;   // for renderer 2, and for its exact sum
        bool glow = false, areas = false, fog = false;
        bool operator==(const Images&) const = default;
        bool only_effects_differ(Images other) const
        {
            other.glow = glow;
            other.areas = areas;
            other.fog = fog;
            return *this == other;
        }
    };
    Images wanted_images() const;
    bool make_images(Gpu& gpu, VkExtent2D output);
    bool make_bloom_images(Gpu& gpu) { return bloom_resize(gpu, asked_.glow ? enlarging_.output : VkExtent2D{}, bloom_); }
    bool make_tone_images(Gpu& gpu) { return local_tone_resize(gpu, asked_.areas ? enlarging_.output : VkExtent2D{}, local_tone_); }
    bool make_fog_images(Gpu& gpu) { return fog_resize(gpu, asked_.fog ? hdr_.extent : VkExtent2D{}, air_.fog); }

    // ---- A frame, in the order of `draw`
    bool prepare_images(const SceneFrame& output);
    bool prepare_surroundings();
    void advance_clock(float dt);
    VkAccelerationStructureKHR move_things(const SceneFrame& frame);
    void advance_day(const SceneFrame& frame);
    ThisFrame this_frame(const SceneFrame& output, VkAccelerationStructureKHR tlas);
    Picture picture() const;
    void move_lamps(const glm::mat4& view);
    PathScene path_scene(VkAccelerationStructureKHR tlas, const SceneFrame& frame, bool rings_after) const;
    WaysRef ways() const;
    VkDeviceAddress stir_water(const ThisFrame& now);
    void trace_paths(const ThisFrame& now);
    void paint_clouds(const ThisFrame& now);
    void through_the_gbuffer(const ThisFrame& now);
    void trace_light(const ThisFrame& now, const ViewRays& view);
    FilteredLight put_together(const ThisFrame& now, const ViewRays& view, VkDeviceAddress frame_data);
    void find_shadows(const ThisFrame& now, const FilteredLight& light);
    LensLight through_the_lens(const ThisFrame& now, const GpuImage& lit);

    // ---- What is chosen, and what that means for this scene
    bool path_tracing() const { return settings_.path_tracing(); }
    bool realtime() const { return settings_.realtime_paths(); }
    bool adding_up() const { return realtime() && settings_.add_up; }
    uint32_t fast() const { return settings_.fast_paths(fast_by_itself_, fast_built_); }
    bool by_view_rays() const { return settings_.by_view_rays(placed_triangles_ > kMostTrianglesDrawn || settings_.space); }
    bool in_day() const { return ::in_day(sky_, settings_); }
    bool rains() const { return ::rains(air_, settings_); }
    bool burns() const { return ::burns(air_, settings_); }
    bool waves() const { return pool_ && settings_.waves; }
    bool shadows_apart() const { return settings_.moving_shadows && travels() && realtime() && (settings_.view == 0 || settings_.view == kShadowView) && !adding_up(); }
    // What the hour asks for. An exposure that is measured already does its share of it.
    float given_exposure() const { return stops_of_the_hour(sky_, settings_) * (settings_.auto_exposure && settings_.view == 0 ? 1.0f - exposure_settings_checked(settings_.metering).strength : 1.0f); }
    PathSettings path_settings() const;
    PathSettings fresh_path_settings() const;
    RealtimeSettings wanted_realtime() const { return wanted_realtime(lights_.count > 0, enlarging_.kind, shadows_apart()); }
    RealtimeSettings wanted_realtime(bool lamps, UpscalerKind upscaler, bool shadows_apart) const;
    void sums_begin_again();
    void reference_restarts(const char* why, const char* what_stops = "the clock");
    void tell_less(const std::string& less);

    // What something in this scene can do:
    bool moves() const { return !moving_.objects.empty() || sways(); }      // by itself,
    bool sways() const { return moving_.swaying > 0; }                      //   at least in the wind,
    bool travels() const { return moving_.first_traveller != UINT32_MAX; }  //   and even leave its place;
    bool deforms() const { return !moving_.skins.empty(); }                 // be bent by joints,
    bool bends() const { return deforms() || !model_.sway.jobs.empty(); }   //   or by the wind

    const StageWish wish_;
    ModelSettings settings_;                  // by panel or --set
    Gpu* gpu_ = nullptr;
    std::unique_ptr<Opening> opening_;        // until the first `resize` has made what depends on it
    std::optional<TextureStream> stream_;     // textures that get finer while somebody walks
    bool all_there_ = false;                  // for the first time; said once
    Comings comings_;                         // what comes and goes while the scene runs
    Meshes meshes_;                           //   also from files that are read meanwhile
    std::filesystem::path things_folder_;
    bool patient_ = false;                    // without a window: pictures shall not depend on a disk
    ThingsPlayer things_;                     //   and who says what
    Growing growing_;                         //   and what grows around whoever looks
    float drifted_ = 0;                       // metres; ModelSettings::grow_drift
    ComingTargets coming_targets() { return {model_, accel_, moving_, skinning_, sway_, triangles_, ages_}; }
    std::optional<TextureFinisher> finisher_; // goes on while frames are drawn
    CameraPose start_;

    // The scene.
    TextureTable table_;
    GpuImage white_;
    VkSampler sampler_ = VK_NULL_HANDLE;
    Model model_;
    SceneAccel accel_;
    FastTriangles triangles_;                 // only if asked for at the start
    LightList lights_;                        // everything that glows, for renderers 1 and 2; may be empty
    uint64_t placed_triangles_ = 0;           // each copy counted
    bool coarse_ = false;                     // some mesh has too few triangles for its roundness (roundness.h)
    bool clear_ = false;                      // there are clear bodies: solid glass, water
    Leafy leaves_ = kNoLeaves;                // light goes through some things, or they have no skin
    bool old_ = false;                        // some things look used,
    Ages ages_;                               //   and this is how much, and where
    bool panes_ = false;                      // there is thin glass,
    std::vector<PaneShape> pane_shapes_;      //   and this is what light has to pass in the world
    std::optional<Pool> pool_;                // one of the clear bodies, with a surface that moves
    MaterialData water_material_;
    uint32_t pool_material_ = 0;              // see mark_pool
    Water water_;
    std::optional<Lake> lake_;                // where wind blows over that water
    LakeNow lake_now(const ThisFrame& now) const { return {now.frame.cmd, now.frame.slot, now.frame.timers, now.clock, now.number, now.mistake}; }
    Surroundings sky_;
    AirEffects air_;

    // What moves by itself; empty in most scenes, as are the buffers.
    MovingScene moving_;
    MovingBuffers moving_buffers_;
    Skinning skinning_;
    Sway sway_;
    double clock_ = 0.0;                      // seconds since the start of the animation
    bool clock_runs_ = false;                 // something moved in the previous frame: things, or steam

    // Lamps that travel, change, appear and vanish.
    FreeLamps free_lamps_;
    LampScript lamp_script_;                  // --lamps
    FileLamps file_lamps_;                    // of the model
    Handle torch_;

    // The passes, in the order of a frame.
    FreeLampsPass free_pass_;
    Effects effects_;                         // what a game lets flash and burn
    WorldRays world_rays_;                    // questions of the program, such as where a walker's ground is
    Raster raster_;
    GBufferRays gbuffer_rays_;
    SkyMotion sky_motion_;
    FindRise find_rise_;                      // exists only if something is coarse
    Lighting lighting_;
    PathTracer paths_;
    RealtimePaths realtime_;
    Denoiser denoiser_;
    MovingShadows shadows_;                   // exist only if something can move
    Enlarging enlarging_;
    AutoExposure metered_;
    Bloom bloom_;                             // its images exist while it is used
    LocalTone local_tone_;                    // the same
    Tonemap tonemap_;

    Images asked_;                            // what the images were made for
    bool images_ready_ = false;               // and whether that worked
    GBuffer gbuffer_;
    GpuImage hdr_;                            // the light, at render size
    GpuBuffer frame_data_[kFramesInFlight];   // FrameData, one per frame in flight
    uint64_t since_cut_ = 0;                  // frames
    uint32_t drawn_ = 0;                      // objects in the last frame

    bool fast_by_itself_ = false;             // if nobody has said anything
    FastBuilt fast_built_;                    // what was made for it: decided before create
    bool told_about_clock_ = false;
    std::string less_;                        // what is left out because the picture is so large; empty: nothing
};

// ---- From the file to the first picture --------------------------------------------

bool ModelScene::create(Gpu& gpu, const SceneInit& init)
{
    // A model can need more memory than there is.
    try {
        return create_all(gpu, init);
    } catch (const std::exception& e) {
        log_error("cannot show the model: {}", e.what());
        return false;
    }
}

bool ModelScene::create_all(Gpu& gpu, const SceneInit& init)
{
    gpu_ = &gpu;
    // Who looks at it wants it fast; what is compared or measured is the
    // reference unless it says otherwise. Real-time paths are always meant to
    // be fast, except where their mean is held against the reference.
    fast_by_itself_ = init.interactive;
    realtime_.patient = free_pass_.patient = air_.fog.patient = !settings_.impatient.value_or(init.interactive);
    sky_.patient = !settings_.impatient.value_or(init.interactive);
    fast_built_ = {true, true, fast_worth_it(gpu.rays_before_ada)};   // all of it can still be made

    std::filesystem::path file;
    WorldFile world;                      // empty: a model by itself
    if (!opening_find(init.model, init.assets, file, world)) return false;
    sky_.photograph = init.environment;
    if (!init.lamps.empty() && !read_lamp_script(init.lamps, lamp_script_)) return false;
    if (settings_.night && !sky_.photograph.empty()) log_info("night=1 is ignored: the photograph is the surroundings");
    if (settings_.time_of_day >= 0.0f && !sky_.photograph.empty()) log_info("time_of_day is ignored: the photograph is the surroundings");
    opening_ = std::make_unique<Opening>(gpu, init.tell);
    Opening& opening = *opening_;
    if (!init.textures.empty()) opening.textures = std::filesystem::absolute(init.textures);
    const ModelData& data = opening.data;
    // Shaders do not depend on the model, but for those of things that move. Others make them while this thread reads the file.
    if (!texture_table_create(gpu, table_) || !create_passes(gpu, init.target_format, file)) return false;
    if (in_day()) opening.day = std::async(std::launch::async, day_make, day_wanted(sky_, settings_, rains()));
    if (wanted_images().enlarging.kind == UpscalerKind::RayReconstruction) opening_start_reconstruction(opening, gpu);
    if (!opening_read(opening, gpu, world, file, settings_, init.interactive, wish_.room.has_value())) return false;
    if (!opening_things(opening, init.things, wish_.runs, wish_.room, wish_.only_patterns, settings_.share_triangles, gpu_memory(gpu).size)) return false;
    things_folder_ = init.things.parent_path();
    patient_ = !init.interactive && settings_.stream != 2 && !settings_.impatient.value_or(false);
    opening.tell("handing it to the graphics card");

    air_.flickers = flickers_of(air_.particles.lines, opening.data);
    file_lamps_ = {data.lamps, {}};
    if (!data.lamps.empty()) log_info("{} lamps without triangles", data.lamps.size());
    panes_ = model_has_panes(data);
    clear_ = model_has_clear(data);
    leaves_ = model_leaves(data);
    coarse_ = say_what_is_coarse(data);
    old_ = ages_wanted(data);
    if (clear_) pool_ = pool_of_model(file);
    if (pool_) {
        if (const MaterialData* filled = water_in_pool(data, *pool_)) water_material_ = *filled;
        else pool_.reset();
    }
    pane_shapes_ = pane_shapes(data);
    // Flames light the scene if they burn from the start.
    const std::vector<LightTriangle> flames = burns() ? flame_lamps(air_.particles.lines, -1) : std::vector<LightTriangle>();
    const bool in_one_piece = settings_.sweep || ((fast() & kCompactHits) != 0 && table_of_triangles(gpu, data));
    opening_begin(opening, flames, in_one_piece, settings_);
    if (realtime()) guess_shaders(!flames.empty(), in_one_piece);

    // Entry 0 is white: a material without a texture multiplies by 1.
    const uint8_t white[4] = {255, 255, 255, 255};
    if (!sampler_create(gpu, sampler_) ||
        !texture_create(gpu, white, 1, 1, white_, false) ||
        texture_table_add(gpu, table_, white_.view, sampler_) != 0 || !model_upload(gpu, data, table_, model_) ||
        !surroundings_make(gpu, sky_, settings_, rains(), opening.day.valid() ? opening.day.get() : DayMade{})) {
        return false;
    }
    if (opening.streams && !stream_.emplace().create(gpu, streamed_model(data, model_),
                                                      {.cache = opening.textures, .memory = static_cast<uint64_t>(settings_.texture_memory) << 20, .mistake = static_cast<uint32_t>(settings_.mistake), .film = !init.interactive && settings_.stream == 2, .patient = !init.interactive && settings_.stream != 2})) {
        return false;
    }
    if (stream_) {
        log_info("textures by distance: on, {} MiB if all were there, {} at most", textures_as_a_whole(data) >> 20, settings_.texture_memory);
    }
    opening.laps.lap("upload and sky");
    for (const ModelDraw& draw : model_.draws) placed_triangles_ += draw.hidden ? 0 : draw.index_count / 3;
    if (pool_) pool_material_ = mark_pool(*pool_, model_.draws);
    start_ = pose_for(file, model_.min, model_.max);
    moving_ = moving_scene(opening.data, std::move(model_.moving), model_.draws);
    if (moves() && !moving_create(gpu, moving_, model_, moving_buffers_)) return false;
    if (!skinning_create(gpu, moving_, model_, skinning_) || !sway_create(gpu, model_.sway, sway_)) return false;
    if (pool_ && !water_create(gpu, table_, water_)) return false;
    if (pool_ && pool_->wind.speed > 0 && !lake_create(gpu, table_.layout, *pool_, file, lake_.emplace())) return false;
    if (coarse_ && !find_rise_create(gpu, table_.layout, find_rise_)) return false;

    for (GpuBuffer& buffer : frame_data_) {
        if (!buffer_create(gpu, sizeof(FrameData),
                           VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, true, buffer)) {
            return false;
        }
    }
    const uint32_t places = (old_ ? 1u : 0u) | (lake_ ? 2u : 0u) | (std::ranges::any_of(data.materials, &MaterialData::stone) ? 4u : 0u) | (settings_.space ? 8u : 0u);        // kinds_of_place in model.slang
    return sky_motion_create(gpu, sky_motion_, moves()) && raster_create(gpu, table_.layout, moves(), bends(), places, raster_) && gbuffer_rays_create(gpu, table_.layout, moves(), places, gbuffer_rays_) &&
           world_rays_create(gpu, table_.layout, data.materials, data.room.materials, world_rays_) &&
           (!travels() || moving_shadows_create(gpu, shadows_));
}

bool ModelScene::create_passes(Gpu& gpu, VkFormat target, const std::filesystem::path& file)
{
    return tonemap_create(gpu, target, tonemap_) && bloom_create(gpu, bloom_) && auto_exposure_create(gpu, metered_) && local_tone_create(gpu, local_tone_) &&
           air_create(gpu, table_.layout, file, air_) &&
           lighting_create(gpu, table_.layout, lighting_) &&
           pathtracer_create(gpu, table_.layout, paths_) && realtime_paths_create(gpu, table_.layout, realtime_) &&
           denoiser_create(gpu, denoiser_) && enlarging_create(gpu, table_.layout, enlarging_) &&
           surroundings_create(gpu, sky_, settings_) && (!wish_.effects || effects_create(gpu, kHdrFormat, effects_));
}

// Whether rays get every triangle in one piece, and if not, why.
bool ModelScene::table_of_triangles(const Gpu& gpu, const ModelData& data) const
{
    const TableQuestion q = compact_question(data, settings_.share_triangles, gpu_memory(gpu).size);
    const TableAnswer answer = compact_answer(q);
    const auto mib = [](uint64_t bytes) { return bytes / (1024 * 1024); };
    log_info("triangles in one piece: {} MiB beside about {} for the rest of the scene, {} for the picture and {} for other programs, on a card of {}: {}", mib(q.table), mib(q.others),
             mib(kRoomForPictures), mib(kRoomForOthers), mib(q.card),
             answer == TableAnswer::Yes ? "yes" : answer == TableAnswer::NoRoom ? "no room, so rays ask the vertices (--set share_triangles=1 insists)" : "not wanted, so rays ask the vertices");
    return answer == TableAnswer::Yes;
}

// book-begin: guess
// The paths' shaders are the largest. Which variant the first frame will ask for can be told already.
void ModelScene::guess_shaders(bool flames, bool in_one_piece)
{
    const ModelData& data = opening_->data;
    const bool moves = data.moving_instances + data.swaying_instances > 0, travels = data.travelling_instances > 0;
    const bool lamps = flames || std::ranges::any_of(data.instances, [&](const Instance& i) { return !i.reserved && light_glows(data.materials[data.primitives[i.primitive].material]); });
    PathScene scene = {.triangles = in_one_piece, .first_triangles = in_one_piece, .shared_triangles = compact_will_be_placed(data, settings_.share_triangles), .deforms = !data.skins.empty() || std::ranges::any_of(data.meshes, [](const MeshRange& m) { return ::bends(m.windy); }),
                       .clear = clear_, .leaves = leaves_, .panes = panes_, .moves = moves};
    scene.rain.wet = settings_.mistake == kBreakGuessesDry ? 0.0f : settings_.wet >= 0.0f ? settings_.wet : settings_.rain;
    scene.age = {.things = old_ ? 1u : 0u, .much = settings_.age};
    scene.lights.free.count = !wish_.lamps && lamp_script_.lamps.empty() && file_lamps_.lamps.empty() && settings_.torch <= 0 ? 0 : 1;
    RealtimeSettings settings = wanted_realtime(lamps, wanted_images().enlarging.kind, settings_.moving_shadows && travels && !adding_up());
    settings.free_lamps = scene.lights.free.count > 0;
    const uint32_t features = realtime_features(settings, scene, travels);
    realtime_paths_prepare(*gpu_, realtime_, features, pool_.has_value());
    // By day a second shader shares the picture with it. How bright the day will be nobody has worked out yet.
    if (in_day() && settings_.realtime.lamps_by_chance > 0 && !flames && (features & kLampsInShader) != 0) realtime_open_sky_prepare(*gpu_, realtime_, features);
}
// book-end: guess

// Without them everything looks new: no reason to stop.
void ModelScene::take_ages(Gpu& gpu, const AgesFound& found, size_t instances)
{
    if (const std::string problem = ages_problem(found, instances); !problem.empty()) log_warn("everything looks new: {}", problem);
    else ages_upload(gpu, found, ages_);
}

// What depends on settings that are only known after `create`.
bool ModelScene::create_for_rays(Gpu& gpu)
{
    Opening& opening = *opening_;
    if (!accel_build(gpu, opening.data, model_, accel_, (fast() & kMicromaps) != 0)) return false;
    opening.laps.lap("structures");
    const LightListData lamps = light_list_create(gpu, opening.lamps.get(), lights_);
    air_.flame_lamps = lamps.unseen;
    moving_lamps(moving_, opening.data, lamps);
    if (!moving_lamps_create(gpu, moving_, lights_, moving_buffers_)) return false;
    opening.laps.lap("lamps");
    const AgesFound ages = opening.ages.valid() ? opening.ages.get() : AgesFound();
    if (!ages.things.empty()) take_ages(gpu, ages, opening.data.instances.size());
    opening.laps.lap("ages");
    const CompactTriangles triangles = opening.triangles.valid() ? opening.triangles.get() : CompactTriangles();
    if (!triangles.triangles.empty()) fast_triangles_create(gpu, triangles, triangles_, opening.data.room.triangles);
    opening.laps.lap("triangles");
    if (!opening.things.runs.empty() || opening.data.growth) {
        if (!comings_.create(gpu, opening.data, coming_targets(), triangles_.first.buffer ? triangles.first : std::vector<uint32_t>(), ages_.things.buffer ? ages.things : std::vector<AgedThing>())) return false;
        if (opening.things.room && !meshes_.create(gpu, *opening.things.room, {model_, triangles_, table_, settings_.compress_textures && gpu.bc_textures, opening.textures, stream_ ? KnownTextures() : textures_known(opening.data, model_)})) return false;
        things_.start(std::move(opening.things), std::move(opening.thing_meshes), things_folder_);
        growing_.start(opening.data, comings_, fast_by_itself_);          // which is so in a window
    }
    opening.tell("looking where rain can fall");
    Weather weather = opening.weather.get();
    const std::string rain_took = weather.laps.text();
    air_take(air_, std::move(weather), pane_shapes_, moving_.instances, static_cast<uint32_t>(settings_.mistake));
    rain_on_panes(gpu, air_, settings_, table_.layout);
    opening.laps.lap("rain");
    if (!opening.pipelines->finish([&](size_t left) { opening.tell(std::format("{} shaders are being translated for this graphics card, which takes long only the first time", left)); })) return false;
    opening.pipelines.reset();
    opening.laps.lap("shaders");
    fast_built_ = {triangles_.triangles.buffer != VK_NULL_HANDLE, gpu.micromaps, fast_worth_it(gpu.rays_before_ada)};
    log_info("path tracer: fast paths {}", fast_text(fast()));
    log_info("  on this GPU `fast` leaves out {}: {}", fast_text(kAllFast & ~fast_built_.worth_it), fast_why(gpu.rays_before_ada));
    log_sizes(gpu, model_, accel_, triangles_, lights_);
    log_info("loading in ms: {}", opening.laps.text());
    log_info("  of the rain, beside the others: {}", rain_took);
    opening_finish_textures(opening, finisher_, stream_ ? &*stream_ : nullptr);
    return true;
}

// ---- Images ------------------------------------------------------------------------

bool ModelScene::resize(Gpu& gpu, VkExtent2D output)
{
    // When it fails, some images are missing. Nothing is drawn until it has
    // worked again, for other settings or another size.
    images_ready_ = make_images(gpu, output);
    return images_ready_;
}

bool ModelScene::make_images(Gpu& gpu, VkExtent2D output)
{
    try {
        if (opening_ && !create_for_rays(gpu)) return false;
    } catch (const std::exception& e) {
        log_error("cannot prepare the model for rays: {}", e.what());
        return false;
    }
    since_cut_ = 0;
    if (opening_ && opening_->reconstruction.valid()) {
        StartedReconstruction made = opening_->reconstruction.get();
        enlarging_take(enlarging_, std::move(made.started), made.why_not);
    }
    opening_.reset();
    asked_ = wanted_images();
    image_destroy(gpu, hdr_);
    gbuffer_destroy(gpu, gbuffer_);
    air_forget_size(gpu, air_);
    VkExtent2D extent = output;
    if (!enlarging_resize(gpu, enlarging_, asked_.enlarging, output, wish_.effects || !air_.particles.lines.empty(), extent)) return false;
    return image_create(gpu,
                        {.extent = extent,
                         .format = kHdrFormat,
                         .usage = kGBufferHdrUsage | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT},
                        hdr_) &&
           make_bloom_images(gpu) && make_tone_images(gpu) && make_fog_images(gpu) && gbuffer_create(gpu, extent, gbuffer_, moves(), true) && pathtracer_resize(gpu, extent, paths_) &&
           realtime_paths_resize(gpu, asked_.realtime ? extent : VkExtent2D{}, realtime_, moves(), travels(), panes_) &&
           (!lake_ || lake_resize(gpu, asked_.realtime ? extent : VkExtent2D{}, *lake_)) &&
           denoiser_resize(gpu, asked_.realtime && !asked_.sum && enlarging_.kind != UpscalerKind::RayReconstruction ? extent : VkExtent2D{}, denoiser_) &&
           moving_shadows_resize(gpu, asked_.realtime && !asked_.sum && travels() ? extent : VkExtent2D{}, shadows_);
}

ModelScene::Images ModelScene::wanted_images() const
{
    return {.enlarging = enlarging_wanted(enlarging_, settings_, adding_up()), .realtime = realtime(), .sum = adding_up(), .glow = settings_.bloom.share > 0.0f, .areas = settings_.local_tone.strength > 0.0f,
            .fog = settings_.fog.density > 0.0f && !adding_up()};
}

// Settings change while frames are being drawn; the images follow here.
bool ModelScene::prepare_images(const SceneFrame& output)
{
    if (const Images wanted = wanted_images(); wanted != asked_) {
        vkDeviceWaitIdle(gpu_->device);
        if (images_ready_ && wanted.only_effects_differ(asked_)) {
            // The fog remembers earlier frames. The bloom coming or going is
            // no reason to forget them.
            const Images had = asked_;
            asked_ = wanted;
            if (wanted.glow != had.glow) images_ready_ = make_bloom_images(*gpu_);
            if (wanted.areas != had.areas) images_ready_ = make_tone_images(*gpu_) && images_ready_;
            if (wanted.fog != had.fog || settings_.mistake == kBreakFogBeginsAnew) images_ready_ = make_fog_images(*gpu_) && images_ready_;
        } else {
            resize(*gpu_, output.extent);
        }
    }
    if (output.cut) since_cut_ = 0;
    return images_ready_;
}

// ---- A frame -----------------------------------------------------------------------

// The same piece of a picture of another size, and a little around it.
static VkRect2D enlarged_area(const VkRect2D& a, VkExtent2D from, VkExtent2D to)
{
    const auto side = [](int32_t offset, uint32_t size, uint32_t was, uint32_t is) {
        const auto first = static_cast<uint32_t>(uint64_t{static_cast<uint32_t>(offset)} * is / was), last = std::min<uint32_t>(is, static_cast<uint32_t>((uint64_t{offset + size} * is + was - 1) / was));
        return std::pair(first, last - first);
    };
    const auto [x, width] = side(a.offset.x, a.extent.width, from.width, to.width);
    const auto [y, height] = side(a.offset.y, a.extent.height, from.height, to.height);
    return {{static_cast<int32_t>(x), static_cast<int32_t>(y)}, {width, height}};
}

// book-begin: draw
bool ModelScene::draw(const SceneFrame& output)
{
    // What somebody has changed since the last frame, by the panel or by pulling at the window.
    world_rays_.asked[output.slot] = 0;       // until this frame has asked
    if (!prepare_images(output) || !prepare_surroundings()) return false;
    rain_prepare(*gpu_, air_, settings_, table_.layout, realtime() && wanted_realtime().lamps_by_chance == 1);

    frame_stamp("images, sky, rain");

    // Time goes on, and everything is brought to where it is now.
    advance_clock(output.dt);
    if (flicker(air_, settings_, clock_, output.cmd, model_.materials, lights_.lights)) sums_begin_again();
    if (stream_) fetch_textures(output);
    frame_stamp("textures on their way");
    if (comings_.any()) {
        if (patient_) meshes_.wait_for_threads();
        meshes_.frame(*gpu_, output.cmd, output.slot, output.index);
        things_.step(comings_, meshes_, output.time);
        drifted_ = since_cut_ == 0 ? 0.0f : drifted_ + output.dt * settings_.grow_drift;
        growing_.step(comings_, output.camera_position + glm::vec3(drifted_, 0, 0), output.dt, since_cut_ == 0, settings_.reach, settings_.mistake);
        frame_stamp("handing in what grows");
        if (comings_.record(*gpu_, output.cmd, output.slot, output.index, output.time, coming_targets(), static_cast<uint32_t>(settings_.mistake))) {
            sums_begin_again();
            reference_restarts("things come and go");
        }
        frame_stamp("things that come and go");
    }
    const VkAccelerationStructureKHR tlas = moves() || comings_.any() ? move_things(output) : accel_.tlas;
    frame_stamp("moving, bending, the top level");
    if (tlas == VK_NULL_HANDLE) {         // never seen, and never to be handed to a GPU
        log_error("there is no structure for rays to search");
        return false;
    }
    if (in_day() || sky_.bodies) advance_day(output);

    // From here on nothing about this frame changes any more.
    const ThisFrame now = this_frame(output, tlas);
    const SceneFrame& frame = now.frame;
    if (!output.rays.empty()) world_rays_trace(*gpu_, world_rays_, frame.cmd, frame.slot, frame.timers, now.scene, output.rays, moving_.first_instance, now.mistake);

    // The light that reaches the camera, at render size. The reference has no fog: there is no G-buffer to see how far it reaches.
    if (now.picture == Picture::Reference) {
        trace_paths(now);
        paint_clouds(now);
    } else {
        through_the_gbuffer(now);
    }

    enlarging_.laid_over = nullptr;
    if (lit_by_paths(now.picture) && realtime_.lays_over) {
        const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "lay over");
        enlarging_.laid_over = realtime_lay_over(realtime_, frame.cmd, frame.slot, gbuffer_, hdr_);
        gpu_timer_end(frame.timers, frame.cmd, timer);
    }
    if (now.air_shows) fog_lay_beams(air_.fog, frame.cmd, frame.slot, frame.timers, gbuffer_, enlarging_.laid_over ? *enlarging_.laid_over : hdr_);
    frame_stamp("the light");

    // A picture of the full size, and over it what no filter and no memory may see.
    const GpuImage& lit = enlarging_.kind == UpscalerKind::None ? hdr_ : enlarge(enlarging_, now, hdr_, gbuffer_, moves(), settings_);
    frame_stamp("the upscaler");
    if (now.shadows_apart) moving_shadows_lay(shadows_, frame.cmd, frame.slot, frame.timers, gbuffer_, lit);
    if (lake_ && !now.scene.lake_areas.empty() && now.picture == Picture::RealTime && settings_.view == 0) {
        lake_after(*gpu_, *lake_, lake_now(now), realtime_, gbuffer_, lit, now.whole, now.view, now.scene, now.light, enlarged_area(now.scene.lake_areas.front(), frame.extent, output.extent));
    }
    image_barrier(frame.cmd, lit.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                  VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT,
                  kLightReaders, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    air_lay_over(*gpu_, air_, now, gbuffer_, lit, settings_, moving_.instances);
    if (wish_.effects && settings_.view == 0) {
        effects_draw(*gpu_, effects_, frame.cmd, frame.slot, frame.timers, gbuffer_, lit, now.whole, now.view, output.proj * glm::mat4(glm::mat3(output.view)), output.dt, kLightReaders);
    }

    // Light becomes colours for a screen.
    const LensLight lens = through_the_lens(now, lit);
    const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "tonemap");
    tonemap_draw(tonemap_, frame.cmd, lit.view, output.target, output.extent, now.exposure, static_cast<ToneMapper>(settings_.tonemapper), lens);
    gpu_timer_end(frame.timers, frame.cmd, timer);
    ++since_cut_;
    return true;
}
// book-end: draw

constexpr float kFirstLook = 2;                 // seconds that the first picture waits for its textures at most
void ModelScene::fetch_textures(const SceneFrame& output)
{
    const glm::vec3 eye = output.camera_position;
    const glm::vec3 moves = output.cut || output.dt <= 0 ? glm::vec3(0) : (eye - output.previous.position) / output.dt;
    // NVIDIA's upscalers want textures one level finer than the finished picture has pixels.
    const bool finer = enlarging_.kind == UpscalerKind::Dlss || enlarging_.kind == UpscalerKind::RayReconstruction;
    const float pixels = 0.5f * static_cast<float>(output.extent.height) * std::abs(output.proj[1][1]) * std::exp2((finer ? 1.0f : 0.0f) - std::min(settings_.mip_bias, 0.0f));
    const TextureStream::Where where = {.eye = eye, .moves = moves, .ahead = -glm::vec3(output.view[0][2], output.view[1][2], output.view[2][2]), .pixels = pixels, .seconds = output.dt,
                                        .draws = model_.draws, .first_moving = moving_.first_instance};
    // Nobody likes to see a street that is still a blur. Two seconds are short beside what has been loaded before.
    if (output.index == 0 && stream_->in_a_window()) {
        const float took = stream_->first_look(*gpu_, table_, model_.textures, model_.materials, where, kFirstLook);
        log_info("textures by distance: the first picture has waited {:.2f} s for them, {} of those in sight are still coarse", took, stream_->facts().seen_coarse);
    }
    const uint32_t timer = gpu_timer_begin(output.timers, output.cmd, "textures");
    // Whoever takes pictures wants the same ones from a slow computer: once the first are taken, all new textures get compressed.
    if (finisher_ && stream_->patient() && since_cut_ == 2) finisher_->wait();
    stream_->frame(*gpu_, output.cmd, output.slot, output.index, table_, model_.textures, model_.materials, where);
    if (!all_there_ && stream_->facts().opened > 0) {
        all_there_ = true;
        log_info("textures by distance: all that is wanted here has arrived after {:.1f} s", stream_->facts().opened);
    }
    gpu_timer_end(output.timers, output.cmd, timer);
}

bool ModelScene::prepare_surroundings()
{
    if (!surroundings_changed(sky_, settings_, rains()) || settings_.mistake == kBreakOldSky) return true;
    vkDeviceWaitIdle(gpu_->device);
    sums_begin_again();
    return surroundings_make(*gpu_, sky_, settings_, rains());
}

void ModelScene::advance_clock(float dt)
{
    const bool held = settings_.hold >= 0.0f, rings = rains() && settings_.rings;
    // The first frame with something to see on it shows the clock's start.
    if (held) clock_ = settings_.hold;
    else if (clock_runs_) clock_ += static_cast<double>(dt) * static_cast<double>(settings_.speed);
    clock_runs_ = !lamp_script_.lamps.empty() || moves() || steams(air_, settings_) || rains() || burns() || waves();
    if (held || since_cut_ == 0 || !(rings || waves())) return;
    realtime_.in_sum = 0;               // no two frames have the same rings, or the same waves
    reference_restarts(rings ? "rings spread" : "water moves");
}

// book-begin: move-things
// Everything that moves, brought to where it is in this frame, for the
// rasterizer and for rays. Before anything is drawn. Returns the top level of this frame. None: something
// about it is not safe to hand to the GPU, and this frame must not be drawn.
VkAccelerationStructureKHR ModelScene::move_things(const SceneFrame& frame)
{
    const uint32_t version = moving_.version;
    const std::vector<glm::mat4> old_worlds = settings_.mistake == kBreakOldStructure ? moving_.worlds : std::vector<glm::mat4>();
    // What lies on the pool goes up and down with it.
    std::function<glm::mat4(const glm::mat4&)> on_water;
    if (waves()) {
        const WaterData water = water_at(*pool_, water_material_, clock_ + (settings_.mistake == static_cast<int>(kBreakSinks) ? 0.35 : 0.0), true);
        on_water = [water](const glm::mat4& world) { return afloat(water, world); };
    }
    moving_step(moving_, clock_, since_cut_ == 0, settings_.mistake, on_water, {.eyes = frame.camera_position, .looked_at = settings_.glances, .makes_way = settings_.make_way});
    moving_draws(moving_, model_.draws, settings_.mistake);
    if (moving_.version != version) {
        realtime_.in_sum = 0;                 // as the path tracer's sum, which looks for itself
        if (since_cut_ > 0) reference_restarts("things move");
    }

    // book-begin: bend
    // First the vertices, then the structures around them, then the top level.
    bool ok = true, changed = false, swayed = false;
    const Onlooker onlooker = {.view = frustum_from(frame.view_proj), .place = frame.camera_position, .to_sun = settings_.sun_strength > 0 || in_day() || night_wanted(sky_, settings_) ? to_light(sky_, settings_) : glm::vec3(0)};
    if (deforms()) {
        // The reference bends everybody: it is what the others are compared with.
        leave_unwatched(moving_, model_.draws, path_tracing() || settings_.bend_unseen ? nullptr : &onlooker, settings_.mistake);
        const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "skins");
        ok = skinning_record(*gpu_, skinning_, frame.cmd, frame.slot, moving_, model_, since_cut_ == 0, static_cast<uint32_t>(settings_.mistake), changed);
        gpu_timer_end(frame.timers, frame.cmd, timer);
    }
    if (sways()) {
        const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "wind");
        const auto all = static_cast<uint32_t>(moving_.first_instance + moving_.instances.size());
        const VkDeviceAddress instances = model_.instances.address;
        sway_record(sway_, model_.sway, frame.cmd,
                    {.instances = instances, .movement = instances + movement_offset(all), .list = accel_.turns[frame.slot].list.address,
                     .vertices = model_.vertices.address, .ways = skinning_ways_of_wind(skinning_, model_), .first_moving = moving_.first_instance - moving_.swaying},
                    settings_.bend_unseen ? nullptr : &onlooker, wind_of_scene(air_.particles.lines.wind, model_.sway.land, settings_.wind ? settings_.breeze : 0.0f, static_cast<uint32_t>(settings_.mistake)), clock_, since_cut_ == 0, static_cast<uint32_t>(settings_.mistake), swayed);
        gpu_timer_end(frame.timers, frame.cmd, timer);
        if (swayed) ++moving_.version, realtime_.in_sum = 0;      // both means know one moment only
    }
    if (!accel_.bent.blas.empty()) {
        const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "bent structures");
        const bool never = accel_.bent.ages[0] == kNeverBuilt, forgotten = settings_.mistake == kBreakNoRefit && !never;
        if (ok && (changed || swayed || never) && !forgotten) ok = accel_bend(accel_, frame.cmd, settings_.refits, moving_.bending, sway_.turns);
        gpu_timer_end(frame.timers, frame.cmd, timer);
    }
    if (!ok) return VK_NULL_HANDLE;
    // book-end: bend

    // The tables first: the build does not read them, and so they need not wait for it.
    const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "moving");
    ok = moving_upload(*gpu_, moving_buffers_, frame.cmd, frame.slot, moving_, model_, lights_);
    const VkAccelerationStructureKHR tlas = accel_move(*gpu_, accel_, frame.cmd, frame.slot, old_worlds.empty() ? moving_.worlds : old_worlds, moving_.shown, settings_.refits);
    gpu_timer_end(frame.timers, frame.cmd, timer);
    return ok ? tlas : VK_NULL_HANDLE;
}
// book-end: move-things

// The sky of this moment. Passes that read it come later in the same frame.
void ModelScene::advance_day(const SceneFrame& frame)
{
    if (!surroundings_draw(*gpu_, sky_, frame, settings_, rains())) return;
    sums_begin_again();
    if (settings_.hold < 0.0f && sky_.frames > 1) reference_restarts("the sky changes", "clock and clouds");
}

// The lamps that travel, change, appear and vanish, as they are in this frame: those of the file, those of the script, and the torch.
void ModelScene::move_lamps(const glm::mat4& view)
{
    const uint32_t before = free_lamps_.version;
    file_lamps_play(file_lamps_, moving_.nodes, settings_.file_lamps, free_lamps_);
    lamp_script_play(lamp_script_, clock_, view, free_lamps_);
    if (settings_.torch > 0) {
        const FreeLamp torch = torch_in_hand(view, settings_.torch);
        if (!lamp_change(free_lamps_, torch_, torch)) torch_ = lamp_add(free_lamps_, torch);
    } else {
        lamp_remove(free_lamps_, torch_);
    }
    if (free_lamps_.version == before) return;
    realtime_.in_sum = 0;
    if (since_cut_ > 0) reference_restarts("a lamp changes");
}

// Once everything has moved to its place and the sky is that of this frame.
ThisFrame ModelScene::this_frame(const SceneFrame& output, VkAccelerationStructureKHR tlas)
{
    ThisFrame now = {
        .output = output,
        .frame = at_render_size(enlarging_, output, hdr_.extent, since_cut_, adding_up()),
        .picture = picture(),
        .number = static_cast<uint32_t>(since_cut_),
        .clock = clock_,
        .mistake = static_cast<uint32_t>(settings_.mistake),
    };
    const SceneFrame& frame = now.frame;
    now.view = view_rays(frame.view, frame.proj, frame.camera_position, frame.extent);
    now.whole = view_rays(output.view, output.proj, output.camera_position, output.extent);
    now.light = light_now(sky_, settings_);
    if (in_day()) now.steam = sky_.moment.steam;
    now.air_shows = settings_.view == 0 && has_gbuffer(now.picture) && now.picture != Picture::ExactSum;
    now.shadows_apart = shadows_apart();
    now.exposure = settings_.exposure + given_exposure();
    now.stops = now.exposure + (settings_.auto_exposure ? metered_.stops : 0.0f);
    if (lit_by_paths(now.picture)) {
        now.realtime = realtime_settings_checked(wanted_realtime(), hdr_.extent);
        tell_less(realtime_settings_less(wanted_realtime(), now.realtime));
    }
    // Ray Reconstruction is told where mirrored things are; otherwise the paths know, if they look through mirrors.
    if (enlarging_.kind == UpscalerKind::RayReconstruction) {
        if (settings_.reflections && now.picture != Picture::Drawn) now.mirrors = {&enlarging_.guides.reflection_distance, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, true};
    } else if (lit_by_paths(now.picture) && now.realtime.mirrors) {
        now.mirrors = {&realtime_.signals.mirror_place};
    }
    // Rings are drawn over the finished picture where it is known how far away
    // mirrored things are; elsewhere they are a matter of the surfaces.
    now.rings_after = now.air_shows && rains() && settings_.rings == 1 && now.mirrors.image;
    now.scene = path_scene(tlas, frame, now.rings_after);
    move_lamps(output.view);
    now.scene.version += free_lamps_.version;
    if (const std::vector<FreeLamp> lamps = lamps_noticed(free_lamps_.lamps, now.picture == Picture::Reference ? 0 : now.scene.lights.noticed); !lamps.empty()) {
        const uint32_t timer = gpu_timer_begin(output.timers, output.cmd, "free lamps");
        now.scene.lights.free = free_lamps_draw(*gpu_, free_pass_, output.cmd, output.slot, lamps, output.camera_position, now.mistake);
        now.scene.lights.free.bodies = lights_.bodies;
        gpu_timer_end(output.timers, output.cmd, timer);
    }
    if (pool_) now.scene.water = stir_water(now);
    const glm::vec4 sun = now.scene.shade.light.w > 0.0f ? now.scene.shade.light : now.light.sun_light;       // as in cloud_shade.slang
    now.sun_shines = std::max({sun.x, sun.y, sun.z}) > 0.0f;
    return now;
}

Picture ModelScene::picture() const
{
    if (path_tracing()) return enlarging_.kind == UpscalerKind::RayReconstruction ? Picture::FreshPaths : Picture::Reference;
    return !realtime() ? Picture::Drawn : settings_.add_up ? Picture::ExactSum : Picture::RealTime;
}

PathScene ModelScene::path_scene(VkAccelerationStructureKHR tlas, const SceneFrame& frame, bool rings_after) const
{
    PathScene scene = {
        .tlas = tlas,
        .textures = table_.sets[frame.slot],
        .vertices = model_.vertices.address,
        .indices = model_.indices.address,
        .instances = model_.instances.address,
        .materials = model_.materials.address,
        .environment = path_environment(environment_now(sky_, settings_)),
        .triangles = triangles_.triangles.address,
        .first_triangles = triangles_.first.address,
        .shared_triangles = triangles_.placed,
        .lights = light_list_ref(lights_, settings_.by_region()),
        .rain = rain_on_surfaces(air_, settings_, clock_, rings_after),
        .age = ages_.data,
        .deforms = bends() || triangles_.bent,
        .clear = clear_,
        .water_moment = waves() ? std::bit_cast<uint32_t>(static_cast<float>(clock_)) : 0,
        .leaves = leaves_,
        .panes = panes_,
        .moves = moves(),
        .version = moving_.version,
        .ways = ways(),
        .air = air_now(sky_, settings_),
        .shade = shade_now(sky_, settings_),
    };
    scene.age.much = scene.age.things != 0 ? settings_.age : 0.0f;
    scene.age.mistake = static_cast<uint32_t>(settings_.mistake);
    scene.lights.noticed = light_noticed(daylight_now(sky_, settings_), settings_.seldom_lamps);
    // Where on the screen paths have to look for such things, and what light has to pass.
    if (clear_ && realtime()) {
        scene.clear_areas = clear_areas(model_.draws, frame.view_proj, frame.extent);
        (lake_ ? scene.lake_areas : scene.pool_areas) = pool_areas(model_.draws, frame.view_proj, frame.extent);
    }
    if (panes_ && realtime()) {
        scene.pane_areas = pane_areas(model_.draws, frame.view_proj, frame.extent);
        scene.pane_sheets = pane_sheets(pane_shapes_, moving_.instances, frame.camera_position, static_cast<uint32_t>(settings_.mistake));
    }
    return scene;
}

// How far things have come lies behind the instances, see moving.h.
WaysRef ModelScene::ways() const
{
    if (!moves()) return {};
    const auto all = static_cast<uint32_t>(moving_.first_instance + moving_.instances.size());
    WaysRef ways = {.movement = model_.instances.address + movement_offset(all), .first_moving = moving_.first_instance - moving_.swaying,
                    .first_traveller = moving_.first_traveller};
    if (skinning_.first_way.buffer) {
        ways.bent = skinning_.ways.address;
        ways.first_way = skinning_.first_way.address;
        ways.turns = sway_.turns;
    }
    return ways;
}

// The waves of this moment, and the pattern that the sun makes under them. Returns where the shaders find them.
VkDeviceAddress ModelScene::stir_water(const ThisFrame& now)
{
    const SceneFrame& frame = now.frame;
    WaterData water = water_at(*pool_, water_material_, now.clock, settings_.waves);
    water.churn.z = static_cast<float>(pool_material_);
    // In real time only the eye asks for the pattern on the ground; so only while the pool may be in the picture.
    const bool in_view = path_tracing() || frustum_sees_box(frustum_from(frame.view_proj), {pool_->rect.x, pool_->bottom, pool_->rect.y}, {pool_->rect.z, pool_->level, pool_->rect.w});
    const bool sun = glm::any(glm::greaterThan(glm::vec3(now.light.sun_light), glm::vec3(0))) && now.light.to_sun.y > 0;
    if (lake_) {
        // Whoever has no water in the picture makes no waves either.
        if (path_tracing() || !now.scene.lake_areas.empty()) lake_waves(*lake_, lake_now(now));
        water.lake.y = lake_->waves.rest;
        water.slopes = lake_->waves.slopes.address;
        return water_draw(*gpu_, water_, frame.cmd, frame.slot, frame.timers, water, now.light.to_sun, false, now.mistake);
    }
    return water_draw(*gpu_, water_, frame.cmd, frame.slot, frame.timers, water, now.light.to_sun, sun && in_view, now.mistake);
}

// The reference: slow, and right in the long run. For Ray Reconstruction one
// new, noisy picture.
void ModelScene::trace_paths(const ThisFrame& now)
{
    const SceneFrame& frame = now.frame;
    PathSettings settings = now.picture == Picture::FreshPaths ? fresh_path_settings() : path_settings();
    tell_less(path_settings_less(path_settings(), settings));
    const char* name = "paths";
    if (settings_.sweep) {
        const auto& step = kSweep[frame.index % std::size(kSweep)];
        settings.features = step.features;
        name = step.name;
    }
    const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, name);
    pathtracer_draw(*gpu_, paths_, frame.cmd, frame.slot, now.scene, now.view, now.light, settings, hdr_);
    gpu_timer_end(frame.timers, frame.cmd, timer);
}

// A piece of the map of the clouds, for one of the next frames.
void ModelScene::paint_clouds(const ThisFrame& now)
{
    const SceneFrame& frame = now.frame;
    if (in_day()) clouds_draw(*gpu_, sky_.day.clouds, frame.cmd, frame.slot, frame.timers, kLandEye);
}

// Every picture but the reference: first what each pixel sees, then the light there, then the air in front of it.
void ModelScene::through_the_gbuffer(const ThisFrame& now)
{
    const SceneFrame& frame = now.frame;
    const PathScene& scene = now.scene;
    const SkyColours sky = colours_now(sky_, settings_);
    FrameData data = {
        .view_proj = frame.view_proj,
        .view = now.view,
        .to_sun = now.light.to_sun,
        .sun_light = now.light.sun_light,
        .options = {static_cast<uint32_t>(settings_.view <= kLastSurfaceView ? settings_.view : 0), rays_per_pixel(settings_.sun_size, settings_.shadow_rays, frame.extent),
                    now.mistake,
                    // Ray Reconstruction averages over frames; the others would show noise that changes.
                    enlarging_.kind == UpscalerKind::RayReconstruction ? now.number : 0},
        .night_zenith = glm::vec4(sky.zenith, 0),
        .night_horizon = glm::vec4(sky.horizon, 0),
        .night_ground = glm::vec4(sky.ground, 0),
        .rain = scene.rain,
        .age = scene.age,
        .water = scene.water,
        .pool = {pool_ ? 1 : 0, 0},
        .air = scene.air,
        .shade = scene.shade,
    };
    if (now.picture == Picture::RealTime || (now.picture == Picture::Drawn && settings_.view > 0)) {       // the reference finds every lamp in time
        data.jitter.w = settings_.shine_spread * static_cast<float>(frame.extent.height) / static_cast<float>(now.output.extent.height);
    }
    add_motion(enlarging_, frame, settings_, data);
    buffer_write(*gpu_, frame_data_[frame.slot], &data, sizeof(data));
    const VkDeviceAddress frame_data = frame_data_[frame.slot].address;

    // book-begin: passes
    uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "gbuffer");
    if (by_view_rays()) {
        gbuffer_rays_fill(gbuffer_rays_, frame.cmd, gbuffer_, hdr_, frame_data, scene, !sees_through_panes(now.picture), sky_.space_eyes.address);
        if (frame.index == 0) log_info("view rays look for the surfaces of {} objects", model_.draws.size());
    } else {
        gbuffer_begin(frame.cmd, gbuffer_, hdr_);
        drawn_ = raster_draw(raster_, frame.cmd, frame_data, frame.view_proj, {model_, moving_, skinning_, sway_, moves(), table_.sets[frame.slot]},
                             {settings_.culling, settings_.depth_first, !sees_through_panes(now.picture), now.mistake});
        if (frame.index == 0) log_info("drawing {} of {} objects", drawn_, model_.draws.size());
        sky_motion_draw(sky_motion_, frame.cmd, frame_data + offsetof(FrameData, view), frame_data + offsetof(FrameData, motion));
        gbuffer_end(frame.cmd, gbuffer_, hdr_);
    }
    gpu_timer_end(frame.timers, frame.cmd, timer);

    if (enlarging_.kind == UpscalerKind::RayReconstruction) {
        timer = gpu_timer_begin(frame.timers, frame.cmd, "guides");
        guides_draw(enlarging_.guides, frame.cmd, gbuffer_, hdr_, frame_data + offsetof(FrameData, view), frame_data + offsetof(FrameData, motion), scene,
                    static_cast<ReflectionGuide>(settings_.reflections), now.mistake);
        gpu_timer_end(frame.timers, frame.cmd, timer);
    }
    // From where the sun's rays will start on coarse meshes. The path tracer finds that out by itself.
    if (coarse_ && now.sun_shines && now.picture != Picture::FreshPaths) {
        timer = gpu_timer_begin(frame.timers, frame.cmd, "find rise");
        find_rise_draw(find_rise_, frame.cmd, frame_data + offsetof(FrameData, view), scene, gbuffer_, hdr_, now.light.to_sun, now.mistake);
        gpu_timer_end(frame.timers, frame.cmd, timer);
        if (!lit_by_paths(now.picture)) compute_barrier(frame.cmd);      // the paths begin with one
    }
    // book-begin: side-by-side
    // Everything that sends rays runs side by side: first what lights the surfaces, then
    // what lights the air. (The other way round the paths took longer.) One wait for all.
    // The clouds have few threads, but each waits for memory many times in a row: they begin with the paths.
    if (now.picture == Picture::FreshPaths) {
        paint_clouds(now);
        trace_paths(now);   // overwrites hdr_, glow included
    } else if (lit_by_paths(now.picture)) {
        trace_light(now, data.view);
    } else {
        paint_clouds(now);
        timer = gpu_timer_begin(frame.timers, frame.cmd, "lighting");
        lighting_draw(lighting_, frame.cmd, frame_data, scene, gbuffer_, hdr_, in_day() || sky_.made_night || sky_.made_space ? environment_ref(environment_now(sky_, settings_)) : EnvironmentRef{}, data.options.y);
        gpu_timer_end(frame.timers, frame.cmd, timer);
    }
    air_.fog.beams_apart = lit_by_paths(now.picture) && realtime_.lays_over;       // the beams of lamps go wherever their light on surfaces goes
    air_trace(*gpu_, air_, now, gbuffer_, hdr_, settings_, (fast() & kSmallGroups) != 0);
    if (now.mistake != kBreakNobodyWaits) compute_barrier(frame.cmd);
    FilteredLight light;
    if (lit_by_paths(now.picture)) light = put_together(now, data.view, frame_data);
    // book-end: side-by-side
    // book-end: passes
    air_add_fog(air_, now, gbuffer_, hdr_);
    if (now.shadows_apart) find_shadows(now, light);
}

// book-begin: light-by-paths
// The other way to light the G-buffer: noisy paths, a filter, and then the
// picture put together. The upscaler follows as always.
void ModelScene::trace_light(const ThisFrame& now, const ViewRays& view)
{
    const SceneFrame& frame = now.frame;
    realtime_.show_unwritten = settings_.add_up;
    const Guides* const guides = enlarging_.kind == UpscalerKind::RayReconstruction ? &enlarging_.guides : nullptr;
    const bool lake = lake_ && !now.scene.lake_areas.empty();
    if (lake) lake_guides_wanted(lake_now(now), guides);
    const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "paths");
    realtime_paths_draw(*gpu_, realtime_, frame.cmd, frame.slot, now.scene, gbuffer_, hdr_, view, now.light,
                        now.number, now.realtime, [&] {
        // Beside the paths, and before the clouds: those are painted into the picture whose marks tell where the water is.
        if (lake) {
            lake_light(*gpu_, *lake_, lake_now(now), realtime_, realtime_features(now.realtime, now.scene, false), now.scene, gbuffer_, hdr_, view, frame_data_[frame.slot].address + offsetof(FrameData, motion), guides,
                       now.scene.lake_areas.front());
        }
        paint_clouds(now);
    });
    gpu_timer_end(frame.timers, frame.cmd, timer);
}

FilteredLight ModelScene::put_together(const ThisFrame& now, const ViewRays& view, VkDeviceAddress frame_data)
{
    const SceneFrame& frame = now.frame;
    uint32_t timer = 0;
    if (enlarging_.kind == UpscalerKind::RayReconstruction) {
        if (lake_ && !now.scene.lake_areas.empty()) lake_guides_ready(lake_now(now), &enlarging_.guides);
        if (clear_) {
            guides_clear(enlarging_.guides, frame.cmd, gbuffer_, hdr_, realtime_.signals, now.scene, frame_data + offsetof(FrameData, view),
                         frame_data + offsetof(FrameData, motion), now.mistake);
        }
        guides_panes(enlarging_.guides, frame.cmd, gbuffer_, hdr_, realtime_.signals.pane, now.scene);
    }
    FilteredLight filtered = unfiltered(realtime_);
    // Ray Reconstruction wants the noise and removes it itself.
    if (settings_.denoise && now.picture == Picture::RealTime && enlarging_.kind != UpscalerKind::RayReconstruction) {
        const DenoiserInputs inputs = {
            .signals = &realtime_.signals,
            .gbuffer = &gbuffer_,
            .hdr = &hdr_,
            .now = {.frame = frame.index,
                    .view = view,
                    .jitter = enlarging_.jitter,
                    .mirrors = now.realtime.mirrors,
                    .panes = panes_,
                    .sun_radius = now.light.to_sun.w,
                    .reset = now.number == 0 && now.mistake != kBreakDenoiserIgnoresCut},
        };
        DenoiserSettings filter = settings_.denoiser;
        filter.mistake = now.mistake;
        timer = gpu_timer_begin(frame.timers, frame.cmd, "denoise");
        filtered = denoise(*gpu_, denoiser_, frame.cmd, frame.slot, frame.timers, inputs, filter);
        gpu_timer_end(frame.timers, frame.cmd, timer);
    }

    timer = gpu_timer_begin(frame.timers, frame.cmd, "compose");
    if (!realtime_compose(*gpu_, realtime_, frame.cmd, frame.slot, gbuffer_, hdr_, filtered, settings_.view == kShadowView ? 0 : static_cast<uint32_t>(settings_.view), settings_.add_up)) {
        log_error("cannot put the picture together");
    }
    gpu_timer_end(frame.timers, frame.cmd, timer);
    return filtered;
}
// book-end: light-by-paths

// book-begin: moving-shadows
// The shadows of moving things are not in the light that denoisers and upscalers
// remember. How dark they are is found here, before the upscaler, and laid over what
// comes out of it (base/moving_shadows.h).
void ModelScene::find_shadows(const ThisFrame& now, const FilteredLight& light)
{
    const SceneFrame& frame = now.frame;
    MovingShadowSettings settings = settings_.shadows;
    settings.mistake = now.mistake;
    settings.show = settings_.view == kShadowView;
    const MovingShadowNow moment = {.frame = frame.index, .view = now.view, .jitter = enlarging_.jitter, .output = enlarging_.output, .reset = now.number == 0, .panes = panes_};
    moving_shadows_find(*gpu_, shadows_, frame.cmd, frame.slot, frame.timers, gbuffer_, realtime_.signals, light, hdr_, moment, settings);
}
// book-end: moving-shadows

// book-begin: lens
// Between the finished light and the film. The debug views are no photographs.
LensLight ModelScene::through_the_lens(const ThisFrame& now, const GpuImage& lit)
{
    const SceneFrame& output = now.output;
    LensLight lens;
    // Areas are made alike around the brightness that the eye has seen. So it looks for them as well, even where it decides nothing.
    const float strength = asked_.areas ? local_tone_now(sky_, settings_) : 0.0f;
    const bool areas = strength > 0.0f && settings_.view == 0, automatic = settings_.auto_exposure && settings_.view == 0;
    const bool white = settings_.metering.white > 0.0f && settings_.view == 0;
    if (automatic || areas || white) {
        const uint32_t timer = gpu_timer_begin(output.timers, output.cmd, "exposure");
        ExposureSettings settings = exposure_settings_checked(settings_.metering);
        settings.mistake = now.mistake;
        if (!automatic) settings.strength = 0.0f;
        settings.least += settings.strength * stops_of_the_hour(sky_, settings_);      // the limits are meant for a picture exposed for its hour
        settings.most += settings.strength * stops_of_the_hour(sky_, settings_);
        const VkDeviceAddress factor = auto_exposure_draw(*gpu_, metered_, output.cmd, output.slot, lit, settings, output.dt, now.number == 0);
        if (automatic) lens.exposure = factor;
        if (white) lens.white = exposure_white(metered_);
        gpu_timer_end(output.timers, output.cmd, timer);
    } else {
        metered_.fresh = true;
    }
    if (asked_.glow && settings_.view == 0) {
        BloomSettings bloom = settings_.bloom;
        bloom.mistake = now.mistake;
        lens.glow = &bloom_draw(bloom_, output.cmd, lit, bloom, output.timers);
        lens.glow_share = bloom.share;
        lens.glow_added = now.mistake == kBreakBloomAdds;
    }
    if (areas) {
        const uint32_t timer = gpu_timer_begin(output.timers, output.cmd, "local tone");
        const LocalToneLight light = {.glow = lens.glow, .glow_share = lens.glow_share, .glow_added = lens.glow_added, .stops = now.exposure, .automatic = automatic, .white = white, .eye = exposure_eye(metered_)};
        lens.areas = &local_tone_draw(local_tone_, output.cmd, lit, {.strength = strength, .mistake = now.mistake}, light);
        gpu_timer_end(output.timers, output.cmd, timer);
    }
    return lens;
}
// book-end: lens

// ---- What paths are told -----------------------------------------------------------

PathSettings ModelScene::path_settings() const
{
    const auto count = [](int n) { return static_cast<uint32_t>(std::max(n, 0)); };
    return {
        .bounces = count(settings_.bounces),
        .samples = count(settings_.samples),
        .samples_per_frame = count(settings_.samples_per_frame),
        .seed = count(settings_.seed),
        .most_light = settings_.most_light,
        .mistake = count(settings_.mistake),
        .features = fast(),
        .light_candidates = settings_.choose_lights && lights_.count > 0 ? count(settings_.light_candidates) : 0,
        .furnace = settings_.furnace,
        .sun_by_chance = settings_.sun_by_chance,
    };
}

// One noisy picture of its own per frame, with other random numbers each time
// and through the centres of the pixels: the jitter is in the projection.
PathSettings ModelScene::fresh_path_settings() const
{
    PathSettings settings = path_settings_one_frame(path_settings(), hdr_.extent);
    settings.seed = settings.seed * 0x10000u + static_cast<uint32_t>(since_cut_);
    settings.centred = true;
    return settings;
}

RealtimeSettings ModelScene::wanted_realtime(bool lamps, UpscalerKind upscaler, bool shadows_apart) const
{
    RealtimeSettings settings = settings_.realtime;
    settings.seed = static_cast<uint32_t>(std::max(settings_.seed, 0));
    settings.mistake = static_cast<uint32_t>(settings_.mistake);
    settings.features = fast();
    settings.panes = panes_;
    settings.moving_shadows = shadows_apart;
    settings.free_apart = settings_.lamps_apart && upscaler == UpscalerKind::RayReconstruction && !settings_.add_up;      // nobody else can lay it over
    if (!settings_.choose_lights || !lamps) settings.light_candidates = settings.later_candidates = 0;
    // Flames cannot be found by chance: no ray hits them. And the mean of many frames keeps to one way.
    if (settings.lamps_by_chance == 1 && (!lamps || settings_.add_up || (burns() && air_.flame_lamps > 0) || !(daylight_now(sky_, settings_) >= kOutshines * std::max(lights_.brightest, 1e-6f)))) settings.lamps_by_chance = 0;
    // The mean of many frames is to be exact. And Ray Reconstruction is told of
    // the mirror, not of what stands in it; with less noise than it expects its
    // picture got worse (error 8.1 -> 9.4 of 255, 2026-12-22).
    settings.mirrors = settings.mirrors && !settings_.add_up && upscaler != UpscalerKind::RayReconstruction;
    return settings;
}

// Other light than a frame ago. No mean of many frames may hold both: neither the reference's nor that of the real-time paths.
void ModelScene::sums_begin_again()
{
    paths_.used = false;
    realtime_.in_sum = 0;
}

// Said once: whoever waits for a reference that gets better shall know why it does not.
void ModelScene::reference_restarts(const char* why, const char* what_stops)
{
    if (picture() != Picture::Reference || told_about_clock_) return;
    log_warn("{}, so the reference starts again in every frame; --set time=<seconds> stops {}", why, what_stops);
    told_about_clock_ = true;
}

// Nobody shall wonder why a large picture looks different.
void ModelScene::tell_less(const std::string& less)
{
    if (less == less_) return;
    less_ = less;
    if (!less.empty()) log_warn("{}x{} pixels are too many for these settings: {}", hdr_.extent.width, hdr_.extent.height, less);
}

// ---- After a frame, and beside it --------------------------------------------------

constexpr uint32_t kScreenshotSamples = 64;

uint32_t ModelScene::least_frames() const
{
    if (adding_up()) return settings_.samples > 0 ? static_cast<uint32_t>(settings_.samples) : kScreenshotSamples;   // one per frame
    if (enlarging_.kind == UpscalerKind::RayReconstruction && (path_tracing() || realtime())) return kRayReconstructionJitters;
    if (!path_tracing()) return 1;
    const PathSettings settings = path_settings();
    return path_frames(hdr_.extent, settings, settings.samples > 0 ? settings.samples : kScreenshotSamples);
}

// The last frame's light, before exposure and tone mapping.
bool ModelScene::read_light(Gpu& gpu, FloatImage& out)
{
    if (adding_up()) {
        if (realtime_.dropped > 0) {
            log_error("{} paths were dropped: the light cannot be read exactly", realtime_.dropped);
            return false;
        }
        if (realtime_.in_sum == 0 || !hdr_read_back(gpu, realtime_.sum, VK_IMAGE_LAYOUT_GENERAL, out)) return false;
        for (float& value : out.rgb) value /= static_cast<float>(realtime_.in_sum);
        return true;
    }
    if (picture() != Picture::Reference) {
        const GpuImage& lit = enlarging_.kind == UpscalerKind::None ? hdr_ : enlarging_.picture;
        return hdr_read_back(gpu, lit, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, out);
    }
    // The sum rather than hdr_, whose 16 bits are too coarse to find a small
    // error. The limit on the work per frame may have ended the last frame in
    // the middle of a sample, so each pixel knows how many it has had.
    pathtracer_collect(gpu, paths_);
    if (paths_.dropped > 0) {
        log_error("{} samples were dropped: the light cannot be read exactly", paths_.dropped);
        return false;
    }
    std::vector<float> samples;
    if (paths_.progress.sample == 0 || !hdr_read_back(gpu, paths_.sum, VK_IMAGE_LAYOUT_GENERAL, out, &samples)) return false;
    for (size_t i = 0; i < out.rgb.size(); ++i) out.rgb[i] /= samples[i / 3];
    return true;
}

void ModelScene::ui()
{
    PanelFacts facts = {
        .width = hdr_.extent.width,
        .height = hdr_.extent.height,
        .too_large = less_,
        .no_dlss = enlarging_.no_dlss,
        .no_reconstruction = enlarging_.no_reconstruction,
        .objects = model_.draws.size(),
        .drawn = drawn_,
        .much_to_draw = placed_triangles_ > kMostTrianglesDrawn,
        .moves = moves(),
        .travels = travels(),
        .faces = !moving_.glances.faces.empty(),
        .people = moving_.animation.people != nullptr,
        .clock = static_cast<float>(clock_),
        .lamps = lights_.count > 0,
        .lamp_regions = lights_.regions.buffer != VK_NULL_HANDLE,
        .samples = paths_.progress.sample,
        .dropped = paths_.dropped,
        .fast_by_itself = fast_by_itself_,
        .fast_built = fast_built_,
        .micromaps = accel_.micromap != VK_NULL_HANDLE,
        .photograph = !sky_.photograph.empty(),
        .night = sky_.made_night.has_value(),
        .sun_height = glm::degrees(std::asin(sky_.moment.to_sun.y)),
        .hour_stops = sky_.moment.stops,
        .eye_stops = metered_.stops,
        .areas_now = local_tone_now(sky_, settings_),
        .old = ages_.data.things != 0,
        .can_rain = can_rain(air_),
        .steam = !air_.plumes.empty(),
        .fire = !air_.particles.lines.empty(),
        .gusts = air_.particles.lines.wind != glm::vec2(0),
        .pool = pool_.has_value(),
    };
    for (const AnimationClip& clip : moving_.animation.clips) facts.clip = std::max(facts.clip, clip.length);
    if (const std::optional<double> moment = model_panel(settings_, facts)) clock_ = *moment;
}

bool ModelScene::set(std::string_view name, float value)
{
    realtime_.in_sum = 0;       // of nothing but frames with the same settings; the reference compares them itself
    return model_setting_set(settings_, name, value);
}

void ModelScene::destroy(Gpu& gpu)
{
    // First whatever is still being made: from the model, with our layouts.
    opening_.reset();
    finisher_.reset();                      // it tells the stream what is ready
    if (stream_) {
        const TextureStream::Facts facts = stream_->facts();
        log_info("textures on the way: {} exchanged ({} of them were uncompressed), {:.1f} MiB read, at most {:.2f} MiB copied in a frame; at the end {} coarser than wanted, {} levels less than wanted for all", facts.exchanged, facts.renewed,
                 static_cast<double>(facts.fetched) / 1048576, static_cast<double>(facts.most_in_a_frame) / 1048576, facts.behind, facts.coarser);
        log_info("textures before one's eyes: all there after {:.2f} s, then too coarse at {} of {} looks, at most {} at once; {} on the card for {:.1f} MiB, a thought took {:.1f} ms at most, a frame gave {:.2f} (frame {})", facts.opened,
                 facts.late, facts.thoughts, facts.most_late, model_.textures.size(), static_cast<double>(facts.bytes) / 1048576, facts.longest_thought, facts.longest_frame, facts.longest_at);
        const GpuMemory memory = gpu_memory(gpu);
        log_info("textures and all else: {} MiB of the card are held, {} of them in use", memory.blocks >> 20, memory.used >> 20);
        stream_->destroy(gpu);
        stream_.reset();
    }
    if (growing_.any()) {
        const Growing::Facts& grown = growing_.facts();
        log_info("grown around the camera: {} things now, at most {}, chosen anew {} times; that took {:.2f} ms at most beside the frames, and a frame {:.2f} ms to wait for it and {:.2f} to hand it in; late in {} frames; around {:.1f} {:.1f} they are {:016x}", grown.there, grown.most,
                 grown.steps, grown.chosen_in, grown.waited, grown.handed_in, grown.late, grown.around.x, grown.around.y, grown.sum);
    }
    comings_.destroy(gpu);
    meshes_.destroy(gpu);
    enlarging_destroy(gpu, enlarging_);     // NVIDIA's library goes before everything it was handed
    raster_destroy(gpu, raster_);
    lighting_destroy(gpu, lighting_);
    pathtracer_destroy(gpu, paths_);
    realtime_paths_destroy(gpu, realtime_);
    denoiser_destroy(gpu, denoiser_);
    moving_shadows_destroy(gpu, shadows_);
    tonemap_destroy(gpu, tonemap_);
    local_tone_destroy(gpu, local_tone_);
    bloom_destroy(gpu, bloom_);
    auto_exposure_destroy(gpu, metered_);
    water_destroy(gpu, water_);
    if (lake_) lake_destroy(gpu, *lake_);
    lake_.reset();
    find_rise_destroy(gpu, find_rise_);
    air_destroy(gpu, air_);
    sky_motion_destroy(gpu, sky_motion_);
    image_destroy(gpu, hdr_);
    gbuffer_destroy(gpu, gbuffer_);
    gbuffer_rays_destroy(gpu, gbuffer_rays_);
    free_lamps_destroy(gpu, free_pass_);
    effects_destroy(gpu, effects_);
    world_rays_destroy(gpu, world_rays_);
    for (GpuBuffer& buffer : frame_data_) buffer_destroy(gpu, buffer);
    ages_destroy(gpu, ages_);
    surroundings_destroy(gpu, sky_);
    fast_triangles_destroy(gpu, triangles_);
    moving_destroy(gpu, moving_buffers_);
    skinning_destroy(gpu, skinning_);
    sway_destroy(gpu, sway_);
    light_list_destroy(gpu, lights_);
    accel_destroy(gpu, accel_);
    model_destroy(gpu, model_);
    image_destroy(gpu, white_);
    if (sampler_) vkDestroySampler(gpu.device, sampler_, nullptr);
    sampler_ = VK_NULL_HANDLE;
    texture_table_destroy(gpu, table_);
}

}   // namespace

std::unique_ptr<Scene> make_model_scene()
{
    return make_stage({});
}

std::unique_ptr<Stage> make_stage(StageWish wish)
{
    return std::make_unique<ModelScene>(std::move(wish));
}
