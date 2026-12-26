// Steam that rises from a pot or a grate and dissolves: a few small plumes,
// lit by lamps, sky and sun like the fog (fog.h), and drawn over it. A model
// brings its plumes along in a file steam.txt beside it. Shaders:
// shaders/steam.slang (what it does, and why the light is kept apart) and
// shaders/steam_column.slang (how dense it is).
//
// What it leaves out: steam throws no shadow, not even on itself; light is
// scattered once; mirrors do not show it, and neither does the path tracer.
#pragma once

#include "base/fog.h"

#include <filesystem>
#include <span>
#include <string_view>

struct Plume {
    glm::vec3 base = {};        // the middle of its lower end, in metres
    float radius = 0.1f;        // there; at the top three times as much
    float height = 1.0f;
    float density = 5.0f;       // share of light lost per metre in the middle of the lower end
    float speed = 0.5f;         // metres per second upwards
    glm::vec2 lean = {};        // how far the wind has carried it at the top: metres along x and z
    bool outside = false;       // gusts get to it (wind.h)
};
constexpr uint32_t kMaxPlumes = 8;          // MAX_PLUMES in steam.slang
// In metres. Steam closer to the camera is thinner: whoever stands before a plume would else see a wall of it, all of one colour.
constexpr float kSteamClose = 4.0f;
constexpr uint32_t kSteamCells = 256;       // CELLS_PER_PLUME
constexpr uint32_t kSteamShares = 4;        // SHARES: threads for each cell
constexpr uint32_t kSteamTries = 4;         // TRIES of each; up to three rays for each of them
// Deliberate mistakes: it does not rise; its light is remembered however the
// camera moves. 151 and 152: steam.slang.
constexpr uint32_t kBreakSteamStands = 153, kBreakSteamOldSide = 154;
constexpr uint32_t kBreakSteamAsleep = 566;     // whoever is not in the picture is never looked after
constexpr uint32_t kBreakSteamAWall = 684;      // right before the camera as dense as anywhere
constexpr uint32_t kBreakSteamWakesOld = 850;   // whoever comes back from far away finds the light of long ago

// Lines `x y z radius height density speed`, and if wanted `lean_x lean_z`;
// # starts a comment. On false,
// `line` is the one that is wrong, and `plumes` stays as it was.
bool parse_plumes(std::string_view text, std::vector<Plume>& plumes, uint32_t& line);
// Those of a model: from steam.txt in its folder. None if there is no such
// file, or (with a warning) if it is damaged.
std::vector<Plume> plumes_of_model(const std::filesystem::path& model);

struct SteamSettings {
    float amount = 0.0f;        // times the density of every plume; 0: no steam
    uint32_t frames = 48;       // in the mean of its light
    float billows = 1.0f;       // 0: a calm column without any noise, for tests
};

// Must match Plume in shaders/steam_column.slang.
struct PlumeData {
    glm::vec4 base;             // w: radius
    glm::vec4 shape;            // height, density, how far the billows have risen, billows
    glm::vec4 more;             // lean, most frames in the mean of its light, kSteamClose
};
// Must match SteamFrame in shaders/steam.slang.
struct SteamFrame {
    ViewRays view;
    PathLight light;
    glm::vec4 fog = {};         // density at height 0, 1 / height, forward, 1 = there is a past
    glm::uvec4 options = {};    // number of the frame, whose light is looked for (their numbers, 3 bits each; from bit 24 how many), plumes, mistake
    VkDeviceAddress vertices = 0, indices = 0, instances = 0, materials = 0;
    VkDeviceAddress cells = 0;
    PathEnvironment environment;
    LightListRef lights;
    PlumeData plumes[kMaxPlumes] = {};
};
// The light in a plume was turned towards where the camera was. It counts only
// as long as the camera sees the plume from about the same side; turning on the
// spot changes nothing. before, now: where the camera was a frame ago, and is.
uint32_t steam_memory(const Plume& plume, glm::vec3 before, glm::vec3 now, uint32_t most);
// How things were when the light in a plume was last looked for.
struct SteamPast {
    glm::vec3 camera[kMaxPlumes] = {};
    AirLit lit[kMaxPlumes];
    bool known[kMaxPlumes] = {};            // false: nobody has looked for it yet, or it has slept since
};
// book-begin: steam-far
// How much of a plume shows from there: 1, and from where it is 2.5 pixels wide to where it is 2 less and less, down to 0. Pixels of a picture 1080 high
// that shows 60 degrees; what one sees through a telescope is somebody else's business.
float steam_shows(const Plume& plume, glm::vec3 camera);
constexpr float kSteamFar = 468, kSteamFades = 374;     // times its width at the top: there it is 2 and 2.5 pixels wide
// Beyond that it sleeps: nobody looks for its light. It wakes so many metres before anything of it shows, and begins anew.
constexpr float kSteamWakes = 40;
// book-end: steam-far
// Whose light is looked for in this frame: all that are in the picture, and one of the others,
// so that nobody comes into it with light from long ago. By their numbers in `plumes`. Those that sleep never.
std::vector<uint32_t> steam_turns(std::span<const Plume> plumes, const ViewRays& view, uint32_t frame, bool all = false, uint32_t mistake = 0);
inline uint32_t steam_turns(const SteamFrame& frame) { return frame.options.y >> 24; }      // how many they are
// Notes for the next frame what this one has seen.
void steam_remember(SteamPast& past, const SteamFrame& frame, const AirLit& lit);
// clock: seconds. With the same clock the steam is the same. before: null if
// there was no frame before this one that counts.
SteamFrame steam_frame(const SteamSettings& settings, const std::vector<Plume>& plumes, const FogSettings& fog, const ViewRays& view,
                       const PathLight& light, const PathScene& scene, uint32_t frame, const SteamPast* before, double clock);

constexpr uint32_t kSteamStored = kMaxPlumes * kSteamCells * (1 + kSteamShares);

struct Steam {
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline shine = VK_NULL_HANDLE, remember = VK_NULL_HANDLE, mix = VK_NULL_HANDLE;
    GpuBuffer frames[kFramesInFlight];      // SteamFrame
    GpuBuffer cells;                        // light, kSteamStored times vec4
    bool fresh = true;                      // nothing in the cells yet
    uint32_t traced = 0;                    // plumes whose light steam_trace has found for steam_draw, of `drawn`
    uint32_t drawn = 0;
    SteamPast past;
};
bool steam_create(Gpu& gpu, VkDescriptorSetLayout textures, Steam& out);
void steam_destroy(Gpu& gpu, Steam& steam);

// In two parts, as the fog. steam_trace sends the rays that find the light in the plumes, beside
// others (see fog_trace). air: the fog's settings; density 0 for a picture without fog. Does nothing without plumes.
void steam_trace(Gpu& gpu, Steam& steam, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const PathScene& scene, const GBuffer& gbuffer,
                 const GpuImage& hdr, const ViewRays& view, const PathLight& light, uint32_t frame, double clock,
                 const std::vector<Plume>& plumes, const SteamSettings& settings, const FogSettings& air);
// Draws these plumes into `hdr`, after the fog. fog_light: Fog::light of this
// frame, null without fog. The rest as for fog_draw.
void steam_draw(Steam& steam, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& hdr, const GpuImage* fog_light);
