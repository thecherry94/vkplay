#include "scenes/model/model_scene.h"

#include "scenes/model/gbuffer_rays.h"

#include "base/accel.h"
#include "base/assets.h"
#include "base/auto_exposure.h"
#include "base/bloom.h"
#include "base/compute.h"
#include "base/compute_images.h"
#include "base/day_sky.h"
#include "base/denoiser.h"
#include "base/dlss.h"
#include "base/dlss_rr.h"
#include "base/fast_paths.h"
#include "base/fog.h"
#include "base/pane_drops.h"
#include "base/rain.h"
#include "base/steam.h"
#include "base/frustum.h"
#include "base/gbuffer.h"
#include "base/guides.h"
#include "base/hdr_readback.h"
#include "base/laps.h"
#include "base/pipeline_batch.h"
#include "base/light_list.h"
#include "base/log.h"
#include "base/model.h"
#include "base/model_copies.h"
#include "base/motion.h"
#include "base/moving.h"
#include "base/moving_shadows.h"
#include "base/night_sky.h"
#include "base/panes.h"
#include "base/particles.h"
#include "base/pathtracer.h"
#include "base/people.h"
#include "base/pipeline.h"
#include "base/skinning.h"
#include "base/presenter.h"   // kFramesInFlight
#include "base/realtime_paths.h"
#include "base/taa.h"
#include "base/texture_finisher.h"
#include "base/tonemap.h"
#include "base/unwatched.h"
#include "base/upscaler.h"
#include "base/wind.h"
#include "base/world_rays.h"
#include "base/vk_util.h"
#include "base/water.h"

#include <imgui.h>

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
#include <utility>
#include <vector>

namespace {

constexpr const char* kDefaultModel = "models/test_scene.gltf";

// Must match FrameData in model_frame.slang.
struct FrameData {
    glm::mat4 view_proj;
    ViewRays view;
    glm::vec4 to_sun, sun_light;
    glm::uvec4 options;
    MotionCamera motion;
    glm::vec4 jitter;   // xy: pixels, z: added to the texture level
    glm::vec4 night_zenith, night_horizon, night_ground;   // SkyColours
    RainData rain;
    VkDeviceAddress water;
    glm::uvec2 pool;
    AirNearData air;
    CloudShade shade;
};
static_assert(offsetof(FrameData, air) % 16 == 0);

// Deliberate mistakes of this file, for tests: the sun shines at night; a
// changed sky goes unnoticed.
constexpr int kBreakSunAtNight = 118, kBreakOldSky = 119;
// Sums of many frames go on although the hour has changed.
constexpr int kBreakSumsGoOn = 404;
// The picture is put together before its light is there. No picture need show that, but validation does.
constexpr int kBreakNobodyWaits = 341;
// View rays do not wait until the top level of this frame is built. As above.
constexpr int kBreakRaysTooEarly = 366;

// Must match Push in model.slang.
struct Push {
    VkDeviceAddress frame, vertices, instance, material, movement, own_way;
};

// Must match Push in lighting.slang.
struct LightingPush {
    VkDeviceAddress frame;
    VkDeviceAddress vertices, indices, instances, materials;   // SceneRef in raytrace.slang
    uint32_t first_row, row_count;
    EnvironmentRef night;   // empty by day
};
static_assert(sizeof(LightingPush) == 112);

constexpr float kRealSunSize = 0.53f;   // degrees

glm::vec3 direction_at(float azimuth, float elevation)
{
    const float a = glm::radians(azimuth), e = glm::radians(elevation);
    return {std::sin(a) * std::cos(e), std::sin(e), std::cos(a) * std::cos(e)};
}

constexpr int kLastSurfaceView = 8, kShadowView = 18, kLastView = kShadowView;
constexpr uint32_t kSceneBinding = kGBufferFirstFreeBinding;
constexpr int kMaxShadowRays = 64;
constexpr uint64_t kMaxRaysPerFrame = 600'000'000;   // 64 per pixel at 3840x2160

// Rays each pixel really gets. The one place that decides it: a number typed
// into a slider arrives unchecked, and an absurd one would keep the GPU busy
// until the system resets it.
uint32_t rays_per_pixel(float sun_size, int wanted, VkExtent2D extent)
{
    if (!(sun_size > 0.0f)) return 1;
    const uint64_t pixels = std::max<uint64_t>(uint64_t{extent.width} * extent.height, 1);
    const uint64_t most = std::max<uint64_t>(kMaxRaysPerFrame / pixels, 1);
    return static_cast<uint32_t>(std::min<uint64_t>(static_cast<uint64_t>(std::clamp(wanted, 1, kMaxShadowRays)), most));
}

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
    {"fast without triangles", kFast & ~kCompactHits},   // and so without cones, which need them
    {"fast without cones", kFast & ~kTextureCones},
    {"fast without small groups", kFast & ~kSmallGroups},
    {"fast with roulette", kFast | kEarlyRoulette},
    {"only bands", kBandsTogether},
    {"only triangles", kCompactHits},
    {"only triangles, cones", kCompactHits | kTextureCones},
    {"only roulette", kEarlyRoulette},
};
// book-end: sweep

class ModelScene final : public Scene {
public:
    bool create(Gpu& gpu, const SceneInit& init) override;
    bool resize(Gpu& gpu, VkExtent2D extent) override;
    bool draw(const SceneFrame& frame) override;
    void ui() override;
    bool set(std::string_view name, float value) override;
    bool set_realtime(std::string_view name, float value);
    CameraPose start_pose() const override { return start_; }
    bool answers_rays() const override { return true; }
    std::span<const WorldHit> answers(uint32_t slot) override { return world_rays_answers(*gpu_, world_rays_, slot); }
    uint32_t least_frames() const override;
    bool read_light(Gpu& gpu, FloatImage& out) override;
    void destroy(Gpu& gpu) override;

private:
    bool create_all(Gpu& gpu, const SceneInit& init);
    bool create_passes(Gpu& gpu, VkFormat target);
    void begin_beside(Gpu& gpu);
    void rain_on_panes(Gpu& gpu);
    bool create_for_rays(Gpu& gpu);
    void tell_sizes(Gpu& gpu) const;
    bool make_images(Gpu& gpu, VkExtent2D output);
    bool create_pipelines(Gpu& gpu);
    bool create_lighting(Gpu& gpu);
    void draw_geometry(const SceneFrame& frame, VkDeviceAddress frame_data);
    VkDeviceAddress frame_data_address(const SceneFrame& frame) const { return buffer_address(*gpu_, frame_data_[frame.slot]); }
    void light(const SceneFrame& frame, VkDeviceAddress frame_data);
    void rasterize(const SceneFrame& frame, const SceneFrame& output, const ViewRays& view, const PathLight& light);
    void trace_paths(const SceneFrame& frame, const ViewRays& view, const PathLight& light);
    void trace_light(const SceneFrame& frame, const ViewRays& view, const PathLight& light, const std::function<void()>& first);
    void put_together(const SceneFrame& frame, const ViewRays& view, const PathLight& light);
    PathScene path_scene();
    WaysRef ways();
    AirNearData air_now() const { return in_day() && air_on_ ? moment_.air : AirNearData{}; }
    bool moves() const { return !moving_.objects.empty() || sways(); }     // something in this scene can
    bool sways() const { return moving_.swaying > 0; }        // at least in the wind
    bool deforms() const { return !moving_.skins.empty(); }   // and some of it is bent by joints
    bool bends() const { return deforms() || !model_.sway.jobs.empty(); }   // by joints or by the wind
    bool move_things(const SceneFrame& frame);
    // Views 1 to 8 show the G-buffer, whichever renderer is chosen; those from
    // 9 on show parts of the real-time paths.
    bool path_tracing() const { return renderer_ == 1 && view_ == 0; }
    bool realtime() const { return renderer_ == 2 && (view_ == 0 || view_ > kLastSurfaceView); }
    bool adding_up() const { return realtime() && add_up_; }
    // Light is traced through panes, and then they do not belong into the
    // G-buffer. Where it is not, they are plates.
    bool sees_through() const { return path_tracing() || realtime(); }
    // Every frame a new picture for Ray Reconstruction, instead of one that
    // gets better the longer nothing changes.
    bool fresh_paths() const { return path_tracing() && kind_ == UpscalerKind::RayReconstruction; }
    bool travels() const { return moving_.first_traveller != UINT32_MAX; }  // and even leave its place
    bool shadows_apart() const { return moving_shadows_ && travels() && realtime() && (view_ == 0 || view_ == kShadowView) && !adding_up(); }
    // Ray Reconstruction wants the noise and removes it itself.
    bool own_denoiser() const { return denoise_ && !adding_up() && kind_ != UpscalerKind::RayReconstruction; }

    // Upscaling: everything up to the light is drawn at `render_size()`, tone
    // mapping happens at the size of the output.
    struct Upscaling {
        UpscalerKind kind = UpscalerKind::None;
        int quality = 0;
        float scale = 1.0f;
        bool paths = false;   // Ray Reconstruction of path-traced light: without it there is no upscaling at all
        bool realtime = false, sum = false;   // the images of renderer 2 are needed; the exact sum too
        bool glow = false, fog = false;    // and those of the bloom and the fog
        bool operator==(const Upscaling&) const = default;
        // The images of these two stand alone: nobody else has to begin again.
        bool only_effects_differ(Upscaling other) const
        {
            other.glow = glow;
            other.fog = fog;
            return *this == other;
        }
    };
    bool make_bloom_images(Gpu& gpu) { return bloom_resize(gpu, asked_.glow ? output_size_ : VkExtent2D{}, bloom_); }
    bool make_fog_images(Gpu& gpu) { return fog_resize(gpu, asked_.fog ? hdr_.extent : VkExtent2D{}, fog_); }
    Upscaling wanted_upscaling() const;
    UpscalerKind upscaler() const { return kind_; }
    VkExtent2D render_size() const { return hdr_.extent; }
    template <typename T>
    bool start(std::unique_ptr<T>& upscaler, std::unique_ptr<T> (*create)(Gpu&, std::string&, bool), const char* name,
               bool& failed, VkExtent2D output, VkExtent2D& render);
    bool prepare_upscaling(const SceneFrame& output);
    SceneFrame at_render_size(const SceneFrame& output);
    void add_motion(const SceneFrame& frame, FrameData& data);
    const GpuImage& upscale(const SceneFrame& frame);
    bool reconstruct(const SceneFrame& frame, const UpscalerInputs& inputs);
    bool air_shows() const;
    FogSettings fog_now() const;
    void trace_air(const SceneFrame& frame, const SceneFrame& output, const ViewRays& view, const PathLight& light);
    void add_fog(const SceneFrame& frame);
    void flicker(VkCommandBuffer cmd);
    void find_shadows(const SceneFrame& frame, const ViewRays& view);
    void lay_shadows(const SceneFrame& frame, const GpuImage& picture);
    // Drops need the depth of what is seen; the reference has none.
    bool rains() const { return rain_amount_ > 0.0f && !rain_failed_ && !rain_map_.squares.empty(); }
    // For whoever asks a surface; with nothing in it unless it rains.
    RainData rain_now() const
    {
        const float rings = rains() && rings_ != 0 && !rings_after() ? rain_amount_ : 0.0f;
        return rings > 0.0f || wetness() > 0.0f ? rain_data(*gpu_, rain_, rings, clock_, static_cast<uint32_t>(break_), wetness()) : RainData{};
    }
    // Rain makes wet, unless --set wet says otherwise; and things may be wet after the rain.
    float wetness() const { return rain_failed_ || rain_map_.squares.empty() ? 0.0f : wet_ >= 0.0f ? wet_ : rain_amount_ > 0.0f ? 1.0f : 0.0f; }
    // Rings are drawn over the finished picture where it is known how far away
    // mirrored things are; elsewhere they are a matter of the surfaces.
    bool rings_after() const
    {
        return rains() && rings_ == 1 && view_ == 0 && !adding_up() && mirrors_known();
    }
    // Whether it is known how far away the thing is that one sees in a mirror, and by whom.
    bool mirrors_known() const
    {
        if (kind_ == UpscalerKind::RayReconstruction) return reflections_ && (realtime() || fresh_paths());
        return realtime() && realtime_settings_checked(wanted_realtime(), hdr_.extent).mirrors;
    }
    MirrorDistance mirror_distance() const
    {
        if (!mirrors_known()) return {};
        return kind_ == UpscalerKind::RayReconstruction ? MirrorDistance{&guides_.reflection_distance, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, true}
                                                        : MirrorDistance{&realtime_.signals.mirror_place};
    }
    bool burns() const { return particles_on_ && !particles_.lines.empty(); }
    RainData rain_falling();
    void add_rain(const SceneFrame& output, const ViewRays& drawn, const GpuImage& lit);
    bool steams() const { return !plumes_.empty() && steam_settings_.amount > 0.0f; }
    LensLight through_the_lens(const SceneFrame& output, const GpuImage& lit);
    std::optional<NightSky> wanted_night() const;
    void sums_begin_again();
    bool surroundings_changed() const;
    bool make_surroundings(Gpu& gpu);
    // The sky of day_sky.h, if there is a time of day and no photograph.
    bool in_day() const { return time_of_day_ >= 0.0f && photograph_.empty(); }
    glm::vec3 to_light() const { return in_day() ? moment_.to_light : direction_at(sun_azimuth_, sun_elevation_); }     // sun or moon
    DaySettings day_settings() const;
    void light_the_day(const SceneFrame& frame);
    EnvironmentRef surroundings() { return environment_ref(*gpu_, in_day() ? day_.environment : environment_); }
    // On top of the exposure somebody chose: what the hour asks for. Not for the debug views of surfaces.
    float exposure_of_the_hour() const { return in_day() && (view_ == 0 || view_ > kLastSurfaceView) ? moment_.stops : 0.0f; }
    // An exposure that is measured already does its share of it.
    float given_exposure() const { return exposure_of_the_hour() * (auto_exposure_ && view_ == 0 ? 1.0f - exposure_settings_checked(exposure_settings_).strength : 1.0f); }
    // All of it together, for whoever wants to know how bright a thing will be shown. The measured part is that of a few frames ago.
    float stops_now() const { return exposure_ + given_exposure() + (auto_exposure_ ? metered_.stops : 0.0f); }

    Gpu* gpu_ = nullptr;
    TextureTable table_;
    GpuImage white_;
    VkSampler sampler_ = VK_NULL_HANDLE;
    Model model_;
    SceneAccel accel_;
    uint64_t placed_triangles_ = 0;           // in the scene, each copy counted
    std::unique_ptr<ModelData> data_;         // until the structures are built
    Laps loading_;                            // what took how long until then
    // What is made meanwhile on other threads, from data_. All of it is waited for in create_for_rays.
    struct Weather {
        RainMap map;
        std::vector<Drip> drips;
        Laps laps;
    };
    std::future<Weather> weather_made_;
    std::future<LightListMade> lamps_made_;
    std::future<CompactTriangles> triangles_made_;
    std::future<DayMade> day_made_;           // needs nothing but the settings
    std::optional<PipelineBatch> pipelines_made_;
    std::function<void(const std::string&)> tell_;        // SceneInit::tell, until the first frame
    struct Reconstruction {
        std::unique_ptr<RayReconstruction> started;
        std::string why_not;
    };
    std::future<Reconstruction> reconstruction_made_;
    std::optional<TextureFinisher> finisher_; // goes on while frames are drawn
    FastTriangles triangles_;                 // only if asked for at the start
    bool panes_ = false;                      // there is thin glass
    bool clear_ = false;                      // there are clear bodies: solid glass, water
    bool leaves_ = false;                     // light goes through some things, or they have no skin
    std::optional<Pool> pool_;                // one of them, with a surface that moves
    MaterialData water_material_;
    Water water_;
    VkDeviceAddress water_now_ = 0;           // WaterData of this frame
    uint32_t pool_material_ = 0;              // see mark_pool
    std::vector<VkRect2D> clear_areas_, pool_areas_;      // where on the screen clear bodies may be, and the water of the pool
    bool waves_ = true, sun_by_chance_ = false;
    std::vector<VkRect2D> pane_areas_;        // where on the screen, in this frame,
    std::vector<PaneShape> pane_shapes_;      // and what light has to pass in the world
    PaneSheets pane_sheets_;                  //   in this frame
    MovingScene moving_;                      // what moves by itself; empty in most scenes, as are the buffers
    MovingBuffers moving_buffers_;
    Skinning skinning_;
    Sway sway_;
    float breeze_ = 0.8f;           // how hard the wind blows over land: 1 is a fresh breeze
    bool bend_unseen_ = false;                 // --set bend_unseen: also those whom nobody can see (unwatched.h)
    uint32_t refits_ = kRefits;                // --set refits: between two builds of what bends; 0: never anew
    VkAccelerationStructureKHR tlas_ = VK_NULL_HANDLE;   // the scene for rays, in this frame
    double clock_ = 0.0;                      // seconds since the start of the animation
    bool clock_runs_ = false;                 // something moved in the previous frame: things, or steam
    bool told_about_clock_ = false;
    LightList lights_;          // everything that glows, for renderers 1 and 2; may be empty
    Environment environment_;   // light from the surroundings: the computed day or night, or a photograph
    std::filesystem::path photograph_;
    std::optional<NightSky> made_night_;   // what environment_ was made for; nothing: not a night
    SkyColours night_colours_ = {};
    DaySky day_;                  // made when there first is a time of day
    DayMoment moment_;            // of this frame
    double day_hours_ = 0.0;      // how far the day has come since time_of_day_ was set
    double wind_seconds_ = 0.0;   // for how long the wind has carried the clouds
    uint64_t since_start_ = 0;    // frames with a time of day
    VkPipelineLayout layout_ = VK_NULL_HANDLE;
    VkPipeline depth_ = VK_NULL_HANDLE, opaque_ = VK_NULL_HANDLE, masked_ = VK_NULL_HANDLE;
    VkPipeline bent_opaque_ = VK_NULL_HANDLE, bent_masked_ = VK_NULL_HANDLE;       // for skins
    VkPipeline moving_opaque_ = VK_NULL_HANDLE, moving_masked_ = VK_NULL_HANDLE;   // only in scenes that have use for them
    VkDescriptorSetLayout lighting_set_layout_ = VK_NULL_HANDLE;
    VkPipelineLayout lighting_layout_ = VK_NULL_HANDLE;
    VkPipeline lighting_ = VK_NULL_HANDLE;
    GpuBuffer frame_data_[kFramesInFlight];   // one per frame in flight
    GBuffer gbuffer_;
    GBufferRays gbuffer_rays_;
    WorldRays world_rays_;                    // questions of the program, such as where a walker's ground is
    GpuImage hdr_;
    Tonemap tonemap_;
    Bloom bloom_;                 // its images exist while it is used
    AutoExposure metered_;
    Fog fog_;                     // the same
    Steam steam_;
    Particles particles_;                     // fire and sparks, from the file beside the model
    std::vector<Flicker> flickers_;           // and materials whose light goes with them
    uint32_t flame_lamps_ = 0;                // so many of the lamps are flames
    glm::vec4 switched_lamp_ = {};            // see FogSettings
    RainPass rain_;
    std::vector<Drip> drips_;                 // everywhere in the scene
    std::vector<RainedPane> rained_panes_;    // where rain reaches glass; handed on when it first rains
    PaneDrops pane_drops_;
    PathTracer paths_;
    RealtimePaths realtime_;
    Denoiser denoiser_;
    FilteredLight filtered_;      // of this frame, if it is lit by real-time paths
    MovingShadows shadows_;       // exist only if something can move
    CameraPose start_;
    SkyMotion sky_motion_;
    Taa taa_;
    std::unique_ptr<Upscaler> dlss_;   // started when first asked for
    bool dlss_failed_ = false;         // then our own takes its place
    std::unique_ptr<RayReconstruction> reconstruction_;   // the same
    bool reconstruction_failed_ = false;   // then DLSS does, or for path-traced light nothing
    Guides guides_;                    // its images exist while Ray Reconstruction is used
    int reflections_ = static_cast<int>(ReflectionGuide::ThroughMirrors);   // what it is told about mirrors
    bool looks_through() const { return reflections_ == static_cast<int>(ReflectionGuide::ThroughMirrors); }
    Upscaling asked_;                  // what the images were made for
    bool images_ready_ = false;        // and whether that worked
    UpscalerKind kind_ = UpscalerKind::None;   // what is really used
    GpuImage upscaled_;           // HDR, output size; exists while there is an upscaler
    VkExtent2D output_size_ = {};
    uint64_t since_cut_ = 0;      // frames; the jitter starts anew after a cut
    glm::vec2 jitter_ = {}, previous_jitter_ = {};
    glm::vec4 depth_terms_ = {};  // of this frame, see previous_depth_terms
    glm::vec3 depth_of_moved_ = {};

    // Settings, by panel or --set.
    float exposure_ = 0.0f;       // stops; on top of the automatic ones, if they are on
    bool auto_exposure_ = false;
    ExposureSettings exposure_settings_;
    BloomSettings bloom_settings_;
    FogSettings fog_settings_;
    SteamSettings steam_settings_;
    RainMap rain_map_;              // where it can fall; on the GPU once it has rained
    float rain_amount_ = 0.0f, wet_ = -1.0f;    // wet: below 0: as the rain is
    bool rain_failed_ = false;
    // Which of the two when it rains: --set streaks, rings. 2: rings always as
    // a matter of the surfaces, as the reference has them.
    int rings_ = 1;
    bool streaks_ = true, splashes_ = true, drips_on_ = true, pane_drops_on_ = true;
    std::vector<Plume> plumes_;     // from the file beside the model
    bool particles_on_ = false;
    bool wind_on_ = false;          // gusts, from the same file
    ParticleSettings particle_settings_;
    int tonemapper_ = 0, view_ = 0;
    bool culling_ = true;
    bool depth_first_ = true;
    std::optional<bool> view_rays_;           // --set view_rays: the G-buffer by rays; if nobody has said, where there is much to draw
    bool by_view_rays() const { return view_rays_.value_or(placed_triangles_ > kMostTrianglesDrawn); }
    float speed_ = 1.0f;        // of the animation: 0 = everything rests, 1 = as in the file
    float hold_ = -1.0f;        // the moment to show, in seconds; negative: time goes on
    // Only before the scene is created (--set), for measuring what each brings.
    bool compress_textures_ = true;
    std::optional<bool> impatient_;            // --set impatient: show new textures before they are compressed; if nobody has said, only in a window
    ShareTriangles share_triangles_ = ShareTriangles::IfMany;
    bool people_ = false;                      // --set people: whoever people.txt beside the model puts into the streets
    bool glances_ = false;                     // --set glances: they look at the camera for a moment when it comes close
    uint32_t copies_ = 1;                      // --set copies: the model so many times beside each other
    uint32_t animation_ = kAllAnimations;      // --set animation: which of the file's plays; decided when it is loaded
    uint32_t drawn_ = 0;   // objects drawn in the last frame
    float sun_azimuth_ = 47.49f, sun_elevation_ = 36.39f;   // towards (0.6, 0.6, 0.55)
    float sun_strength_ = 3.0f;
    float sun_size_ = 0.0f;     // apparent diameter in degrees; the real one is 0.53
    int shadow_rays_ = 1;       // per pixel; more only matter for a sun with a size
    float sky_ = 1.0f;          // strength of the light from the surroundings
    bool night_ = false;
    NightSky night_sky_;
    float time_of_day_ = -1.0f; // hours; negative: the older sky, whose sun stands where one puts it
    float day_speed_ = 0.0f;    // how many times faster than a real day; 0: time stands still
    bool cloud_shadows_ = false;    // they travel over the land; else the sun is everywhere as bright as for the camera
    CloudShade shade_;              // of this frame
    bool air_on_ = true;        // with a time of day: the air before far things is seen as well
    DaySettings day_place_;     // latitude, day of the year, north, haze
    CloudSettings clouds_;      // their amount is that of night_sky_
    float moon_ = 0.0f;         // strength of the moon, which takes the sun's place at night
    int break_ = 0;             // a deliberate mistake, see lighting.slang and pathtrace.slang
    int renderer_ = 0;          // 0: G-buffer, 1: path tracer, 2: G-buffer lit by real-time paths
    RealtimeSettings realtime_settings_;       // of renderer 2, as is what follows
    DenoiserSettings denoiser_settings_;
    MovingShadowSettings shadow_settings_;
    bool moving_shadows_ = false;
    bool denoise_ = true;
    bool add_up_ = false;       // show the mean of all frames, without a filter: for tests
    int bounces_ = 8, samples_per_frame_ = 1;
    int samples_ = 0;           // per pixel, then stop; 0: 64 in a screenshot, no end in a window
    int seed_ = 0;
    float most_light_ = 0.0f;   // of one path; 0: no limit
    bool furnace_ = false;
    bool choose_lights_ = true;                // --set lights: choose lamps on purpose, not only find them by chance
    std::optional<bool> light_regions_;        // --set light_regions: from a table of the region one stands in
    bool by_region() const { return light_regions_.value_or(renderer_ == 2); }   // the reference stays simple
    int light_candidates_ = 8;                 // points on lamps looked at for each that is chosen
    FastChoice fast_choice_;    // --set fast=... or the panel
    bool fast_by_itself_ = false;   // if nobody has said anything
    FastBuilt fast_built_;      // what was made for it: decided before create
    uint32_t fast() const { return fast_now(fast_choice_, fast_by_itself_ || (renderer_ == 2 && !add_up_), renderer_ == 2, fast_built_); }
    bool sweep_ = false;
    void fast_ui();
    void lens_ui();
    void fog_ui();
    void night_ui();
    void day_ui();
    PathSettings path_settings() const;
    PathSettings fresh_path_settings() const;
    RealtimeSettings wanted_realtime() const { return wanted_realtime(lights_.count > 0, kind_, shadows_apart()); }
    RealtimeSettings wanted_realtime(bool lamps, UpscalerKind upscaler, bool shadows_apart) const;
    void tell_less(const std::string& less);
    std::string less_;          // what is left out because the picture is so large; empty: nothing
    int upscaler_ = 0;          // UpscalerKind
    int quality_ = 1;           // UpscalerQuality, for DLSS and Ray Reconstruction
    float scale_ = 1.0f;        // render size / output size, for our own upscaler
    float mip_bias_ = 0.0f;     // on top of what the scale asks for
};

constexpr uint32_t kScreenshotSamples = 64;
constexpr int kBreakFlamesMissTheHour = 434;   // a deliberate mistake: they are shown with the exposure somebody chose, without that of the hour
constexpr int kBreakGuessesDry = 442;      // a deliberate mistake: begin_beside overlooks the rain
constexpr const char* kReconstruction = "DLSS Ray Reconstruction";

void none_here(const char* upscaler, const std::string& why_not, bool& failed)
{
    log_info("no {}, doing without: {}", upscaler, why_not);
    failed = true;
}

// A setting typed as text to a whole number within limits, whatever it was.
int whole(float value, int least, int most)
{
    if (!(value > static_cast<float>(least))) return least;
    return value < static_cast<float>(most) ? static_cast<int>(value) : most;
}

// A place from which the whole model is in view, or, for a building one can
// stand in, a place inside.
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
    fast_built_ = {true, true, fast_worth_it(gpu.rays_before_ada)};   // all of it can still be made

    // A path as given, or one inside the assets folder.
    std::filesystem::path file = init.model;
    std::error_code ec;
    if (file.empty() || !std::filesystem::is_regular_file(file, ec)) {
        const std::string relative = file.empty() ? kDefaultModel : file.string();
        if (!asset_path(init.assets, relative.c_str(), file)) return false;
    }
    photograph_ = init.environment;
    if (night_ && !photograph_.empty()) log_info("night=1 is ignored: the photograph is the surroundings");
    if (time_of_day_ >= 0.0f && !photograph_.empty()) log_info("time_of_day is ignored: the photograph is the surroundings");
    tell_ = init.tell;
    data_ = std::make_unique<ModelData>();
    const ModelData& data = *data_;
    loading_ = {};
    // Shaders do not depend on the model, but for those of things that move. Others make them while this thread reads the file.
    pipelines_made_.emplace(gpu);
    if (!texture_table_create(gpu, table_) || !create_passes(gpu, init.target_format) ||
        !particles_create(gpu, table_.layout, kHdrFormat, particles_of_model(file), particles_)) return false;
    if (in_day()) day_made_ = std::async(std::launch::async, day_make, day_settings());
    // NVIDIA's library reads its network from the disk. That takes as long as all the rest.
    if (wanted_upscaling().kind == UpscalerKind::RayReconstruction) {
        reconstruction_made_ = std::async(std::launch::async, [&gpu] {
            Reconstruction made;
            made.started = dlss_rr_create(gpu, made.why_not, false);
            return made;
        });
    }
    const PictureSettings pictures = {.bake = true, .compress = compress_textures_ && gpu.bc_textures, .cache = VKPLAY_TEXTURE_CACHE,
                                      .impatient = impatient_.value_or(init.interactive)};
    std::future<PeopleRead> others;
    if (people_) others = std::async(std::launch::async, people_read, file, pictures);
    if (!model_load(file, *data_, pictures, animation_)) return false;
    if (people_) people_join(*data_, others.get(), rain_amount_ > 0.0f, static_cast<uint32_t>(break_));    // damaged: it has said so, and nobody is there
    loading_.lap("file");
    if (!model_copies(*data_, copies_, static_cast<uint32_t>(break_))) return false;
    loading_.lap("copies");
    tell_("handing it to the graphics card");

    plumes_ = plumes_of_model(file);
    flickers_ = flickers_of(particles_.lines, *data_);
    panes_ = model_has_panes(data);
    clear_ = model_has_clear(data);
    leaves_ = model_has_leaves(data);
    if (clear_) pool_ = pool_of_model(file);
    if (pool_) {
        if (const MaterialData* filled = water_in_pool(data, *pool_)) water_material_ = *filled;
        else pool_.reset();
    }
    pane_shapes_ = pane_shapes(data);
    begin_beside(gpu);

    // Entry 0 is white: a material without a texture multiplies by 1.
    const uint8_t white[4] = {255, 255, 255, 255};
    if (!sampler_create(gpu, sampler_) ||
        !texture_create(gpu, white, 1, 1, white_, false) ||
        texture_table_add(gpu, table_, white_.view, sampler_) != 0 || !model_upload(gpu, data, table_, model_) ||
        !make_surroundings(gpu)) {
        return false;
    }
    loading_.lap("upload and sky");
    for (const ModelDraw& draw : model_.draws) placed_triangles_ += draw.index_count / 3;
    if (pool_) pool_material_ = mark_pool(*pool_, model_.draws);
    start_ = pose_for(file, model_.min, model_.max);
    moving_ = moving_scene(*data_, std::move(model_.moving), model_.draws);
    if (moves() && !moving_create(gpu, moving_, model_, moving_buffers_)) return false;
    if (!skinning_create(gpu, moving_, model_, skinning_) || !sway_create(gpu, model_.sway, sway_)) return false;
    if (pool_ && !water_create(gpu, table_, water_)) return false;

    for (GpuBuffer& buffer : frame_data_) {
        if (!buffer_create(gpu, sizeof(FrameData),
                           VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, true, buffer)) {
            return false;
        }
    }
    return sky_motion_create(gpu, sky_motion_, moves()) && create_pipelines(gpu) && gbuffer_rays_create(gpu, table_.layout, moves(), gbuffer_rays_) &&
           world_rays_create(gpu, table_.layout, data_->materials, world_rays_) &&
           (!travels() || moving_shadows_create(gpu, shadows_));
}

bool ModelScene::create_passes(Gpu& gpu, VkFormat target)
{
    return tonemap_create(gpu, target, tonemap_) && bloom_create(gpu, bloom_) && auto_exposure_create(gpu, metered_) &&
           fog_create(gpu, table_.layout, fog_) && steam_create(gpu, table_.layout, steam_) && rain_create(gpu, table_.layout, rain_) &&
           taa_create(gpu, taa_) && create_lighting(gpu) &&
           pathtracer_create(gpu, table_.layout, paths_) && realtime_paths_create(gpu, table_.layout, realtime_) &&
           denoiser_create(gpu, denoiser_) && guides_create(gpu, table_.layout, guides_) &&
           (!in_day() || (day_sky_create(gpu, day_) && ((night_sky_.clouds <= 0.0f && rain_amount_ <= 0.0f) || clouds_create(gpu, day_.clouds))));
}

// book-begin: beside
// Everything that can be done without the graphics card's queue, while this thread uploads the model.
void ModelScene::begin_beside(Gpu& gpu)
{
    const ModelData& data = *data_;
    const auto mistake = static_cast<uint32_t>(break_);
    weather_made_ = std::async(std::launch::async, [&data, mistake] {
        Weather made;
        made.map = rain_map_build(data, mistake);
        made.laps.lap("rain map");
        made.drips = drips_find(data, made.map, mistake);
        made.laps.lap("drips");
        return made;
    });
    // Flames light the scene if they burn from the start.
    const std::vector<LightTriangle> flames = burns() ? flame_lamps(particles_.lines, -1) : std::vector<LightTriangle>();
    lamps_made_ = std::async(std::launch::async, [&data, flames] { return light_list_make(data, flames); });
    if (sweep_ || (fast() & kCompactHits)) {
        triangles_made_ = std::async(std::launch::async, [&data, share = share_triangles_] {
            CompactTriangles made;
            compact_triangles(data, made, share);
            return made;
        });
    }
    if (!realtime()) return;
    // The paths' shaders are the largest. Which variant the first frame will ask for can be told already.
    const bool moves = data.moving_instances + data.swaying_instances > 0, travels = data.travelling_instances > 0;
    const bool lamps = !flames.empty() || std::ranges::any_of(data.instances, [&](const Instance& i) { return light_glows(data.materials[data.primitives[i.primitive].material]); });
    PathScene scene = {.triangles = 1, .first_triangles = 1, .shared_triangles = compact_will_be_placed(data, share_triangles_), .deforms = !data.skins.empty() || std::ranges::any_of(data.meshes, [](const MeshRange& m) { return m.windy != Windy::No; }),
                       .clear = clear_, .leaves = leaves_, .panes = panes_, .moves = moves};
    scene.rain.wet = break_ == kBreakGuessesDry ? 0.0f : wet_ >= 0.0f ? wet_ : rain_amount_;
    const RealtimeSettings settings = wanted_realtime(lamps, wanted_upscaling().kind, moving_shadows_ && travels && !adding_up());
    realtime_paths_prepare(gpu, realtime_, realtime_features(settings, scene, travels), pool_.has_value());
}
// book-end: beside

// book-begin: surroundings
std::optional<NightSky> ModelScene::wanted_night() const
{
    return night_ && photograph_.empty() ? std::optional(night_sky_checked(night_sky_)) : std::nullopt;
}

DaySettings ModelScene::day_settings() const
{
    DaySettings day = day_place_;
    day.hours = static_cast<float>(std::fmod(time_of_day_ + day_hours_, 24.0));
    day.night = night_sky_;
    day.night.clouds = 0;           // the night has its own only without a time of day
    day.clouds = clouds_;
    // It never rains out of a blue sky.
    day.clouds.amount = std::max(night_sky_.clouds, rains() ? 0.8f + 0.2f * rain_amount_ : 0.0f);
    day.wind_seconds = wind_seconds_;
    day.moon = moon_;
    day.to_moon = direction_at(sun_azimuth_, sun_elevation_);
    return day;
}

bool ModelScene::surroundings_changed() const
{
    return in_day() ? day_sky_changes(day_, day_settings()) : !environment_.buffer.buffer || wanted_night() != made_night_;
}

// Other light than a frame ago. No mean of many frames may hold both: neither the reference's nor that of the real-time paths.
void ModelScene::sums_begin_again()
{
    paths_.used = false;
    realtime_.in_sum = 0;
}

// The old surroundings stay until the new ones are complete.
bool ModelScene::make_surroundings(Gpu& gpu)
{
    if (in_day()) {
        sums_begin_again();
        if (!day_.layout && !day_sky_create(gpu, day_)) {
            day_sky_destroy(gpu, day_);     // or the next frame would take half a sky for a whole one
            return false;
        }
        return day_sky_prepare(gpu, day_, day_settings(), day_made_.valid() ? day_made_.get() : DayMade{});
    }
    const std::optional<NightSky> night = wanted_night();
    EnvironmentData data;
    Environment made;
    const bool ok = !photograph_.empty() ? environment_read(photograph_, data)
                    : night              ? environment_build_night(*night, data)
                                         : environment_build_sky(data);
    if (!ok || !environment_upload(gpu, data, made)) return false;
    environment_destroy(gpu, environment_);
    environment_ = made;
    made_night_ = night;
    night_colours_ = night ? sky_colours(data) : SkyColours{};
    sums_begin_again();
    return true;
}
// book-end: surroundings

// The first time that rain reaches a window pane.
void ModelScene::rain_on_panes(Gpu& gpu)
{
    if (rains() && pane_drops_on_ && !rained_panes_.empty()) pane_drops_on_ = pane_drops_create(gpu, table_.layout, std::exchange(rained_panes_, {}), pane_drops_);
}

// What depends on settings that are only known after `create`.
bool ModelScene::create_for_rays(Gpu& gpu)
{
    if (!accel_build(gpu, *data_, model_, accel_, (fast() & kMicromaps) != 0)) return false;
    loading_.lap("structures");
    const LightListData lamps = light_list_create(gpu, lamps_made_.get(), lights_);
    flame_lamps_ = lamps.unseen;
    moving_lamps(moving_, *data_, lamps);
    if (!moving_lamps_create(gpu, moving_, lights_, moving_buffers_)) return false;
    loading_.lap("lamps");
    if (triangles_made_.valid()) fast_triangles_create(gpu, triangles_made_.get(), triangles_);
    loading_.lap("triangles");
    tell_("looking where rain can fall");
    Weather weather = weather_made_.get();
    rain_map_ = std::move(weather.map);
    plumes_find_wind(plumes_, rain_map_);
    drips_ = std::move(weather.drips);
    rained_panes_ = rained_panes(pane_shapes_, moving_.instances, rain_map_, static_cast<uint32_t>(break_));
    rain_on_panes(gpu);
    loading_.lap("rain");
    if (!pipelines_made_->finish([&](size_t left) { tell_(std::format("{} shaders are being translated for this graphics card, which takes long only the first time", left)); })) return false;
    pipelines_made_.reset();
    loading_.lap("shaders");
    fast_built_ = {triangles_.triangles.buffer != VK_NULL_HANDLE, gpu.micromaps, fast_worth_it(gpu.rays_before_ada)};
    log_info("path tracer: fast paths {}", fast_text(fast()));
    log_info("  on this GPU `fast` leaves out {}: {}", fast_text(kAllFast & ~fast_built_.worth_it), fast_why(gpu.rays_before_ada));
    tell_sizes(gpu);
    log_info("loading in ms: {}", loading_.text());
    log_info("  of the rain, beside the others: {}", weather.laps.text());
    std::vector<TextureFinisher::Texture> unfinished;
    for (UncompressedTexture& t : data_->uncompressed) unfinished.push_back({std::move(data_->textures[t.number].baked), t.format, std::move(t.key)});
    if (!unfinished.empty()) finisher_.emplace().start(std::move(unfinished), VKPLAY_TEXTURE_CACHE);
    data_.reset();
    return true;
}

// What lies in the card's memory, by kind. tools/measure/copies.py reads this line.
void ModelScene::tell_sizes(Gpu& gpu) const
{
    const auto mib = [](std::initializer_list<const GpuBuffer*> buffers) {
        VkDeviceSize bytes = 0;
        for (const GpuBuffer* buffer : buffers) bytes += buffer->buffer ? buffer->size : 0;
        return static_cast<double>(bytes) / (1024.0 * 1024.0);
    };
    double top = mib({&accel_.tlas_memory}), textures = 0;
    for (const AccelTurn& turn : accel_.turns) top += mib({&turn.memory, &turn.scratch});
    for (const GpuImage& image : model_.textures) {
        VmaAllocationInfo info = {};
        vmaGetAllocationInfo(gpu.allocator, image.allocation, &info);
        textures += static_cast<double>(info.size) / (1024.0 * 1024.0);
    }
    log_info("on the card in MiB: structures {:.2f}, top level {:.2f}, triangles in one piece {:.2f}, vertices {:.2f}, indices {:.2f}, objects {:.2f}, "
             "textures {:.2f}, lamps {:.2f}, lamp regions {:.2f}",
             mib({&accel_.blas_memory, &accel_.micromap_memory, &accel_.bent.memory, &accel_.bent.scratch}), top, mib({&triangles_.triangles, &triangles_.first}),
             mib({&model_.vertices, &model_.rest}), mib({&model_.indices}), mib({&model_.instances, &model_.materials}), textures,
             mib({&lights_.lights, &lights_.table, &lights_.first}), mib({&lights_.regions, &lights_.groups, &lights_.group_of, &lights_.members, &lights_.slots}));
}

bool ModelScene::create_pipelines(Gpu& gpu)
{
    const VkPushConstantRange range = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Push)};
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1,
        .pSetLayouts = &table_.layout,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &layout_) != VK_SUCCESS) {
        log_error("cannot create the model pipeline layout");
        return false;
    }
    GraphicsPipelineDesc desc = {
        .shader_file = "model.spv",
        .color_formats = gbuffer_color_formats(moves()),
        .depth_format = kGBufferDepthFormat,
        .written_colors = kGBufferStillColors,
        .dynamic_culling = true,
        .layout = layout_,
    };
    if (!graphics_pipeline_create(gpu, desc, opaque_)) return false;
    desc.depth_only = true;
    if (!graphics_pipeline_create(gpu, desc, depth_)) return false;
    desc.depth_only = false;
    desc.fragment_entry = "fs_masked";
    if (!graphics_pipeline_create(gpu, desc, masked_)) return false;
    if (!moves()) return true;
    // Objects that move leave one number more behind: how far they have come.
    desc.vertex_entry = "vs_moving";
    desc.fragment_entry = "fs_moving";
    desc.written_colors = UINT32_MAX;
    if (!graphics_pipeline_create(gpu, desc, moving_opaque_)) return false;
    desc.fragment_entry = "fs_moving_masked";
    if (!graphics_pipeline_create(gpu, desc, moving_masked_)) return false;
    if (!bends()) return true;
    desc.vertex_entry = "vs_bent";
    if (!graphics_pipeline_create(gpu, desc, bent_masked_)) return false;
    desc.fragment_entry = "fs_moving";
    return graphics_pipeline_create(gpu, desc, bent_opaque_);
}

bool ModelScene::create_lighting(Gpu& gpu)
{
    const VkDescriptorSetLayoutBinding scene = {
        .binding = kSceneBinding,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
    };
    if (!gbuffer_set_layout_create(gpu, lighting_set_layout_, {&scene, 1})) return false;
    const VkDescriptorSetLayout sets[] = {table_.layout, lighting_set_layout_};
    const VkPushConstantRange range = {VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(LightingPush)};
    const VkPipelineLayoutCreateInfo layout_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 2,
        .pSetLayouts = sets,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    if (vkCreatePipelineLayout(gpu.device, &layout_info, nullptr, &lighting_layout_) != VK_SUCCESS) {
        log_error("cannot create the lighting pipeline layout");
        return false;
    }
    return compute_pipeline_create(gpu, "lighting.spv", "cs_main", lighting_layout_, lighting_);
}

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
        if (data_ && !create_for_rays(gpu)) return false;
    } catch (const std::exception& e) {
        log_error("cannot prepare the model for rays: {}", e.what());
        return false;
    }
    output_size_ = output;
    since_cut_ = 0;
    if (reconstruction_made_.valid()) {
        Reconstruction made = reconstruction_made_.get();
        reconstruction_ = std::move(made.started);
        if (!reconstruction_) none_here(kReconstruction, made.why_not, reconstruction_failed_);
    }
    asked_ = wanted_upscaling();
    kind_ = asked_.kind;
    VkExtent2D extent = output;
    if (kind_ == UpscalerKind::RayReconstruction &&
        !start(reconstruction_, dlss_rr_create, kReconstruction, reconstruction_failed_, output, extent)) {
        kind_ = asked_.paths ? UpscalerKind::None : UpscalerKind::Dlss;
    }
    if (kind_ == UpscalerKind::Dlss && !start(dlss_, dlss_create, "DLSS", dlss_failed_, output, extent)) kind_ = UpscalerKind::Taa;
    if (kind_ == UpscalerKind::Taa) {
        const auto scaled = [&](uint32_t n) { return std::max(static_cast<uint32_t>(std::lround(static_cast<float>(n) * asked_.scale)), 1u); };
        extent = {scaled(output.width), scaled(output.height)};
    }
    image_destroy(gpu, hdr_);
    image_destroy(gpu, upscaled_);
    gbuffer_destroy(gpu, gbuffer_);
    guides_free_images(gpu, guides_);
    rings_forget_size(gpu, rain_);
    pane_drops_forget_size(gpu, pane_drops_);
    if (kind_ == UpscalerKind::RayReconstruction && !guides_resize(gpu, extent, guides_)) return false;
    if (kind_ != UpscalerKind::None &&
        (!image_create(gpu,
                       {.extent = output,
                        .format = kHdrFormat,
                        .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | kUpscalerOutputUsage |
                                 (particles_.lines.empty() ? 0u : VkImageUsageFlags(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT))},
                       upscaled_) ||
         (kind_ == UpscalerKind::Taa && !taa_resize(gpu, extent, output, taa_)))) {
        return false;
    }
    return image_create(gpu,
                        {.extent = extent,
                         .format = kHdrFormat,
                         .usage = kGBufferHdrUsage | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT},
                        hdr_) &&
           make_bloom_images(gpu) && make_fog_images(gpu) && gbuffer_create(gpu, extent, gbuffer_, moves()) && pathtracer_resize(gpu, extent, paths_) &&
           realtime_paths_resize(gpu, asked_.realtime ? extent : VkExtent2D{}, realtime_, moves(), travels(), panes_) &&
           denoiser_resize(gpu, asked_.realtime && !asked_.sum && kind_ != UpscalerKind::RayReconstruction ? extent : VkExtent2D{}, denoiser_) &&
           moving_shadows_resize(gpu, asked_.realtime && !asked_.sum && travels() ? extent : VkExtent2D{}, shadows_);
}

PathSettings ModelScene::path_settings() const
{
    const auto count = [](int n) { return static_cast<uint32_t>(std::max(n, 0)); };
    return {
        .bounces = count(bounces_),
        .samples = count(samples_),
        .samples_per_frame = count(samples_per_frame_),
        .seed = count(seed_),
        .most_light = most_light_,
        .mistake = count(break_),
        .features = fast(),
        .light_candidates = choose_lights_ && lights_.count > 0 ? count(light_candidates_) : 0,
        .furnace = furnace_,
        .sun_by_chance = sun_by_chance_,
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
    RealtimeSettings settings = realtime_settings_;
    settings.seed = static_cast<uint32_t>(std::max(seed_, 0));
    settings.mistake = static_cast<uint32_t>(break_);
    settings.features = fast();
    settings.panes = panes_;
    settings.moving_shadows = shadows_apart;
    if (!choose_lights_ || !lamps) settings.light_candidates = settings.later_candidates = 0;
    // The mean of many frames is to be exact. And Ray Reconstruction is told of
    // the mirror, not of what stands in it; with less noise than it expects its
    // picture got worse (error 8.1 -> 9.4 of 255, 2026-12-22).
    settings.mirrors = settings.mirrors && !add_up_ && upscaler != UpscalerKind::RayReconstruction;
    return settings;
}

// Nobody shall wonder why a large picture looks different.
void ModelScene::tell_less(const std::string& less)
{
    if (less == less_) return;
    less_ = less;
    if (!less.empty()) log_warn("{}x{} pixels are too many for these settings: {}", render_size().width, render_size().height, less);
}

uint32_t ModelScene::least_frames() const
{
    if (adding_up()) return samples_ > 0 ? static_cast<uint32_t>(samples_) : kScreenshotSamples;   // one per frame
    if (kind_ == UpscalerKind::RayReconstruction && (path_tracing() || realtime())) return kRayReconstructionJitters;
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
    if (!path_tracing() || fresh_paths()) {
        const GpuImage& lit = kind_ == UpscalerKind::None ? hdr_ : upscaled_;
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

// ---- Upscaling ---------------------------------------------------------------
// Deliberate mistakes (--set break=N) made here; the others are in
// shaders/taa_core.slang and lighting.slang.
constexpr int kBreakUpscalerGivesUp = 49;   // a fault rather than a mistake: NVIDIA's library refuses
constexpr int kBreakJitterInMotion = 41, kBreakIgnoreCut = 43, kBreakRaysNotJittered = 46, kBreakNoMipBias = 47,
              kBreakDenoiserIgnoresCut = 66;
constexpr int kBreakOldStructure = 100;     // rays meet things where they were a frame ago
constexpr int kBreakDrawOrder = 170;        // still parts with holes drawn after what moves
constexpr int kBreakFogBeginsAnew = 174;    // whenever the bloom comes or goes
constexpr int kBreakNoRefit = 163;          // and bent ones as they were in the first frame. Structures stay valid, only old

ModelScene::Upscaling ModelScene::wanted_upscaling() const
{
    Upscaling wanted = {.realtime = realtime(), .sum = adding_up(), .glow = bloom_settings_.share > 0.0f,
                        .fog = fog_settings_.density > 0.0f && !adding_up()};
    if (upscaler_ == 0 || adding_up()) return wanted;
    if (upscaler_ == 3 && !reconstruction_failed_) {
        wanted.kind = UpscalerKind::RayReconstruction;
        wanted.quality = quality_;
        wanted.paths = path_tracing();
        return wanted;
    }
    // Otherwise the reference collects samples of its own and stays untouched.
    if (path_tracing()) return wanted;
    if (upscaler_ >= 2 && !dlss_failed_) {
        wanted.kind = UpscalerKind::Dlss;
        wanted.quality = quality_;
    } else {
        wanted.kind = UpscalerKind::Taa;
        wanted.scale = scale_;
    }
    return wanted;
}

// Sets one of NVIDIA's upscalers up for this output size and says at which
// size to render. On false there is none here (`failed`), or not at this size.
template <typename T>
bool ModelScene::start(std::unique_ptr<T>& upscaler, std::unique_ptr<T> (*create)(Gpu&, std::string&, bool),
                       const char* name, bool& failed, VkExtent2D output, VkExtent2D& render)
{
    if (!upscaler) {
        std::string why_not;
        upscaler = create(*gpu_, why_not, false);
        if (!upscaler) {
            none_here(name, why_not, failed);
            return false;
        }
    }
    const auto quality = static_cast<UpscalerQuality>(quality_);
    const VkExtent2D size = upscaler->render_size(output, quality);
    if (size.width == 0 || !upscaler->resize(size, output, quality)) return false;
    render = size;
    return true;
}

// Settings change while frames are being drawn; the images follow here.
bool ModelScene::prepare_upscaling(const SceneFrame& output)
{
    if (const Upscaling wanted = wanted_upscaling(); wanted != asked_) {
        vkDeviceWaitIdle(gpu_->device);
        if (images_ready_ && wanted.only_effects_differ(asked_)) {
            // The fog remembers earlier frames. The bloom coming or going is
            // no reason to forget them.
            const Upscaling had = asked_;
            asked_ = wanted;
            if (wanted.glow != had.glow) images_ready_ = make_bloom_images(*gpu_);
            if (wanted.fog != had.fog || break_ == kBreakFogBeginsAnew) images_ready_ = make_fog_images(*gpu_) && images_ready_;
        } else {
            resize(*gpu_, output.extent);
        }
    }
    if (output.cut) since_cut_ = 0;
    return images_ready_;
}

// book-begin: render-size
// The frame as the passes before the upscaler see it: smaller, and shifted
// by a fraction of a pixel. Without an upscaler it is the frame itself.
SceneFrame ModelScene::at_render_size(const SceneFrame& output)
{
    SceneFrame frame = output;
    previous_jitter_ = since_cut_ == 0 ? glm::vec2(0) : jitter_;
    jitter_ = {};
    if (upscaler() == UpscalerKind::None && !adding_up()) return frame;
    frame.extent = render_size();
    jitter_ = jitter_at(since_cut_, static_cast<float>(frame.extent.width) / static_cast<float>(output.extent.width),
                        kind_ == UpscalerKind::RayReconstruction ? kRayReconstructionJitters : 1);
    if (adding_up()) {   // every frame another place in the pixel, as in the path tracer
        const uint32_t n = static_cast<uint32_t>(since_cut_) + 1;
        jitter_ = {halton(n, 2) - 0.5f, halton(n, 3) - 0.5f};
    }
    frame.proj = jittered_projection(output.proj, jitter_, frame.extent);
    frame.view_proj = frame.proj * frame.view;
    return frame;
}
// book-end: render-size

void ModelScene::add_motion(const SceneFrame& frame, FrameData& data)
{
    CameraState now = {frame.view, frame.proj, frame.camera_position}, before = frame.previous;
    if (break_ == kBreakJitterInMotion) {
        before.proj = jittered_projection(before.proj, previous_jitter_, frame.extent);
    } else {
        // Undo the shift: motion is that of the scene alone.
        now.proj[2][0] = now.proj[2][1] = 0.0f;
    }
    data.motion = motion_camera(now, before, frame.extent);
    const float wanted_bias = kind_ == UpscalerKind::None ? 0.0f
                              : kind_ == UpscalerKind::Taa ? upscaling_mip_bias(frame.extent.width, output_size_.width)
                                                           : upscaler_mip_bias(frame.extent, output_size_);
    const float bias = break_ == kBreakNoMipBias ? 0.0f : wanted_bias;
    data.jitter = {jitter_, std::clamp(bias + mip_bias_, -8.0f, 8.0f), 0.0f};
    if (break_ == kBreakRaysNotJittered) data.view = view_rays(frame.view, now.proj, frame.camera_position, frame.extent);
    depth_terms_ = previous_depth_terms(data.motion, data.view);
    depth_of_moved_ = previous_depth_of_moved(data.motion, data.view);
}

// Who reads the finished light: exposure and bloom, then tone mapping.
constexpr VkPipelineStageFlags2 kLightReaders = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;

// From the lit picture at render size to one at output size, both HDR.
const GpuImage& ModelScene::upscale(const SceneFrame& frame)
{
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    image_barrier(frame.cmd, hdr_.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, compute,
                  VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, compute, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    // Last read by the previous frame's tone mapping, bloom and exposure.
    // Written by a shader, or cleared when an upscaler refuses.
    const VkPipelineStageFlags2 writes = compute | VK_PIPELINE_STAGE_2_CLEAR_BIT;
    const VkAccessFlags2 written = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT;
    image_barrier(frame.cmd, upscaled_.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
                  kLightReaders, 0, writes, written);
    const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "upscale");
    const UpscalerInputs inputs = {
        .cmd = frame.cmd,
        .color = &hdr_,
        .depth = &gbuffer_.depth,
        .motion = &gbuffer_.motion,
        .output = &upscaled_,
        .jitter = jitter_,
        .exposure = stops_now(),
        .reset = since_cut_ == 0 && break_ != kBreakIgnoreCut,
        .dt = frame.dt,
    };
    if (kind_ == UpscalerKind::Dlss || kind_ == UpscalerKind::RayReconstruction) {
        const bool dlss = kind_ == UpscalerKind::Dlss;
        if (break_ == kBreakUpscalerGivesUp || !(dlss ? dlss_->evaluate(inputs) : reconstruct(frame, inputs))) {
            // One black frame; the next one is made without it.
            log_error("{} gave up; going on without", dlss ? "DLSS" : "DLSS Ray Reconstruction");
            (dlss ? dlss_failed_ : reconstruction_failed_) = true;
            const VkClearColorValue black = {};
            const VkImageSubresourceRange all = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            vkCmdClearColorImage(frame.cmd, upscaled_.image, VK_IMAGE_LAYOUT_GENERAL, &black, 1, &all);
            memory_barrier(frame.cmd, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, compute,
                           VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);       // the shadows of moving things are laid over it
        }
    } else {
        taa_.mistake = static_cast<uint32_t>(break_);
        taa_evaluate(taa_, inputs, depth_terms_, {moves() ? &gbuffer_.moved : nullptr, depth_of_moved_});
    }
    gpu_timer_end(frame.timers, frame.cmd, timer);
    lay_shadows(frame, upscaled_);
    image_barrier(frame.cmd, upscaled_.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, writes,
                  written, kLightReaders, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    return upscaled_;
}

// book-begin: reconstruct
bool ModelScene::reconstruct(const SceneFrame& frame, const UpscalerInputs& inputs)
{
    glm::mat4 proj = frame.proj;
    proj[2][0] = proj[2][1] = 0.0f;   // it wants the camera without jitter
    UpscalerInputs seen = inputs;
    if (looks_through()) seen.depth = &guides_.depth, seen.motion = &guides_.motion;
    return reconstruction_->evaluate({
        .frame = seen,
        .diffuse_albedo = &guides_.diffuse_albedo,
        .specular_albedo = &guides_.specular_albedo,
        .normal_roughness = &guides_.normal_roughness,
        .specular_distance = reflections_ && !looks_through() ? &guides_.reflection_distance : nullptr,
        .specular_motion = looks_through() ? &guides_.motion : nullptr,     // mirrored light moves as the pixel does
        .view = frame.view,
        .proj = proj,
    });
}
// book-end: reconstruct

// book-begin: move-things
// Everything that moves, brought to where it is in this frame, for the
// rasterizer and for rays. Before anything is drawn. False: something about it
// is not safe to hand to the GPU, and this frame must not be drawn.
bool ModelScene::move_things(const SceneFrame& frame)
{
    const uint32_t version = moving_.version;
    const std::vector<glm::mat4> old_worlds = break_ == kBreakOldStructure ? moving_.worlds : std::vector<glm::mat4>();
    // What lies on the pool goes up and down with it.
    std::function<glm::mat4(const glm::mat4&)> on_water;
    if (pool_ && waves_) {
        const WaterData water = water_at(*pool_, water_material_, clock_ + (break_ == static_cast<int>(kBreakSinks) ? 0.35 : 0.0), true);
        on_water = [water](const glm::mat4& world) { return afloat(water, world); };
    }
    moving_step(moving_, clock_, since_cut_ == 0, break_, on_water, glances_ ? &frame.camera_position : nullptr);
    moving_draws(moving_, model_.draws, break_);
    if (moving_.version != version) {
        realtime_.in_sum = 0;                 // as the path tracer's sum, which looks for itself
        if (path_tracing() && !fresh_paths() && since_cut_ > 0 && !told_about_clock_) {
            log_warn("things move, so the reference starts again in every frame; --set time=<seconds> stops the clock");
            told_about_clock_ = true;
        }
    }

    // book-begin: bend
    // First the vertices, then the structures around them, then the top level.
    bool ok = true, changed = false, swayed = false;
    if (deforms()) {
        // The reference bends everybody: it is what the others are compared with.
        const Onlooker onlooker = {.view = frustum_from(frame.view_proj), .place = frame.camera_position, .to_sun = sun_strength_ > 0 || in_day() || wanted_night() ? to_light() : glm::vec3(0)};
        leave_unwatched(moving_, model_.draws, path_tracing() || bend_unseen_ ? nullptr : &onlooker, break_);
        const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "skins");
        ok = skinning_record(*gpu_, skinning_, frame.cmd, frame.slot, moving_, model_, since_cut_ == 0, static_cast<uint32_t>(break_), changed);
        gpu_timer_end(frame.timers, frame.cmd, timer);
    }
    if (sways()) {
        const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "wind");
        const auto all = static_cast<uint32_t>(moving_.first_instance + moving_.instances.size());
        const VkDeviceAddress instances = buffer_address(*gpu_, model_.instances);
        sway_record(*gpu_, sway_, model_.sway, frame.cmd,
                    {.instances = instances, .movement = instances + movement_offset(all), .list = buffer_address(*gpu_, accel_.turns[frame.slot].list),
                     .vertices = buffer_address(*gpu_, model_.vertices), .ways = skinning_ways_of_wind(*gpu_, skinning_, model_), .first_moving = moving_.first_instance - moving_.swaying},
                    {.strength = wind_on_ ? breeze_ : 0.0f}, clock_, since_cut_ == 0, static_cast<uint32_t>(break_), swayed);
        gpu_timer_end(frame.timers, frame.cmd, timer);
        if (swayed) ++moving_.version, realtime_.in_sum = 0;      // both means know one moment only
    }
    if (!accel_.bent.blas.empty()) {
        const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "bent structures");
        const bool never = accel_.bent.ages[0] == kNeverBuilt, forgotten = break_ == kBreakNoRefit && !never;
        if (ok && (changed || swayed || never) && !forgotten) ok = accel_bend(*gpu_, accel_, frame.cmd, refits_, moving_.bending, sway_.turns);
        gpu_timer_end(frame.timers, frame.cmd, timer);
    }
    if (!ok) {
        tlas_ = VK_NULL_HANDLE;
        return false;
    }
    // book-end: bend

    // The tables first: the build does not read them, and so they need not wait for it.
    const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "moving");
    ok = moving_upload(*gpu_, moving_buffers_, frame.cmd, frame.slot, moving_, model_, lights_);
    tlas_ = accel_move(*gpu_, accel_, frame.cmd, frame.slot, old_worlds.empty() ? moving_.worlds : old_worlds, moving_.shown, refits_);
    gpu_timer_end(frame.timers, frame.cmd, timer);
    return ok && tlas_ != VK_NULL_HANDLE;
}
// book-end: move-things

// book-begin: fog
bool ModelScene::air_shows() const { return view_ == 0 && !adding_up(); }

FogSettings ModelScene::fog_now() const
{
    FogSettings settings = fog_settings_;
    settings.mistake = static_cast<uint32_t>(break_);
    settings.small_groups = (fast() & kSmallGroups) != 0;
    if (!choose_lights_) settings.lamps = 0;
    if (!asked_.fog) settings.density = 0.0f;
    settings.switched = switched_lamp_;
    return settings;
}

// The light in steam, rain and fog. All of it is found with rays, in images and
// buffers of their own: none has to wait for another, nor for whatever lights the surfaces.
void ModelScene::trace_air(const SceneFrame& frame, const SceneFrame& output, const ViewRays& view, const PathLight& light)
{
    if (!air_shows()) return;
    const auto number = static_cast<uint32_t>(since_cut_);
    if (steams()) {
        SteamSettings steam = steam_settings_;
        if (in_day() && !rains()) steam.amount *= moment_.steam;       // air in which it rains takes up nothing
        steam_trace(*gpu_, steam_, frame.cmd, frame.slot, frame.timers, path_scene(), gbuffer_, hdr_, view, light, number, clock_,
                    wind_on_ ? plumes_blown(plumes_, particles_.lines.wind, clock_, static_cast<uint32_t>(break_)) : plumes_, steam, fog_now());
    }
    const ViewRays whole = view_rays(output.view, output.proj, output.camera_position, output.extent);
    if (burns()) {
        particle_settings_.mistake = static_cast<uint32_t>(break_);
        particle_settings_.exposure = std::exp2(break_ == kBreakFlamesMissTheHour ? stops_now() - given_exposure() : stops_now());
        particles_trace(*gpu_, particles_, frame.cmd, frame.slot, frame.timers, path_scene(), gbuffer_, whole, output.view_proj, view, clock_, mirror_distance(), particle_settings_);
    }
    if (rains()) {
        rain_trace(*gpu_, rain_, frame.cmd, frame.slot, frame.timers, path_scene(), gbuffer_, hdr_, whole, light, choose_lights_ ? fog_settings_.lamps : 0,
                   rain_falling(), drips_on_ ? drips_near(drips_, output.camera_position, whole.ahead) : DripsNear(),
                   wind_on_ ? rain_leans(wind_at(particles_.lines.wind, clock_, output.camera_position.z), static_cast<uint32_t>(break_)) : RainFrame().leans);
    }
    fog_trace(*gpu_, fog_, frame.cmd, frame.slot, frame.timers, path_scene(), gbuffer_, hdr_, view, light, number, fog_now());
}

// Into the picture at render size, so that an upscaler smooths it too. The
// debug views show surfaces, and the exact mean of paths knows no fog.
void ModelScene::add_fog(const SceneFrame& frame)
{
    if (!air_shows()) return;
    fog_draw(fog_, frame.cmd, frame.slot, frame.timers, gbuffer_, hdr_);
    steam_draw(steam_, frame.cmd, frame.slot, frame.timers, gbuffer_, hdr_, fog_.light);
}
// book-end: fog

// Fire and signs with a loose contact shine as they do at this moment. Before anybody reads a lamp or a material.
void ModelScene::flicker(VkCommandBuffer cmd)
{
    if (flickers_.empty() && flame_lamps_ == 0) return;
    const bool changed = flicker_record(flickers_, particles_.lines, clock_, burns(), particle_settings_, cmd, model_.materials);
    if (flame_lamps_ > 0) flame_lamps_record(particles_.lines, clock_, burns(), particle_settings_, cmd, lights_.lights, flame_lamps_);
    if (changed || (burns() && hold_ < 0.0f)) sums_begin_again();
    switched_lamp_ = switched_lamp(flickers_, particles_.lines);
}

// book-begin: moving-shadows
// The shadows of moving things are not in the light that denoisers and upscalers
// remember. How dark they are is found before the upscaler, and laid over what
// comes out of it (base/moving_shadows.h).
void ModelScene::find_shadows(const SceneFrame& frame, const ViewRays& view)
{
    shadow_settings_.mistake = static_cast<uint32_t>(break_);
    shadow_settings_.show = view_ == kShadowView;
    const MovingShadowNow now = {.frame = frame.index, .view = view, .jitter = jitter_, .output = output_size_, .reset = since_cut_ == 0, .panes = panes_};
    moving_shadows_find(*gpu_, shadows_, frame.cmd, frame.slot, frame.timers, gbuffer_, realtime_.signals, filtered_, hdr_, now, shadow_settings_);
}

void ModelScene::lay_shadows(const SceneFrame& frame, const GpuImage& picture)
{
    if (shadows_apart()) moving_shadows_lay(*gpu_, shadows_, frame.cmd, frame.slot, frame.timers, gbuffer_, picture);
}
// book-end: moving-shadows

// book-begin: rain
RainData ModelScene::rain_falling()
{
    RainData rain = rain_data(*gpu_, rain_, rain_amount_, clock_, static_cast<uint32_t>(break_));
    rain.parts = (streaks_ ? kStreaks : 0) | (splashes_ ? kSplashes : 0) | (drips_on_ && !drips_.empty() ? kDrips : 0);
    return rain;
}

// Rings on puddles and streaks in front of the finished picture, at its full
// size: no filter and no memory sees them, so they cannot make anything restless.
// drawn: the view of the G-buffer.
void ModelScene::add_rain(const SceneFrame& output, const ViewRays& drawn, const GpuImage& lit)
{
    const VkPipelineStageFlags2 compute = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    const VkAccessFlags2 both = VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
    image_barrier(output.cmd, lit.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_GENERAL, kLightReaders,
                  VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, compute, both);
    const ViewRays view = view_rays(output.view, output.proj, output.camera_position, output.extent);
    const RainData rain = rain_falling();
    if (rings_after()) {
        if (!rings_draw(*gpu_, rain_, output.cmd, output.slot, output.timers, gbuffer_, lit, mirror_distance(), view, drawn, rain)) {
            log_warn("no memory for rings on the water, doing without");
            rings_ = 0;
        }
    }
    if (pane_drops_on_ && !pane_drops_draw(*gpu_, pane_drops_, output.cmd, output.slot, output.timers, gbuffer_, lit, view, output.view_proj, moving_.instances, rain)) {
        log_warn("no memory for drops on panes, doing without");
        pane_drops_on_ = false;
    }
    rain_draw(rain_, output.cmd, output.slot, output.timers, gbuffer_, lit);
    image_barrier(output.cmd, lit.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, compute, both, kLightReaders,
                  VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
}
// book-end: rain

// book-begin: lens
// The sky of this moment. Passes that read it come later in the same frame.
void ModelScene::light_the_day(const SceneFrame& frame)
{
    // Added up from frame to frame: another speed counts from now on, not for the time that has passed. In a time lapse
    // clouds race, too, though not as fast as the sun: they would only flicker.
    const double speed = day_speed_, wind = std::clamp(day_speed_ / 10.0f, 1.0f, 60.0f);
    if (hold_ >= 0.0f) day_hours_ = speed * hold_ / 3600.0, wind_seconds_ = wind * hold_;
    else if (since_start_++ > 0) day_hours_ += speed * frame.dt / 3600.0, wind_seconds_ += wind * frame.dt;
    const DaySettings settings = day_settings();
    moment_ = day_moment(day_.air_tables, settings, day_.night_colours);
    shade_ = {};
    if (day_sky_clouds(*gpu_, day_, frame.slot, settings, moment_.to_light)) {
        if (break_ == static_cast<int>(kBreakSunThroughClouds)) day_.seen.sun = 1.0f;
        moment_ = day_moment(day_.air_tables, settings, day_.night_colours, day_.seen);
        const DaySettings s = day_settings_checked(settings);
        if (cloud_shadows_ && !clouds_shade(*gpu_, day_.clouds, frame.cmd, frame.slot, frame.timers, cloud_field(s.clouds, s.wind_seconds, s.north), moment_.to_light, moment_.clear_light,
                                            frame.camera_position, static_cast<uint32_t>(break_), shade_)) {
            log_warn("no memory for the shadows of clouds, doing without");
            cloud_shadows_ = false;
        }
    }
    if (day_sky_draw(*gpu_, day_, frame.cmd, frame.slot, frame.timers, settings, moment_, static_cast<uint32_t>(break_)) && break_ != kBreakSumsGoOn) {
        sums_begin_again();
        if (path_tracing() && !fresh_paths() && hold_ < 0.0f && since_start_ > 1 && !told_about_clock_) {
            log_warn("the sky changes, so the reference starts again in every frame; --set time=<seconds> stops clock and clouds");
            told_about_clock_ = true;
        }
    }
}

// Between the finished light and the film. The debug views are no photographs.
LensLight ModelScene::through_the_lens(const SceneFrame& output, const GpuImage& lit)
{
    LensLight lens;
    if (auto_exposure_ && view_ == 0) {
        const uint32_t timer = gpu_timer_begin(output.timers, output.cmd, "exposure");
        ExposureSettings settings = exposure_settings_checked(exposure_settings_);
        settings.mistake = static_cast<uint32_t>(break_);
        settings.least += settings.strength * exposure_of_the_hour();      // the limits are meant for a picture exposed for its hour
        settings.most += settings.strength * exposure_of_the_hour();
        lens.exposure = auto_exposure_draw(*gpu_, metered_, output.cmd, output.slot, lit, settings, output.dt, since_cut_ == 0);
        gpu_timer_end(output.timers, output.cmd, timer);
    } else {
        metered_.fresh = true;
    }
    if (asked_.glow && view_ == 0) {
        bloom_settings_.mistake = static_cast<uint32_t>(break_);
        lens.glow = &bloom_draw(bloom_, output.cmd, lit, bloom_settings_, output.timers);
        lens.glow_share = bloom_settings_.share;
        lens.glow_added = break_ == static_cast<int>(kBreakBloomAdds);
    }
    return lens;
}
// book-end: lens

bool ModelScene::draw(const SceneFrame& output)
{
    world_rays_.asked[output.slot] = 0;       // until this frame has asked
    if (!prepare_upscaling(output)) return false;
    if (surroundings_changed() && break_ != kBreakOldSky) {
        vkDeviceWaitIdle(gpu_->device);
        if (!make_surroundings(*gpu_)) return false;
    }
    tlas_ = accel_.tlas;
    // The first frame with something to see on it shows the clock's start.
    if (hold_ >= 0.0f) clock_ = hold_;
    else if (clock_runs_) clock_ += static_cast<double>(output.dt) * static_cast<double>(speed_);
    if ((rains() || wetness() > 0.0f) && !rain_.cells.buffer) rain_failed_ = !rain_upload(*gpu_, rain_map_, rain_);
    rain_on_panes(*gpu_);
    clock_runs_ = moves() || steams() || rains() || burns() || (pool_ && waves_);
    flicker(output.cmd);
    const bool waves = pool_ && waves_, rings = rains() && rings_;
    if ((rings || waves) && hold_ < 0.0f && since_cut_ > 0) {
        realtime_.in_sum = 0;               // no two frames have the same rings, or the same waves
        if (path_tracing() && !fresh_paths() && !told_about_clock_) {
            log_warn("{}, so the reference starts again in every frame; --set time=<seconds> stops the clock", rings ? "rings spread" : "water moves");
            told_about_clock_ = true;
        }
    }
    if (moves() && !move_things(output)) return false;
    if (tlas_ == VK_NULL_HANDLE) {         // never seen, and never to be handed to a GPU
        log_error("there is no structure for rays to search");
        return false;
    }
    const SceneFrame frame = at_render_size(output);
    if (in_day()) light_the_day(output);
    const float sun_radius = glm::radians(in_day() ? std::max(sun_size_, kRealSunSize) : sun_size_) * 0.5f;
    const ViewRays view = view_rays(frame.view, frame.proj, frame.camera_position, frame.extent);
    const PathLight light = {
        .to_sun = glm::vec4(to_light(), std::tan(sun_radius)),
        // At night the moon stands where the sun would.
        .sun_light = glm::vec4(in_day() ? moment_.light : wanted_night() && break_ != kBreakSunAtNight ? moon_light(moon_) : glm::vec3(1.0f, 0.96f, 0.90f) * sun_strength_, sky_),
    };

    if (pool_) {
        WaterData water = water_at(*pool_, water_material_, clock_, waves_);
        water.churn.z = static_cast<float>(pool_material_);
        // In real time only the eye asks for the pattern on the ground; so only while the pool may be in the picture.
        const bool in_view = path_tracing() || frustum_sees_box(frustum_from(frame.view_proj), {pool_->rect.x, pool_->bottom, pool_->rect.y}, {pool_->rect.z, pool_->level, pool_->rect.w});
        const bool sun = glm::any(glm::greaterThan(glm::vec3(light.sun_light), glm::vec3(0))) && light.to_sun.y > 0;
        water_now_ = water_draw(*gpu_, water_, frame.cmd, frame.slot, frame.timers, water, light.to_sun, sun && in_view, static_cast<uint32_t>(break_));
    }

    if (!output.rays.empty()) world_rays_trace(*gpu_, world_rays_, frame.cmd, frame.slot, frame.timers, path_scene(), output.rays, moving_.first_instance, static_cast<uint32_t>(break_));

    // book-begin: renderers
    if (path_tracing() && !fresh_paths()) {
        trace_paths(frame, view, light);   // without fog: there is no G-buffer to see how far it reaches
        if (in_day()) clouds_draw(*gpu_, day_.clouds, frame.cmd, frame.slot, frame.timers, kLandEye);
    } else {
        rasterize(frame, output, view, light);
        add_fog(frame);
        if (shadows_apart()) find_shadows(frame, view);
    }
    const GpuImage* lit = &hdr_;
    if (upscaler() == UpscalerKind::None) {
        lay_shadows(frame, hdr_);
        image_barrier(frame.cmd, hdr_.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                      VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                      kLightReaders, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    } else {
        lit = &upscale(frame);
    }
    if (burns() && !(path_tracing() && !fresh_paths()) && air_shows()) particles_draw(particles_, output.cmd, output.slot, output.timers, gbuffer_, *lit, mirror_distance(), path_scene(), kLightReaders);
    if (rains() && (streaks_ || splashes_ || drips_on_ || rings_after() || pane_drops_on_) && !(path_tracing() && !fresh_paths()) && air_shows()) add_rain(output, view, *lit);
    const LensLight lens = through_the_lens(output, *lit);
    const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "tonemap");
    tonemap_draw(tonemap_, frame.cmd, lit->view, output.target, output.extent, exposure_ + given_exposure(),
                 static_cast<ToneMapper>(tonemapper_), lens);
    gpu_timer_end(frame.timers, frame.cmd, timer);
    // book-end: renderers
    ++since_cut_;
    return true;
}

PathScene ModelScene::path_scene()
{
    return {
        .tlas = tlas_,
        .textures = table_.set,
        .vertices = buffer_address(*gpu_, model_.vertices),
        .indices = buffer_address(*gpu_, model_.indices),
        .instances = buffer_address(*gpu_, model_.instances),
        .materials = buffer_address(*gpu_, model_.materials),
        .environment = path_environment(*gpu_, in_day() ? day_.environment : environment_),
        .triangles = triangles_.triangles.buffer ? buffer_address(*gpu_, triangles_.triangles) : 0,
        .first_triangles = triangles_.first.buffer ? buffer_address(*gpu_, triangles_.first) : 0,
        .shared_triangles = triangles_.placed,
        .lights = light_list_ref(*gpu_, lights_, by_region()),
        .rain = rain_now(),
        .deforms = bends(),
        .clear = clear_,
        .clear_areas = clear_areas_,
        .pool_areas = pool_areas_,
        .water = water_now_,
        .water_moment = pool_ && waves_ ? std::bit_cast<uint32_t>(static_cast<float>(clock_)) : 0,
        .leaves = leaves_,
        .panes = panes_,
        .pane_areas = pane_areas_,
        .pane_sheets = pane_sheets_,
        .moves = moves(),
        .version = moving_.version,
        .ways = ways(),
        .air = air_now(),
        .shade = shade_,
    };
}

// How far things have come lies behind the instances, see moving.h.
WaysRef ModelScene::ways()
{
    if (!moves()) return {};
    const auto all = static_cast<uint32_t>(moving_.first_instance + moving_.instances.size());
    WaysRef ways = {.movement = buffer_address(*gpu_, model_.instances) + movement_offset(all), .first_moving = moving_.first_instance - moving_.swaying,
                    .first_traveller = moving_.first_traveller};
    if (skinning_.first_way.buffer) {
        ways.bent = buffer_address(*gpu_, skinning_.ways);
        ways.first_way = buffer_address(*gpu_, skinning_.first_way);
        ways.turns = sway_.turns;
    }
    return ways;
}

// The reference: slow, and right in the long run. For Ray Reconstruction one
// new, noisy picture.
void ModelScene::trace_paths(const SceneFrame& frame, const ViewRays& view, const PathLight& light)
{
    PathSettings settings = fresh_paths() ? fresh_path_settings() : path_settings();
    tell_less(path_settings_less(path_settings(), settings));
    const char* name = "paths";
    if (sweep_) {
        const auto& step = kSweep[frame.index % std::size(kSweep)];
        settings.features = step.features;
        name = step.name;
    }
    const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, name);
    pathtracer_draw(*gpu_, paths_, frame.cmd, frame.slot, path_scene(), view, light, settings, hdr_);
    gpu_timer_end(frame.timers, frame.cmd, timer);
}

void ModelScene::rasterize(const SceneFrame& frame, const SceneFrame& output, const ViewRays& view, const PathLight& light_in)
{
    const SkyColours& sky = in_day() ? moment_.sky : night_colours_;
    FrameData data = {
        .view_proj = frame.view_proj,
        .view = view,
        .to_sun = light_in.to_sun,
        .sun_light = light_in.sun_light,
        .options = {static_cast<uint32_t>(view_ <= kLastSurfaceView ? view_ : 0), rays_per_pixel(sun_size_, shadow_rays_, frame.extent),
                    static_cast<uint32_t>(break_),
                    // Ray Reconstruction averages over frames; the others would show noise that changes.
                    kind_ == UpscalerKind::RayReconstruction ? static_cast<uint32_t>(since_cut_) : 0},
        .night_zenith = glm::vec4(sky.zenith, 0),
        .night_horizon = glm::vec4(sky.horizon, 0),
        .night_ground = glm::vec4(sky.ground, 0),
        .rain = rain_now(),
        .water = water_now_,
        .pool = {pool_ ? 1 : 0, 0},
        .air = air_now(),
        .shade = shade_,
    };
    add_motion(frame, data);
    if (clear_ && realtime()) {
        clear_areas_ = clear_areas(model_.draws, frame.view_proj, frame.extent);
        pool_areas_ = pool_areas(model_.draws, frame.view_proj, frame.extent);
    }
    if (panes_ && realtime()) {
        pane_areas_ = pane_areas(model_.draws, frame.view_proj, frame.extent);
        pane_sheets_ = pane_sheets(pane_shapes_, moving_.instances, frame.camera_position, static_cast<uint32_t>(break_));
    }
    buffer_write(*gpu_, frame_data_[frame.slot], &data, sizeof(data));
    const VkDeviceAddress frame_data = buffer_address(*gpu_, frame_data_[frame.slot]);

    // book-begin: passes
    uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "gbuffer");
    if (by_view_rays() && moves() && break_ != kBreakRaysTooEarly) gbuffer_rays_wait(frame.cmd);
    gbuffer_begin(frame.cmd, gbuffer_, hdr_);
    if (by_view_rays()) {
        gbuffer_rays_draw(gbuffer_rays_, frame.cmd, frame_data, path_scene(), !sees_through());
        if (frame.index == 0) log_info("view rays look for the surfaces of {} objects", model_.draws.size());
    } else {
        draw_geometry(frame, frame_data);
    }
    sky_motion_draw(sky_motion_, frame.cmd, frame_data + offsetof(FrameData, view), frame_data + offsetof(FrameData, motion));
    gbuffer_end(frame.cmd, gbuffer_, hdr_);
    gpu_timer_end(frame.timers, frame.cmd, timer);

    if (kind_ == UpscalerKind::RayReconstruction) {
        timer = gpu_timer_begin(frame.timers, frame.cmd, "guides");
        guides_draw(guides_, frame.cmd, gbuffer_, hdr_, frame_data + offsetof(FrameData, view), frame_data + offsetof(FrameData, motion), path_scene(),
                    static_cast<ReflectionGuide>(reflections_), static_cast<uint32_t>(break_));
        gpu_timer_end(frame.timers, frame.cmd, timer);
    }
    // book-begin: side-by-side
    // Everything that sends rays runs side by side: first what lights the surfaces, then
    // what lights the air. (The other way round the paths took longer.) One wait for all.
    // The clouds have few threads, but each waits for memory many times in a row: they begin with the paths.
    const auto clouds = [&] { if (in_day()) clouds_draw(*gpu_, day_.clouds, frame.cmd, frame.slot, frame.timers, kLandEye); };
    if (fresh_paths()) {
        clouds();
        trace_paths(frame, view, light_in);   // overwrites hdr_, glow included
    } else if (realtime()) {
        trace_light(frame, data.view, light_in, clouds);
    } else {
        clouds();
        timer = gpu_timer_begin(frame.timers, frame.cmd, "lighting");
        light(frame, frame_data);
        gpu_timer_end(frame.timers, frame.cmd, timer);
    }
    trace_air(frame, output, view, light_in);
    if (break_ != kBreakNobodyWaits) compute_barrier(frame.cmd);
    if (realtime()) put_together(frame, data.view, light_in);
    // book-end: side-by-side
    // book-end: passes
}

// book-begin: light-by-paths
// The other way to light the G-buffer: noisy paths, a filter, and then the
// picture put together. The upscaler follows as always.
void ModelScene::trace_light(const SceneFrame& frame, const ViewRays& view, const PathLight& light, const std::function<void()>& first)
{
    const RealtimeSettings settings = realtime_settings_checked(wanted_realtime(), hdr_.extent);
    tell_less(realtime_settings_less(wanted_realtime(), settings));
    realtime_.show_unwritten = add_up_;
    const uint32_t timer = gpu_timer_begin(frame.timers, frame.cmd, "paths");
    realtime_paths_draw(*gpu_, realtime_, frame.cmd, frame.slot, path_scene(), gbuffer_, hdr_, view, light,
                        static_cast<uint32_t>(since_cut_), settings, first);
    gpu_timer_end(frame.timers, frame.cmd, timer);
}

void ModelScene::put_together(const SceneFrame& frame, const ViewRays& view, const PathLight& light)
{
    const RealtimeSettings settings = realtime_settings_checked(wanted_realtime(), hdr_.extent);
    uint32_t timer = 0;
    if (kind_ == UpscalerKind::RayReconstruction && clear_) guides_clear(guides_, frame.cmd, gbuffer_, hdr_, realtime_.signals, path_scene(), frame_data_address(frame) + offsetof(FrameData, view),
                                                                          frame_data_address(frame) + offsetof(FrameData, motion), static_cast<uint32_t>(break_));
    if (kind_ == UpscalerKind::RayReconstruction) guides_panes(guides_, frame.cmd, gbuffer_, hdr_, realtime_.signals.pane, path_scene());
    filtered_ = unfiltered(realtime_);
    if (own_denoiser()) {
        const DenoiserInputs inputs = {
            .signals = &realtime_.signals,
            .gbuffer = &gbuffer_,
            .hdr = &hdr_,
            .now = {.frame = frame.index,
                    .view = view,
                    .jitter = jitter_,
                    .mirrors = settings.mirrors,
                    .panes = panes_,
                    .sun_radius = light.to_sun.w,
                    .reset = since_cut_ == 0 && break_ != kBreakDenoiserIgnoresCut},
        };
        denoiser_settings_.mistake = settings.mistake;
        timer = gpu_timer_begin(frame.timers, frame.cmd, "denoise");
        filtered_ = denoise(*gpu_, denoiser_, frame.cmd, frame.slot, frame.timers, inputs, denoiser_settings_);
        gpu_timer_end(frame.timers, frame.cmd, timer);
    }

    timer = gpu_timer_begin(frame.timers, frame.cmd, "compose");
    if (!realtime_compose(*gpu_, realtime_, frame.cmd, frame.slot, gbuffer_, hdr_, filtered_, view_ == kShadowView ? 0 : static_cast<uint32_t>(view_), add_up_)) {
        log_error("cannot put the picture together");
    }
    gpu_timer_end(frame.timers, frame.cmd, timer);
}
// book-end: light-by-paths

void ModelScene::draw_geometry(const SceneFrame& frame, VkDeviceAddress frame_data)
{
    // book-begin: draw-loop
    vkCmdBindDescriptorSets(frame.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 0, 1, &table_.set, 0, nullptr);
    vkCmdBindIndexBuffer(frame.cmd, model_.indices.buffer, 0, VK_INDEX_TYPE_UINT32);
    const VkDeviceAddress vertices = buffer_address(*gpu_, model_.vertices);
    const VkDeviceAddress instances = buffer_address(*gpu_, model_.instances);
    const VkDeviceAddress materials = buffer_address(*gpu_, model_.materials);
    const VkShaderStageFlags stages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    // How far things have come lies behind the instances, see moving.h.
    const VkDeviceAddress movement = instances + movement_offset(moving_.first_instance + moving_.instances.size());
    const uint32_t first_moving = moving_.first_instance - moving_.swaying;
    const auto is_moving = [&](const ModelDraw& draw) { return moves() && draw.instance >= first_moving; };
    const auto own_way = [&](const ModelDraw& draw) { return is_moving(draw) ? skinning_ways(*gpu_, skinning_, draw.instance - first_moving, sway_.turns) : 0; };
    const auto is_bent = [&](const ModelDraw& draw) { return own_way(draw) != 0; };

    const Frustum frustum = frustum_from(frame.view_proj);
    drawn_ = 0;
    VkPipeline bound = VK_NULL_HANDLE;
    const auto draw_one = [&](const ModelDraw& draw, VkPipeline pipeline) {
        if (pipeline != bound) vkCmdBindPipeline(frame.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        bound = pipeline;
        vkCmdSetCullMode(frame.cmd, draw.double_sided ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT);
        vkCmdSetFrontFace(frame.cmd, draw.mirrored ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE);
        const Push push = {
            .frame = frame_data,
            .vertices = vertices,
            .instance = instances + draw.instance * sizeof(GpuInstance),
            .material = materials + draw.material * sizeof(GpuMaterial),
            .movement = is_moving(draw) ? movement + (draw.instance - first_moving) * sizeof(GpuMovement) : 0,
            .own_way = own_way(draw),
        };
        vkCmdPushConstants(frame.cmd, layout_, stages, 0, sizeof(push), &push);
        vkCmdDrawIndexed(frame.cmd, draw.index_count, 1, draw.first_index, 0, 0);
    };
    std::vector<const ModelDraw*> visible;
    for (const ModelDraw& draw : model_.draws) {
        if (draw.pane && sees_through()) continue;
        if (!draw.hidden && (!culling_ || frustum_sees_box(frustum, draw.min, draw.max))) visible.push_back(&draw);
    }
    drawn_ = static_cast<uint32_t>(visible.size());
    if (break_ == kBreakDrawOrder) std::ranges::stable_partition(visible, [](const ModelDraw* d) { return !d->masked; });

    // Depth first: cheap, without any material. The second time round only
    // the nearest surface of each pixel passes the depth test, and textures
    // are read for nothing that is hidden. Parts with holes need their
    // texture to know where they are, so they come only once.
    if (depth_first_) {
        for (const ModelDraw* draw : visible) {
            if (!draw->masked) draw_one(*draw, depth_);
        }
    }
    for (const ModelDraw* draw : visible) {
        if (is_bent(*draw)) draw_one(*draw, draw->masked ? bent_masked_ : bent_opaque_);
        else if (is_moving(*draw)) draw_one(*draw, draw->masked ? moving_masked_ : moving_opaque_);
        else draw_one(*draw, draw->masked ? masked_ : opaque_);
    }
    // book-end: draw-loop

    if (frame.index == 0) log_info("drawing {} of {} objects", drawn_, model_.draws.size());
}

// Fills the HDR image: light added to what surfaces emit, sky elsewhere.
void ModelScene::light(const SceneFrame& frame, VkDeviceAddress frame_data)
{
    vkCmdBindPipeline(frame.cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lighting_);
    vkCmdBindDescriptorSets(frame.cmd, VK_PIPELINE_BIND_POINT_COMPUTE, lighting_layout_, 0, 1, &table_.set, 0, nullptr);
    const VkWriteDescriptorSetAccelerationStructureKHR scene = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
        .accelerationStructureCount = 1,
        .pAccelerationStructures = &tlas_,
    };
    const VkWriteDescriptorSet write = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
        .pNext = &scene,
        .dstBinding = kSceneBinding,
        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,
    };
    gbuffer_push(frame.cmd, lighting_layout_, 1, gbuffer_, hdr_, {&write, 1});

    // book-begin: bands
    // The operating system resets the graphics driver when one piece of work
    // keeps the GPU busy for about two seconds. With many rays per pixel the
    // image is therefore lit in bands, between which the GPU can be
    // interrupted: at most about 60 000 pixels times 64 rays each.
    const uint32_t rays = rays_per_pixel(sun_size_, shadow_rays_, frame.extent);
    const uint32_t pixels = 4'000'000u / rays;
    const uint32_t rows = std::max(pixels / std::max(frame.extent.width, 1u) / 8 * 8, 8u);   // whole groups of 8x8
    for (uint32_t first = 0; first < frame.extent.height; first += rows) {
        const LightingPush push = {
            .frame = frame_data,
            .vertices = buffer_address(*gpu_, model_.vertices),
            .indices = buffer_address(*gpu_, model_.indices),
            .instances = buffer_address(*gpu_, model_.instances),
            .materials = buffer_address(*gpu_, model_.materials),
            .first_row = first,
            .row_count = std::min(rows, frame.extent.height - first),
            .night = in_day() || made_night_ ? surroundings() : EnvironmentRef{},
        };
        vkCmdPushConstants(frame.cmd, lighting_layout_, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(push), &push);
        vkCmdDispatch(frame.cmd, (frame.extent.width + 7) / 8, (push.row_count + 7) / 8, 1);
    }
    // book-end: bands
}

void ModelScene::ui()
{
    ImGui::Combo("renderer", &renderer_, "G-buffer\0path tracer (reference)\0real-time paths\0");
    if (renderer_ != 0 && !less_.empty()) ImGui::TextWrapped("too large a picture: %s", less_.c_str());
    if (path_tracing()) {
        ImGui::Text("%u samples per pixel, %llu dropped", paths_.progress.sample, static_cast<unsigned long long>(paths_.dropped));
        ImGui::SliderInt("bounces", &bounces_, 1, static_cast<int>(kMaxBounces), "%d", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderInt("samples per frame", &samples_per_frame_, 1, static_cast<int>(kMaxSamplesPerFrame), "%d",
                         ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderInt("samples", &samples_, 0, 65536, samples_ == 0 ? "no end" : "%d",
                         ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
        ImGui::SliderFloat("limit of a path's light", &most_light_, 0.0f, 100.0f, most_light_ > 0.0f ? "%.1f (darkens)" : "none",
                           ImGuiSliderFlags_AlwaysClamp);
        if (lights_.count > 0) {
            ImGui::Checkbox("choose lamps on purpose", &choose_lights_);
            ImGui::BeginDisabled(!choose_lights_);
            ImGui::SliderInt("candidates", &light_candidates_, 1, static_cast<int>(kMaxLightCandidates), "%d", ImGuiSliderFlags_AlwaysClamp);
            if (bool on = by_region(); lights_.regions.buffer && ImGui::Checkbox("close lamps first", &on)) light_regions_ = on;
            ImGui::EndDisabled();
        }
        fast_ui();
    } else {
        if (bool rays = by_view_rays(); ImGui::Checkbox("find the surfaces by view rays", &rays)) view_rays_ = rays;
        if (!by_view_rays()) {
            ImGui::Text("%u of %zu objects drawn", drawn_, model_.draws.size());
            ImGui::Checkbox("skip objects out of view", &culling_);
            ImGui::Checkbox("draw depth first", &depth_first_);
        }
    }
    if (realtime()) {
        const auto slider = [](const char* name, uint32_t& value, uint32_t least, uint32_t most) {
            ImGui::SliderScalar(name, ImGuiDataType_U32, &value, &least, &most, "%u", ImGuiSliderFlags_AlwaysClamp);
        };
        const auto stage = [&](const char* name, uint32_t bit) { ImGui::CheckboxFlags(name, &denoiser_settings_.stages, bit); };
        slider("surfaces per path", realtime_settings_.bounces, 1, kMaxRealtimeBounces);
        ImGui::Checkbox("sky ray", &realtime_settings_.sky_ray);
        ImGui::Checkbox("look through mirrors", &realtime_settings_.mirrors);
        ImGui::Checkbox("sky rays from later surfaces", &realtime_settings_.later_sky_rays);
        if (travels()) ImGui::Checkbox("shadows of moving things apart", &moving_shadows_);
        if (lights_.count > 0) {
            ImGui::Checkbox("choose lamps on purpose", &choose_lights_);
            ImGui::BeginDisabled(!choose_lights_);
            slider("candidates", realtime_settings_.light_candidates, 0, kMaxLightCandidates);
            slider("candidates of later surfaces", realtime_settings_.later_candidates, 0, kMaxLightCandidates);
            if (bool on = by_region(); lights_.regions.buffer && ImGui::Checkbox("close lamps first", &on)) light_regions_ = on;
            ImGui::EndDisabled();
        }
        fast_ui();
        ImGui::Checkbox("denoise", &denoise_);
        if (denoise_) {
            slider("frames in the mean", denoiser_settings_.most_frames, 1, 128);
            slider("filter passes", denoiser_settings_.passes, 0, kMaxFilterPasses);
            ImGui::SliderFloat("difference allowed", &denoiser_settings_.difference, 0.0f, 8.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp);
            stage("filter neighbours", kFilterNeighbours);
            stage("repair short histories", kRepairShort);
            stage("replace old light", kAntiLag);
            stage("follow mirrored things", kMirrorMotion);
        }
    }
    if (moves()) {
        ImGui::SliderFloat("speed of moving things", &speed_, 0.0f, 4.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        float length = 0.0f, now = static_cast<float>(clock_);
        for (const AnimationClip& clip : moving_.animation.clips) length = std::max(length, clip.length);
        if (ImGui::SliderFloat("clock", &now, 0.0f, length, "%.2f s")) {   // to a moment, and stay there
            clock_ = now;
            hold_ = -1.0f;
            speed_ = 0.0f;
        }
        if (!moving_.glances.faces.empty()) ImGui::Checkbox("people look at you", &glances_);
    }
    ImGui::SliderFloat("exposure", &exposure_, -6.0f, 6.0f, "%.1f stops", ImGuiSliderFlags_AlwaysClamp);
    lens_ui();
    ImGui::Combo("tone mapper", &tonemapper_, "neutral\0ACES\0none\0warm\0");
    ImGui::Combo("view", &view_, "lit\0base colour\0normals\0roughness\0metalness\0occlusion\0geometric normals\0sun visibility\0rays against raster\0"
                 "paths: diffuse\0paths: specular\0paths: sun\0filtered: diffuse\0filtered: specular\0filtered: sun\0"
                 "frames in the mean\0remaining noise\0distance to what is mirrored\0left by moving things\0");
    ImGui::Combo("upscaler", &upscaler_, "none\0our own\0DLSS\0DLSS Ray Reconstruction\0");
    if (upscaler_ != 0) {
        const bool nvidia = (upscaler_ == 3 && !reconstruction_failed_) || (upscaler_ >= 2 && !dlss_failed_);
        if (nvidia) ImGui::Combo("quality", &quality_, "DLAA\0quality\0balanced\0performance\0ultra performance\0");
        else ImGui::SliderFloat("render scale", &scale_, 0.5f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        if (upscaler_ == 3 && reconstruction_failed_) ImGui::TextUnformatted("no Ray Reconstruction here (see the log)");
        else if (upscaler_ == 3) ImGui::Combo("it is told of mirrors", &reflections_, "nothing\0how far away things are\0to look through them\0");
        if (upscaler_ >= 2 && dlss_failed_) ImGui::TextUnformatted("no DLSS here (see the log): our own instead");
        ImGui::Text("rendered at %u x %u", render_size().width, render_size().height);
    }
    if (photograph_.empty()) day_ui();
    if (photograph_.empty() && !in_day()) ImGui::Checkbox("night", &night_);
    if (made_night_ || in_day()) night_ui();
    ImGui::SliderFloat("sun azimuth", &sun_azimuth_, -180.0f, 180.0f, "%.0f deg", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("sun elevation", &sun_elevation_, 0.0f, 90.0f, "%.0f deg", ImGuiSliderFlags_AlwaysClamp);
    if (!made_night_) ImGui::SliderFloat("sun strength", &sun_strength_, 0.0f, 20.0f, "%.1f", ImGuiSliderFlags_AlwaysClamp);
    fog_ui();
    ImGui::SliderFloat("sun size", &sun_size_, 0.0f, 5.0f, "%.2f deg", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("sky strength", &sky_, 0.0f, 5.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    if (!path_tracing()) ImGui::SliderInt("shadow rays", &shadow_rays_, 1, kMaxShadowRays, "%d", ImGuiSliderFlags_AlwaysClamp);
}

void ModelScene::day_ui()
{
    if (bool on = in_day(); ImGui::Checkbox("time of day", &on)) time_of_day_ = on ? 12.0f : -1.0f, day_hours_ = 0.0;
    if (!in_day()) return;
    if (float hours = day_settings().hours; ImGui::SliderFloat("hours", &hours, 0.0f, 23.99f, "%.2f", ImGuiSliderFlags_AlwaysClamp)) time_of_day_ = hours, day_hours_ = 0.0;
    ImGui::SliderFloat("times faster than real", &day_speed_, 0.0f, 3600.0f, "%.0f", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
    ImGui::SliderFloat("latitude", &day_place_.latitude, -80.0f, 80.0f, "%.0f deg", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("day of the year", &day_place_.day, 1.0f, 365.0f, "%.0f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("north", &day_place_.north, 0.0f, 360.0f, "%.0f deg", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("haze", &day_place_.haze, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::Checkbox("air before far things", &air_on_);
    ImGui::Checkbox("shadows of clouds", &cloud_shadows_);
    ImGui::SliderFloat("wind up there", &clouds_.wind, 0.0f, 50.0f, "%.0f m/s", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("height of the clouds", &clouds_.height, 0.5f, 4.0f, "%.1f km", ImGuiSliderFlags_AlwaysClamp);
    ImGui::Text("sun %.1f degrees high, exposure %+.1f stops", static_cast<double>(glm::degrees(std::asin(moment_.to_sun.y))), static_cast<double>(moment_.stops));
}

// Each change makes the picture of the sky anew.
void ModelScene::night_ui()
{
    ImGui::SliderFloat("clouds", &night_sky_.clouds, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("city glow", &night_sky_.city, 0.0f, 5.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("city azimuth", &night_sky_.city_azimuth, -180.0f, 180.0f, "%.0f deg", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("stars", &night_sky_.stars, 0.0f, 3.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("moon (where the sun is)", &moon_, 0.0f, 5.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
}

void ModelScene::lens_ui()
{
    ImGui::Checkbox("automatic exposure", &auto_exposure_);
    if (auto_exposure_) {
        ImGui::SameLine();
        ImGui::Text("%+.1f stops", metered_.stops);
        ImGui::SliderFloat("lightens the dark", &exposure_settings_.strength, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
    }
    ImGui::SliderFloat("bloom", &bloom_settings_.share, 0.0f, 0.3f, bloom_settings_.share > 0.0f ? "%.3f of all light" : "off", ImGuiSliderFlags_AlwaysClamp);
    if (bloom_settings_.share > 0.0f) ImGui::SliderFloat("bloom width", &bloom_settings_.width, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
}

void ModelScene::fog_ui()
{
    if (!rain_map_.squares.empty() && !rain_failed_) {
        ImGui::SliderFloat("rain", &rain_amount_, 0.0f, 1.0f, rain_amount_ > 0.0f ? "%.2f" : "off", ImGuiSliderFlags_AlwaysClamp);
        if (float wet = wetness(); ImGui::SliderFloat("wet", &wet, 0.0f, 1.0f, "%.2f", ImGuiSliderFlags_AlwaysClamp)) wet_ = wet;
    }
    if (!plumes_.empty()) {
        ImGui::SliderFloat("steam", &steam_settings_.amount, 0.0f, 3.0f, steam_settings_.amount > 0.0f ? "%.2f" : "off", ImGuiSliderFlags_AlwaysClamp);
    }
    if (!particles_.lines.empty()) ImGui::Checkbox("fire and sparks", &particles_on_);
    if (particles_.lines.wind != glm::vec2(0) && ImGui::Checkbox("wind", &wind_on_)) particle_settings_.wind = wind_on_;
    if (pool_) ImGui::Checkbox("waves", &waves_);
    ImGui::SliderFloat("fog", &fog_settings_.density, 0.0f, 0.2f, fog_settings_.density > 0.0f ? "%.3f per metre" : "off", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
    if (fog_settings_.density <= 0.0f) return;
    ImGui::SliderFloat("fog height", &fog_settings_.height, 0.5f, 200.0f, "%.1f m", ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
    ImGui::SliderFloat("fog glows towards light", &fog_settings_.forward, -0.9f, 0.9f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
}

// book-begin: fast-panel
void ModelScene::fast_ui()
{
    const uint32_t here = fast_switches(renderer_ == 2, fast_built_), on = fast() & here;
    const uint32_t all = here & (renderer_ == 2 ? kFastRealtime : kFast) & fast_built_.worth_it;
    if (renderer_ == 1) ImGui::Text("shown: %s", on == 0 ? "the reference" : "a faster way to the same light");
    uint32_t box = on;
    if (ImGui::CheckboxFlags("fast", &box, all)) fast_choice_ = {.all = (box & all) != 0};   // and no exceptions
    ImGui::Indent();
    for (const FastSwitch& s : kFastSwitches) {
        if (!(here & s.feature)) continue;
        bool checked = (on & s.feature) != 0;
        ImGui::BeginDisabled(s.feature == kTextureCones && !(on & kCompactHits));
        if (ImGui::Checkbox(s.label, &checked)) fast_set(fast_choice_, s.setting, checked ? 1.0f : 0.0f);
        ImGui::EndDisabled();
    }
    ImGui::TextDisabled("opacity micromaps: %s", accel_.micromap ? "built" : "none");
    ImGui::Unindent();
}
// book-end: fast-panel

bool ModelScene::set(std::string_view name, float value)
{
    realtime_.in_sum = 0;       // of nothing but frames with the same settings; the reference compares them itself
    if (name == "exposure") exposure_ = value;
    else if (name == "auto_exposure") auto_exposure_ = value != 0.0f;
    else if (name == "exposure_strength") exposure_settings_.strength = value;
    else if (name == "bloom") bloom_settings_.share = value > 0.0f ? std::min(value, 1.0f) : 0.0f;
    else if (name == "bloom_width") bloom_settings_.width = value;
    else if (name == "fog") fog_settings_.density = fog_settings_checked({.density = value}).density;
    else if (name == "rain") rain_amount_ = value > 0.0f ? std::min(value, 1.0f) : 0.0f;
    else if (name == "rings") rings_ = whole(value, 0, 2);
    else if (name == "wet") wet_ = value >= 0.0f ? std::min(value, 1.0f) : -1.0f;
    else if (name == "streaks") streaks_ = value != 0.0f;
    else if (name == "splashes") splashes_ = value != 0.0f;
    else if (name == "drips") drips_on_ = value != 0.0f;
    else if (name == "pane_drops") pane_drops_on_ = value != 0.0f;
    else if (name == "waves") waves_ = value != 0.0f;
    else if (name == "sun_by_chance") sun_by_chance_ = value != 0.0f;
    else if (name == "steam") steam_settings_.amount = std::isfinite(value) ? std::clamp(value, 0.0f, 10.0f) : 0.0f;
    else if (name == "particles") particles_on_ = value != 0.0f;
    else if (name == "breeze") breeze_ = value > 0.0f ? std::min(value, 2.0f) : 0.0f;
    else if (name == "wind") wind_on_ = particle_settings_.wind = value != 0.0f;
    else if (name == "flames") particle_settings_.flames = value != 0.0f;
    else if (name == "glow") particle_settings_.glow = value >= 0.0f ? std::min(value, 10.0f) : -1.0f;
    else if (name == "sparks") particle_settings_.sparks = value != 0.0f;
    else if (name == "fog_height") fog_settings_.height = value;
    else if (name == "fog_forward") fog_settings_.forward = value;
    else if (name == "fog_lamps") fog_settings_.lamps = static_cast<uint32_t>(whole(value, 0, static_cast<int>(kMaxLightCandidates)));
    else if (name == "fog_frames") fog_settings_.frames = static_cast<uint32_t>(whole(value, 1, static_cast<int>(kMaxFogFrames)));
    else if (name == "fog_passes") fog_settings_.passes = static_cast<uint32_t>(whole(value, 0, static_cast<int>(kMaxFogPasses)));
    else if (name == "tonemapper") tonemapper_ = std::clamp(static_cast<int>(value), 0, 3);
    else if (name == "view") view_ = whole(value, 0, kLastView);
    else if (name == "culling") culling_ = value != 0.0f;
    else if (name == "depth_first") depth_first_ = value != 0.0f;
    else if (name == "view_rays") view_rays_ = value != 0.0f;
    else if (name == "animate") speed_ = value > 0.0f ? std::min(value, 100.0f) : 0.0f;
    else if (name == "time") hold_ = value >= 0.0f ? std::min(value, 1e6f) : -1.0f;
    else if (name == "bend_unseen") bend_unseen_ = value != 0.0f;
    else if (name == "refits") refits_ = static_cast<uint32_t>(std::clamp(value, 0.0f, 100000.0f));
    else if (name == "animation") animation_ = value >= 0.0f && value < 1e6f ? static_cast<uint32_t>(value) : kAllAnimations;
    else if (name == "people") people_ = value != 0.0f;
    else if (name == "glances") glances_ = value != 0.0f;
    else if (name == "copies") copies_ = static_cast<uint32_t>(whole(value, 1, 1 << 20));
    else if (name == "share_triangles") share_triangles_ = static_cast<ShareTriangles>(whole(value, 0, 3));
    else if (name == "compress_textures") compress_textures_ = value != 0.0f;
    else if (name == "impatient") impatient_ = value != 0.0f;
    else if (name == "sun_azimuth") sun_azimuth_ = value;
    else if (name == "sun_elevation") sun_elevation_ = value;
    else if (name == "sun_strength") sun_strength_ = value;
    else if (name == "sun_size") sun_size_ = std::clamp(value, 0.0f, 90.0f);
    else if (name == "shadow_rays") shadow_rays_ = std::clamp(static_cast<int>(value), 1, kMaxShadowRays);
    else if (name == "sky") sky_ = value > 0.0f ? value : 0.0f;
    else if (name == "night") night_ = value != 0.0f;
    else if (name == "clouds") night_sky_.clouds = value;
    else if (name == "city") night_sky_.city = value;
    else if (name == "city_azimuth") night_sky_.city_azimuth = value;
    else if (name == "stars") night_sky_.stars = value;
    else if (name == "land") night_sky_.land = value != 0.0f;
    else if (name == "moon") moon_ = value;
    else if (name == "time_of_day") time_of_day_ = value >= 0.0f ? std::fmod(value, 24.0f) : -1.0f, day_hours_ = 0.0;
    else if (name == "day_speed") day_speed_ = std::isfinite(value) ? value : 0.0f;
    else if (name == "latitude") day_place_.latitude = value;
    else if (name == "day_of_year") day_place_.day = value;
    else if (name == "north") day_place_.north = value;
    else if (name == "haze") day_place_.haze = value;
    else if (name == "air") air_on_ = value != 0.0f;
    else if (name == "cloud_shadows") cloud_shadows_ = value != 0.0f;
    else if (name == "cloud_wind") clouds_.wind = value;
    else if (name == "cloud_wind_from") clouds_.wind_from = value;
    else if (name == "cloud_height") clouds_.height = value;
    else if (name == "break") break_ = whole(value, 0, 1000);
    else if (name == "renderer") renderer_ = whole(value, 0, 2);
    else if (name == "bounces") bounces_ = whole(value, 1, static_cast<int>(kMaxBounces));
    else if (name == "samples") samples_ = whole(value, 0, static_cast<int>(kMaxPathSamples));
    else if (name == "samples_per_frame") samples_per_frame_ = whole(value, 1, static_cast<int>(kMaxSamplesPerFrame));
    else if (name == "seed") seed_ = whole(value, 0, 1 << 20);
    else if (name == "clamp") most_light_ = value > 0.0f ? value : 0.0f;
    else if (name == "lights") choose_lights_ = value != 0.0f;
    else if (name == "light_regions") light_regions_ = value != 0.0f;
    else if (name == "light_candidates") light_candidates_ = whole(value, 1, static_cast<int>(kMaxLightCandidates));
    else if (name == "sweep") sweep_ = value != 0.0f;
    else if (fast_set(fast_choice_, name, value)) return true;
    else if (name == "furnace") furnace_ = value != 0.0f;
    else if (name == "upscaler") upscaler_ = whole(value, 0, 3);
    else if (name == "reflections") reflections_ = whole(value, 0, 2);
    else if (name == "quality") quality_ = whole(value, 0, kUpscalerQualityCount - 1);
    else if (name == "scale") scale_ = std::clamp(value, 0.25f, 1.0f);
    else if (name == "mip_bias") mip_bias_ = std::clamp(value, -8.0f, 8.0f);
    else return set_realtime(name, value);
    return true;
}

// The settings of renderer 2.
bool ModelScene::set_realtime(std::string_view name, float value)
{
    const auto count = [&](int least, uint32_t most) { return static_cast<uint32_t>(whole(value, least, static_cast<int>(most))); };
    if (name == "rt_bounces") realtime_settings_.bounces = count(1, kMaxRealtimeBounces);
    else if (name == "rt_metal_bounces") realtime_settings_.more_for_metal = count(0, kMaxMoreForMetal);
    else if (name == "rt_sky_ray") realtime_settings_.sky_ray = value != 0.0f;
    else if (name == "rt_mirrors") realtime_settings_.mirrors = value != 0.0f;
    else if (name == "rt_mirror_blur") realtime_settings_.mirror_blur = count(0, 64);
    else if (name == "rt_later_sky") realtime_settings_.later_sky_rays = value != 0.0f;
    else if (name == "rt_light_candidates") realtime_settings_.light_candidates = count(0, kMaxLightCandidates);
    else if (name == "rt_later_candidates") realtime_settings_.later_candidates = count(0, kMaxLightCandidates);
    else if (name == "rt_clamp") realtime_settings_.most_light = value > 0.0f ? value : 0.0f;
    else if (name == "rt_sum") add_up_ = value != 0.0f;
    else if (name == "moving_shadows") moving_shadows_ = value != 0.0f;
    else if (name == "moving_frames") shadow_settings_.most_frames = count(1, kMaxShadowFrames);
    else if (name == "moving_passes") shadow_settings_.passes = count(0, kMaxShadowPasses);
    else if (name == "moving_softness") shadow_settings_.softness = value;
    else if (name == "denoise") denoise_ = value != 0.0f;
    else if (name == "denoise_steps") denoiser_settings_.stages = count(0, kAllDenoiseStages);
    else if (name == "denoise_frames") denoiser_settings_.most_frames = count(1, kMaxDenoiserFrames);
    else if (name == "denoise_passes") denoiser_settings_.passes = count(0, kMaxFilterPasses);
    else if (name == "denoise_difference") denoiser_settings_.difference = value;
    else if (name == "denoise_old_light") denoiser_settings_.old_light = value;
    else return false;
    return true;
}

void ModelScene::destroy(Gpu& gpu)
{
    // First whatever is still being made: from the model, with our layouts.
    weather_made_ = {};
    lamps_made_ = {};
    triangles_made_ = {};
    day_made_ = {};
    pipelines_made_.reset();
    reconstruction_made_ = {};
    dlss_.reset();   // before everything they were handed
    reconstruction_.reset();
    for (VkPipeline* pipeline : {&depth_, &opaque_, &masked_, &moving_opaque_, &moving_masked_, &bent_opaque_, &bent_masked_, &lighting_}) {
        if (*pipeline) vkDestroyPipeline(gpu.device, *pipeline, nullptr);
        *pipeline = VK_NULL_HANDLE;
    }
    for (VkPipelineLayout* layout : {&layout_, &lighting_layout_}) {
        if (*layout) vkDestroyPipelineLayout(gpu.device, *layout, nullptr);
        *layout = VK_NULL_HANDLE;
    }
    if (lighting_set_layout_) vkDestroyDescriptorSetLayout(gpu.device, lighting_set_layout_, nullptr);
    lighting_set_layout_ = VK_NULL_HANDLE;
    pathtracer_destroy(gpu, paths_);
    guides_destroy(gpu, guides_);
    realtime_paths_destroy(gpu, realtime_);
    denoiser_destroy(gpu, denoiser_);
    moving_shadows_destroy(gpu, shadows_);
    tonemap_destroy(gpu, tonemap_);
    bloom_destroy(gpu, bloom_);
    auto_exposure_destroy(gpu, metered_);
    fog_destroy(gpu, fog_);
    steam_destroy(gpu, steam_);
    water_destroy(gpu, water_);
    particles_destroy(gpu, particles_);
    rain_destroy(gpu, rain_);
    pane_drops_destroy(gpu, pane_drops_);
    sky_motion_destroy(gpu, sky_motion_);
    taa_destroy(gpu, taa_);
    image_destroy(gpu, upscaled_);
    image_destroy(gpu, hdr_);
    gbuffer_destroy(gpu, gbuffer_);
    gbuffer_rays_destroy(gpu, gbuffer_rays_);
    world_rays_destroy(gpu, world_rays_);
    for (GpuBuffer& buffer : frame_data_) buffer_destroy(gpu, buffer);
    environment_destroy(gpu, environment_);
    if (day_.layout) day_sky_destroy(gpu, day_);
    fast_triangles_destroy(gpu, triangles_);
    moving_destroy(gpu, moving_buffers_);
    skinning_destroy(gpu, skinning_);
    sway_destroy(gpu, sway_);
    light_list_destroy(gpu, lights_);
    data_.reset();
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
    return std::make_unique<ModelScene>();
}
