// Path-traced light in real time: from every surface in the G-buffer one ray
// to the sun and one path of a few bounces. The result is noisy light in
// three images, made to be filtered: by base/denoiser.h, or by anything else
// that wants the same (NVIDIA's Ray Reconstruction). realtime_compose then
// puts the picture together. Shaders: realtime_paths.slang,
// realtime_compose.slang. How right it is, pathtracer.h can tell.
#pragma once

#include "base/compute.h"
#include "base/buffer.h"
#include "base/gbuffer.h"
#include "base/image.h"
#include "base/panes.h"
#include "base/pathtracer.h"   // PathFrame

#include <cstdint>
#include <functional>
#include <future>
#include <map>
#include <string>
#include <vector>

// book-begin: signals
// One frame's light, at the size of the G-buffer.
//
// All three are in the layout GENERAL between passes, usable as sampled and as
// storage images, and are written by compute shaders. Undefined before the
// first realtime_paths_draw after a resize, complete after each. Linear
// light, no exposure, no limit on brightness but that of the format; never
// NaN, infinite or negative. Pixels with nothing but sky hold 0 everywhere.
// The noise is different in every frame, and the picture is shifted by the
// frame's jitter like the G-buffer.
//
// The pixel's colour is, with material_shares from material_split.slang,
//     emission + diffuse_light.rgb * shares.diffuse + specular_light.rgb * shares.specular
//              + max(sun_visibility, 0) * brdf * cosine * sunlight
// and the mean of that over many frames is what the reference path tracer
// shows, for the same number of bounces and without a limit on light.
struct LightSignals {
    // R16G16B16A16_SFLOAT. rgb: light from the sky, from other surfaces and
    // from glowing things, scattered by the visible surface, divided by its
    // diffuse share. Direct sunlight is not in it.
    // a: metres to the first thing the path met; kSkyDistance: it met
    // nothing; 0: not known.
    GpuImage diffuse_light;
    // R16G16B16A16_SFLOAT. The same for the mirrored part, divided by the
    // specular share. a: as above, but 0 if the path did not go where the
    // surface mirrors to: then this frame says nothing about the distance.
    GpuImage specular_light;
    // R32_SFLOAT. 1 if the ray to a random point of the sun met nothing, else
    // 0 or less: minus the metres to something that is in the way. With a sun
    // of size 0 there is no noise in it.
    GpuImage sun_visibility;

    // Smooth surfaces (is_mirror in mirrors.slang) are looked through: what
    // matters is the surface that is seen in them. There specular_light.rgb is
    // the light that falls on that one, without the sun and divided by
    // mirror_color, and the mirrored part of the pixel's colour is
    //     (mirror_direct + specular_light.rgb * mirror_color) * what the mirror returns
    // This share is not divided out before, so it must be right: facet_returns
    // in mirrors.slang, and not shares.specular, which is a rough fit.
    // All R16G16B16A16_SFLOAT.
    GpuImage mirror_place;      // xyz: where it is, minus the camera; w: metres from the mirror; 0: this pixel is no mirror
    GpuImage mirror_normals;    // xy: its normal, zw: its triangle's, both octahedral
    GpuImage mirror_color;      // rgb: its diffuse and specular share together; 0: sky
    GpuImage mirror_direct;     // rgb: what it sends by itself and of the sun; or the sky. No noise in it
    GpuImage past_mirror_place, past_mirror_normals;    // the previous frame's
    // Only if there is thin glass. rgb: how much light passes all panes in front of the
    // surface; a: how much of what it shows the nearest one mirrors, 0: no pane here.
    // Where there is one, it takes the mirror's place in the images above:
    // specular_light.a is minus the metres from the camera to it, diffuse_light holds all
    // light of the surface behind, divided by both shares together, and
    //     seen = pane.rgb * (all that light) + pane.a * (mirror_direct + specular_light.rgb * mirror_color).
    // Where there is none, rgb is the colour of the sun behind tinted panes, 0: as ever.
    GpuImage pane;
    // rgb: how far that surface has come by itself since then, in metres. The
    // image only exists where something can move; other pixels hold rubbish.
    GpuImage mirror_came;

    // Shadows of moving things (RealtimeSettings::moving_shadows). diffuse_light and
    // specular_light then hold what would arrive if these things were not there, and
    // the first of these images what of it they take away, for base/moving_shadows.h.
    // They exist only where something can move. Things that can move themselves, and what
    // mirrors show, are left as they were.
    // R16G16B16A16_SFLOAT, as the other.
    GpuImage lost_light;        // rgb: of the diffuse and the specular light together, each as much as the material makes of it
    GpuImage whole_light;       // rgb: what diffuse_light and specular_light hold, put together in the same way
    // Lamps that travel and vanish (free_light.slang), as their light comes back from the surface. They exist once there has been one.
    GpuImage free_light;        // rgb: light that is added to all other
    GpuImage free_over;         // rgb: light for `free_calm`, without shadows. This and the next two only with RealtimeSettings::free_apart
    GpuImage free_blocked;      // rgb: how much of that does not get here; the alphas: see free_light.slang
    GpuImage free_calm;         // rgb: light to be laid over the enlarged picture, a: 0
    GpuImage shadow_way;        // xy: where that shadow was a frame ago, in pixels from here; z: metres to the thing that casts it, or 0
};
constexpr float kSkyDistance = 60000.0f;   // SKY_DISTANCE in realtime_paths.slang
// book-end: signals

struct RealtimeSettings {
    uint32_t bounces = 3;           // surfaces a path touches at most, the visible one included
    uint32_t more_for_metal = 5;    // and so many more if it goes from metal to metal at once; at most kMaxMoreForMetal
    bool sky_ray = true;            // from the visible surface, one ray to a bright part of the sky
    bool free_lamps = false;        // there are lamps that travel and vanish: a ray more from each surface
    bool free_apart = false;        // their light on what one sees does not go to the denoiser, but into LightSignals::free_calm (realtime_lay_over)
    bool panes = false;             // there is thin glass in the scene (cs_find_panes, cs_panes)
    bool mirrors = true;            // look through smooth surfaces (cs_mirrors)
    uint32_t mirror_blur = 16;      // looks aside per pixel for what the surface's tiny facets add; 0: exact mirrors
    bool later_sky_rays = false;    // and from the later ones too; every surface sends one to the sun
    uint32_t light_candidates = 4;  // points on lamps that the visible surface looks at before it sends a ray to one (light_list.h)
    uint32_t later_candidates = 1;  // the same for later surfaces; 0: lamps are found by chance
    // By day what lies under the open sky gets a shader of its own, which finds lamps by chance. 0: never, 1: if the scene has a map of its roofs (rain_map.h), 2: also without, for tests
    uint32_t lamps_by_chance = 1;
    bool moving_shadows = false;    // keep the shadows of moving things apart, if anything can move
    float most_light = 0.0f;        // limit for the light a path brings; 0: none. Darkens, but spares the filter bright dots
    uint32_t seed = 0;
    uint32_t mistake = 0;           // a deliberate one, see realtime_frame.slang
    uint32_t features = 0;          // FastFeature; of these kFastInShader, see fast_paths.h
};

// book-begin: plan
// Limits that hold whatever the settings say, see pathtracer.h.
constexpr uint32_t kMaxRealtimeBounces = 16;   // MAX_REALTIME_BOUNCES in realtime_paths.slang
constexpr uint32_t kMaxMoreForMetal = 8;       // MOST_MORE_FOR_METAL there
// Rays per pixel at most: to the sun, the sky and a lamp from the visible
// surface; then per bounce one onwards and one to three to lights, where the
// last bounce only looks for the sky and what glows. Looking at lamps counts
// too, see lamp_rays. In a mirror the same again; and a pane is one, for which
// two shaders have to look with a ray of their own.
constexpr uint32_t realtime_rays(const RealtimeSettings& s)
{
    return (2 + lamp_rays(s.light_candidates) + s.bounces + (s.bounces - 1) * ((s.later_sky_rays ? 2 : 1) + lamp_rays(s.later_candidates)) + (s.free_lamps ? s.bounces + 1 : 0)) *
               (s.mirrors || s.panes ? 2 : 1) + (s.panes ? 2 : 0);
}
// Pieces of path per pixel in one dispatch, counted as more where lamps are
// chosen, as in path_segments. Mirrors have dispatches of their own. All of the picture
// may be metal, so a dispatch allows for that; a frame (above) does not, since metal hardly ever fills one.
constexpr uint32_t realtime_segments(const RealtimeSettings& s)
{
    RealtimeSettings plain = s;
    plain.light_candidates = plain.later_candidates = 0;
    plain.free_lamps = false;
    const uint32_t usual = realtime_rays(plain);
    return (path_segments(s.bounces + s.more_for_metal) * realtime_rays(s) + usual - 1) / usual;
}
// Within the limits. If the picture is so large that one frame would trace more
// than kMaxPictureRays, first goes what only costs calm: mirrors are not looked
// through, lamps are found by chance. Fewer bounces, which lose light, come last.
RealtimeSettings realtime_settings_checked(RealtimeSettings settings, VkExtent2D extent);
// What was left out of `wanted`, in words for the log and the panel. Empty: nothing.
std::string realtime_settings_less(const RealtimeSettings& wanted, const RealtimeSettings& traced);
// The rows of one frame in portions of at most kMaxPathSegmentsPerDispatch.
std::vector<PathBand> realtime_bands(VkExtent2D extent, const RealtimeSettings& settings);
// book-end: plan

// Must match PathsPush in shaders/realtime_paths.slang.
struct PathsPush {
    VkDeviceAddress frame;
    uint32_t first_row, row_count;
    uint32_t first_column = 0, column_count = 0;
};
// Must match RealtimeFrame in shaders/realtime_frame.slang.
struct RealtimeFrame {
    PathFrame paths;
    glm::uvec4 options = {};        // frame, sky ray, later sky rays, lamp candidates of later surfaces
    glm::uvec4 show = {};           // debug view, pictures in the sum
    WaysRef ways;
};

// The second shader of the day (others_business in shaders/realtime_paths.slang). It is wanted in the middle of a run, when day breaks, and nobody waits for it:
// today's goes on alone until it is there.
struct OpenSkyShaders {
    VkPipeline paths = VK_NULL_HANDLE, mirrors = VK_NULL_HANDLE;
    std::future<bool> making;               // on another thread
    bool ready = false;                     // asked for no more; one that could not be made stays 0
};

// The shaders of one choice of features.
struct TraceShaders {
    VkPipeline paths = VK_NULL_HANDLE, mirrors = VK_NULL_HANDLE, find_panes = VK_NULL_HANDLE, panes = VK_NULL_HANDLE, clear = VK_NULL_HANDLE, pool = VK_NULL_HANDLE;
};
// Likewise wanted in the middle of a run: when somebody switches a torch on. Until they are there the lamp lights what one sees (free_light.slang), and no light
// of it bounces.
struct SoonShaders {
    TraceShaders shaders;
    std::future<bool> making;
};

struct RealtimePaths {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    std::map<uint32_t, TraceShaders> trace;  // by what is on of FastFeature; created when first asked for, 0 at once. The panes' only with kPanesInShader, those for glass and water with kClearInShader
    std::map<uint32_t, OpenSkyShaders> open_sky;                 // by the features of today's shader
    std::map<uint32_t, SoonShaders> soon;                        // those with free lamps, while they are being made
    bool two_shaders = false;                                    // in the frame before
    bool patient = true;                                         // wait for them, so that every run has the same pictures. A window does not
    std::map<uint32_t, SoonPipelines> free_light;                // by those features that it asks for: free_light.slang, and cs_lay_over
    uint32_t light_features = 0;                                 //   and those of this frame
    VkPipeline compose = VK_NULL_HANDLE;
    bool lays_over = false;                // this frame does
    VkPipeline first_mirrors = VK_NULL_HANDLE, shrink_mirrors = VK_NULL_HANDLE;
    VkSampler between = VK_NULL_HANDLE;
    GpuBuffer frames[kFramesInFlight];     // RealtimeFrame; for the paths a uniform buffer, for realtime_compose behind an address
    GpuBuffer sheets[kFramesInFlight];     // PaneSheets; a uniform buffer, because every ray reads it
    GpuBuffer counters[kFramesInFlight];   // PathCounters
    LightSignals signals;
    GpuImage mirror_levels;                // what mirrors show, and smaller pictures of it, for realtime_compose
    bool soft_mirrors = false;             // this frame wants them
    bool traced = false;                   // realtime_paths_draw has written this frame's data for realtime_compose
    bool moving_shadows = false;           // this frame's signals hold them
    GpuImage sum;                          // 32-bit float; exists once it was asked for
    bool fresh = true;                     // the images have no layout yet
    bool show_unwritten = false;           // for tests: light that nobody has written is far below 0 instead of 0
    uint32_t in_sum = 0;                   // pictures added up
    uint64_t dropped = 0, gave_up = 0;     // as in PathTracer
};

bool realtime_paths_create(Gpu& gpu, VkDescriptorSetLayout textures, RealtimePaths& out);
// The GPU must be idle. 0x0: only frees the images, while nothing is drawn.
// moves: something in the scene can (PathScene::moves). travels: and leaves its place, so its shadows may be kept apart.
// panes: PathScene::panes.
bool realtime_paths_resize(Gpu& gpu, VkExtent2D extent, RealtimePaths& paths, bool moves, bool travels, bool panes);
void realtime_paths_destroy(Gpu& gpu, RealtimePaths& paths);

// Which variant of the shaders these settings need: a sum of FastFeature and what is told besides.
// s: within the limits. Of the scene only this counts: whether there are triangles, lamps, rain and panes,
// and what is shared, moves or deforms. travels: as for realtime_paths_resize.
uint32_t realtime_features(const RealtimeSettings& s, const PathScene& scene, bool travels);
// Makes that variant now, instead of in the first frame that wants it. These shaders are the largest of all, so
// whoever knows early what they will be, while others are still being made, saves seconds at the first start.
// The same for the second shader of the day, while others are made too (PipelineBatch): then it is there from the first picture on.
void realtime_open_sky_prepare(Gpu& gpu, RealtimePaths& paths, uint32_t features);
void realtime_paths_prepare(Gpu& gpu, RealtimePaths& paths, uint32_t features, bool pool = false);

// Fills `signals`. The G-buffer must be readable (gbuffer_end). `hdr` is only
// bound, not used. frame: counts up; restarts after a cut. The last paths may still be on their
// way when it returns: others can send rays beside them, and before anybody reads `signals` belongs a compute_barrier.
// first: records work that has few threads, each of which takes long, and that nobody reads in this frame. It
// starts just before the paths, so that they fill the card while it waits for memory.
void realtime_paths_draw(Gpu& gpu, RealtimePaths& paths, VkCommandBuffer cmd, uint32_t slot, const PathScene& scene,
                         const GBuffer& gbuffer, const GpuImage& hdr, const ViewRays& view, const PathLight& light,
                         uint32_t frame, const RealtimeSettings& settings, const std::function<void()>& first = {});

// Fills LightSignals::free_calm, if this frame has light that goes past the denoiser, and returns it; else null. In the same frame, after everything that lies between the camera and the surfaces has been
// added to `hdr` (fog, steam), which says in alpha how much of them is still seen. Whoever enlarges the picture lays it over.
const GpuImage* realtime_lay_over(RealtimePaths& paths, VkCommandBuffer cmd, uint32_t slot, const GBuffer& gbuffer, const GpuImage& hdr);

// The light that realtime_compose uses: the signals as they are, or what a
// filter made of them. history: frames in alpha, for debug view 15.
struct FilteredLight {
    const GpuImage *diffuse = nullptr, *specular = nullptr, *sun = nullptr, *history = nullptr;
};
FilteredLight unfiltered(const RealtimePaths& paths);

// Adds light and sky to the emission in `hdr` (layout GENERAL, and it stays
// that). In the same frame, after realtime_paths_draw. view: 0, or a debug
// view from 9 on (realtime_compose.slang). add_up: show the mean of all
// frames since the last resize, for tests with a still camera; not to be
// switched without a resize.
bool realtime_compose(Gpu& gpu, RealtimePaths& paths, VkCommandBuffer cmd, uint32_t slot, const GBuffer& gbuffer,
                      const GpuImage& hdr, const FilteredLight& light, uint32_t view, bool add_up);
