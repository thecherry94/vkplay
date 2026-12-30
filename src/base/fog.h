// Fog that light falls through: beams under a skylight, the glow of a city
// over a wet street. One kind of fog fills the whole world and gets thinner
// with height; light is scattered in it once, on its way to the camera, from
// the sun (or moon) and from the surroundings, both blocked by what stands in
// between. Its shader is shaders/fog.slang, the maths of the medium
// shaders/fog_medium.slang.
//
// It is added to the lit picture at render size, before any upscaler. What it
// leaves out: surfaces are lit as if the air were clear, light is not
// scattered a second time, mirrors and light paths do not see the fog, and
// lamps light it only as far as they are in the scene's light list.
#pragma once

#include "base/compute.h"
#include "base/gbuffer.h"
#include "base/gpu.h"
#include "base/gpu_timers.h"
#include "base/image.h"
#include "base/pathtracer.h"   // PathBand

#include <glm/glm.hpp>

#include <vector>

struct FogSettings {
    float density = 0.0f;       // share of light lost per metre at height 0; 0: no fog
    float height = 10.0f;       // metres of height over which it thins to 37 %
    float forward = 0.6f;       // -0.9 to 0.9: how much light keeps its direction; 0: scattered evenly
    uint32_t lamps = 8;         // points on lamps looked at before a ray goes to one (light_list.h); 0: lamps do not light the fog
    uint32_t frames = 32;       // in the mean; 1: no memory
    uint32_t passes = 3;        // of the blur, each twice as wide as the one before; see also fog_passes
    bool small_groups = false;  // rays from groups of 32 threads (kSmallGroups in fast_paths.h); the same fog
    // A lamp that has just been switched: xyz where it is, w: up to how many metres from it the fog
    // forgets the light of earlier frames, the more the closer. 0: none.
    glm::vec4 switched = {};
    // A hall that has air in it while there is none outside: a cylinder, xyz its middle, w its radius; xyz its axis, of length 1, w half its length. The fog fills it evenly
    // (`height` counts for nothing) and is nowhere else. Radius 0: it fills the world.
    glm::vec4 room = {}, room_axis = {0, 0, 1, 0};
    uint32_t mistake = 0;       // a deliberate one, see fog.slang
};
constexpr uint32_t kMaxFogFrames = 64, kMaxFogPasses = 4;
// Mistakes made on this side: what was seen before a cut stays; light that has
// changed is remembered (steam does the same).
constexpr uint32_t kBreakFogIgnoresCut = 135, kBreakOldLight = 171;
constexpr uint32_t kBreakFogNotTold = 431;          // nobody says that a lamp was switched
// Each colour of the sun is judged by itself, however little it adds to the light of the sky.
constexpr uint32_t kBreakColoursAlone = 405;
constexpr uint32_t kBreakFogRowsMissing = 340;      // small groups, but no more of them than of the large ones
constexpr uint32_t kBreakFogAsInALane = 553;        // among very many lamps the blur is no wider than among few
FogSettings fog_settings_checked(FogSettings settings);
// The passes of the blur in this scene. Among so many lamps that the fog asks their regions, the bulb beside a line of sight is found
// so rarely that its light comes in puffs. One more pass spreads them.
uint32_t fog_passes(const FogSettings& checked, const LightListRef& lights);

// The light in the fog is found for one pixel in four.
VkExtent2D fog_size(VkExtent2D picture);
// Rows traced per dispatch: two rays per pixel, with lamps three, limited as
// for paths.
std::vector<PathBand> fog_bands(VkExtent2D fog, bool lamps);

// Everything that lights the air, to be compared from frame to frame. Not in it:
// lamps that move or things that throw another shadow.
struct AirLit {
    PathLight light;
    float forward = 0.0f;
    bool lamps = false;
    VkDeviceAddress surroundings = 0;   // another picture has another place
    float sky = 0.0f;                   // light from the sky on a level ground, if the sky changes with the time of day; else 0
};
AirLit air_lit(const FogSettings& checked, const PathLight& light, const PathScene& scene);
// How many frames may be in a mean of light in the air, `now` included, if it
// was lit like `before` a frame ago: `most` while nothing changes, 1 after a
// switch, and something in between while the light changes slowly.
uint32_t air_memory(const AirLit& before, const AirLit& now, uint32_t most, uint32_t mistake = 0);

// Must match FogFrame in shaders/fog.slang.
struct FogFrame {
    ViewRays view, previous;
    glm::vec4 moved = {};               // xyz: camera position now minus before
    PathLight light;
    glm::vec4 medium = {};              // density at height 0, 1 / height, forward
    glm::vec4 switched = {};            // as in FogSettings, and the next two
    glm::vec4 room = {}, room_axis = {};
    glm::uvec4 options = {};            // number of the frame, 1 = there is a past, most frames in the mean, mistake
    VkDeviceAddress vertices = 0, indices = 0, instances = 0, materials = 0;
    uint32_t beams = 0;                 // 1: Fog::seen holds the frame before, 2: Fog::beams_apart
    uint32_t unused = 0;                // puts the four-component members of `environment` at multiples of 16 bytes
    PathEnvironment environment;
    LightListRef lights;
};
struct FogPast {
    ViewRays view;                      // of the previous frame
    AirLit lit;
};
// previous: null if there was no frame before this one that counts.
FogFrame fog_frame(const FogSettings& checked, const ViewRays& view, const FogPast* previous, const PathLight& light,
                   const PathScene& scene, uint32_t frame);

struct Fog {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline scatter = VK_NULL_HANDLE, scatter_small = VK_NULL_HANDLE, remember = VK_NULL_HANDLE, blur = VK_NULL_HANDLE, apply = VK_NULL_HANDLE;
    GpuBuffer frames[kFramesInFlight];  // FogFrame
    // At fog_size. rgb: light arriving in the fog, turned towards the camera;
    // a: of `found` the opacity of the fog up to the visible surface, of
    // `mean` the number of frames.
    GpuImage found[2], mean[2];         // this frame's and the previous one's, taking turns
    GpuImage blurred[2];
    // The beams of free lamps (shaders/beams.slang): their light, and how much of it gets there, taking turns. They exist once there has been one.
    GpuImage beams, seen[2];
    SoonPipelines beam_shaders;                     // to find them, the same in small groups, to remember what is seen, to mix them in
    bool patient = true;                            // wait for these, so that every run has the same pictures. A window does not
    bool has_beams = false, had_beams = false;      // in this frame, and in the one before
    bool beams_apart = false;                       // fog_draw leaves them out, and fog_lay_beams adds them to another picture, one that no denoiser sees. Set before fog_trace
    uint32_t newest = 0;
    const GpuImage* light = nullptr;    // the finished one of the last fog_draw: one of the images above, readable by compute shaders
    bool fresh = true;                  // the images have no layout and no contents
    bool traced = false;                // fog_trace has found something for fog_draw,
    uint32_t passes = 0;                //   which blurs it so many times
    FogPast past;
};

bool fog_create(Gpu& gpu, VkDescriptorSetLayout textures, Fog& out);
// For a picture of this size; also forgets everything. The GPU must be idle.
// 0x0: only frees the images.
bool fog_resize(Gpu& gpu, VkExtent2D picture, Fog& fog);
void fog_destroy(Gpu& gpu, Fog& fog);

// In two parts, because finding the light needs nothing that others work out in
// this frame, and takes the longer part of the time. fog_trace sends the rays. It waits for
// nobody: before it, the passes of the previous frame must be done and the G-buffer readable
// by compute shaders, and between it and fog_draw belongs a compute_barrier. What runs beside it
// may write `hdr`. frame: number since the last cut; 0: nothing of the frames before may be used.
void fog_trace(Gpu& gpu, Fog& fog, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const PathScene& scene, const GBuffer& gbuffer,
               const GpuImage& hdr, const ViewRays& view, const PathLight& light, uint32_t frame, const FogSettings& settings);
// Adds the fog, if fog_trace has found any, to `hdr`, in GENERAL and written by
// compute shaders, before and after.
void fog_draw(Fog& fog, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& hdr);
// With Fog::beams_apart, after fog_draw: adds the beams to `to`, as large as the picture and in GENERAL as well.
void fog_lay_beams(Fog& fog, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& to);
