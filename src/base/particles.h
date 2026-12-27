// What glows in the air: the flames of a wood fire, the sparks that fly from it, and those
// that a loose contact throws. A model brings them along in a file particles.txt beside it.
// Drawn over the finished picture, after denoiser and upscaler (shaders/particles.slang,
// sparks.slang, flames.slang): nothing of it stays where it was for a second frame, so there is nothing that a
// denoiser could recognise.
//
// They light the scene without a ray more than before. A fire has embers and a sign has its
// tubes, and those are lamps of the model already: here it is said how brightly they
// glow at the moment (Flicker).
//
// What it leaves out: single sparks light nothing, not even the smoke; mirrors other than level water do
// not show any of it, and neither does the reference path tracer, which has only the lamps that flicker.
#pragma once

#include "base/buffer.h"
#include "base/gbuffer.h"
#include "base/gpu_timers.h"
#include "base/light_list.h"
#include "base/model_data.h"
#include "base/path_scene.h"
#include "base/rain.h"          // MirrorDistance

#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

constexpr uint32_t kMostFires = 4, kMostSparkSources = 8, kMostWaters = 4, kMostSparks = 1024;
constexpr uint32_t kMostFlameRectangles = kMostFires * (1 + kMostWaters);
constexpr uint32_t kStepsPerSecond = 120, kLongestSpark = 264;     // STEPS_PER_SECOND and LONGEST in sparks.slang

// Must match SparkSource::slots.w in shaders/sparks.slang.
enum class SparkKind : uint32_t { Fire, Contact };

// book-begin: particles-file
// What a line of particles.txt says.
struct FlameLine {              // flames x y z  radius width height lean
    glm::vec3 middle = {};      // of a ring on which it burns; with radius 0 a heap
    float radius = 0, width = 0.1f, height = 0.3f;
    float lean = 0;             // how far the tips lean outwards, in metres
};
struct SparkLine {
    SparkKind kind = SparkKind::Fire;
    glm::vec3 from = {};
    float radius = 0.1f;        // of the place they come from
    float rate = 10;            // sparks x y z  radius rate rise: about so many a second
    glm::vec3 towards = {};     //   rise: metres per second of the hot air above. contact x y z  dx dy dz every: which way they fly
    float every = 14;           //   and after how many seconds it fails again, on average
};
struct GlowLine {               // glow fire|contact <material>: this material of the model glows as the first of these does
    SparkKind follows = SparkKind::Fire;
    std::string material;
};
struct ParticleLines {
    std::vector<FlameLine> flames;
    std::vector<SparkLine> sparks;
    std::vector<GlowLine> glows;
    glm::vec2 wind = {};        // wind x z: metres per second in the hardest gust (wind.h), for rain and steam as well
    std::vector<float> waters;  // water y: here level water stands, in which all of it is mirrored
    bool empty() const { return flames.empty() && sparks.empty() && glows.empty(); }
};
// # starts a comment. On false `line` is the one that is wrong, and `out` stays as it was.
bool parse_particles(std::string_view text, ParticleLines& out, uint32_t& line);
// Those of a model. Nothing if there is no such file, or (with a warning) if it is damaged.
ParticleLines particles_of_model(const std::filesystem::path& model);
// book-end: particles-file

struct ParticleSettings {
    bool flames = true, sparks = true, wind = false;
    float glow = -1;            // of everything that flickers; below 0: as it does by itself
    float exposure = 1;         // what the picture will be multiplied by before it is shown
    uint32_t mistake = 0;       // see particles.slang, sparks.slang, flames.slang
};

// ---- How brightly it glows ----------------------------------------------------

// Around 1. The same second always has the same light.
float fire_level(double clock);
// The turns of a loose contact: when it fails, in seconds since its turn began, and when once more.
struct ContactTurn {
    uint64_t number = 0;
    double begins = 0;          // of the turn, on the clock
    double fails = 0, again = 0, ends = 0;      // since then: dark from `fails` on, weak in between, and whole again
};
ContactTurn contact_turn(double clock, double every);
float contact_level(double clock, double every);   // 0 to 1
// What a material that follows such a source must be multiplied by.
float glow_level(const ParticleLines& lines, SparkKind follows, double clock);

// book-begin: flicker
// A material of the model whose light goes up and down. The lamps made of it stay in the list of all lamps
// as they are, as likely to be chosen as at their usual brightness; whoever chooses one asks the material how
// much light comes from it now. So the light is right in every moment, and nothing else has to know.
struct Flicker {
    uint32_t material = 0;
    SparkKind follows = SparkKind::Fire;
    glm::vec3 emissive = {};    // as the file has it
    float level = 1, before = 1;    // what the GPU has now, and what it had a frame ago
};
// Before the list of lamps is made. A name that no material has is a warning.
std::vector<Flicker> flickers_of(const ParticleLines& lines, ModelData& data);
// Before anything reads the materials. on: false: as in the file. True if something has changed.
bool flicker_record(std::span<Flicker> flickers, const ParticleLines& lines, double clock, bool on, const ParticleSettings& settings, VkCommandBuffer cmd,
                    const GpuBuffer& materials);
// For the fog (FogSettings::switched): where a loose contact has just switched its lamp.
glm::vec4 switched_lamp(std::span<const Flicker> flickers, const ParticleLines& lines);
// book-end: flicker

// ---- For the GPU --------------------------------------------------------------

// Must match the structs of the same names in shaders/flames.slang and sparks.slang.
struct FlameBed {
    glm::vec4 middle, shape;
};
struct SparkSource {
    glm::vec4 from, towards;
    glm::uvec4 slots;
    glm::uvec2 turn;
    glm::vec2 wind;
};
struct SparkState {
    glm::vec3 place;
    uint32_t turn;
    glm::vec3 speed;
    uint32_t age;
};
// Must match ParticlesFrame in shaders/particles.slang.
struct ParticlesFrame {
    glm::mat4 to_screen = glm::mat4(1);
    ViewRays view, drawn;
    glm::vec4 clock = {}, film = {};
    glm::uvec4 options = {}, more = {};
    glm::vec4 waters = {};
    FlameBed fires[kMostFires] = {};
    SparkSource sources[kMostSparkSources] = {};
    glm::vec4 rectangles[kMostFlameRectangles] = {};
    glm::uvec4 shown[kMostFlameRectangles] = {};
    VkDeviceAddress vertices = 0, indices = 0, instances = 0, materials = 0;
    VkDeviceAddress sparks = 0;
};

// ---- The light of flames --------------------------------------------------------

// The part of the ring in which it burns, from 0 (not at all) to 1, as flame_burns in shaders/flames.slang.
double flame_burns(const FlameLine& flame, uint32_t number, glm::dvec3 place, double seconds);
// book-begin: flame-lamps
// What the flames light, they light as lamps: a band of triangles that stands where they burn, in the list
// of all lamps but in no structure for rays (kLightUnseen). Each piece of it is as bright as the flames there.
// clock: below 0: as bright as they are on average.
std::vector<LightTriangle> flame_lamps(const ParticleLines& lines, double clock);
// Brings the first `count` lamps of the list up to date. on: false: they are dark.
void flame_lamps_record(const ParticleLines& lines, double clock, bool on, const ParticleSettings& settings, VkCommandBuffer cmd, const GpuBuffer& lamps,
                        uint32_t count);
// book-end: flame-lamps

// All but the addresses. distance: how far away mirrored things are; without an image nothing is seen in water.
ParticlesFrame particles_frame(const ParticleLines& lines, const ParticleSettings& settings, const ViewRays& output, const glm::mat4& view_proj,
                               const ViewRays& drawn, double clock, const MirrorDistance& distance);

struct Particles {
    ParticleLines lines;
    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline follow = VK_NULL_HANDLE, sparks = VK_NULL_HANDLE, flames = VK_NULL_HANDLE;
    GpuBuffer frames[kFramesInFlight];      // ParticlesFrame, uniform buffers
    GpuBuffer states;                       // SparkState of each spark
    uint32_t rectangles = 0, copies = 0;    // of this frame: fires to draw, and how often each spark: itself, and in each water
    uint32_t count = 0;                     // sparks
    bool traced = false;                    // particles_trace has written this frame's data for particles_draw
};
// Without lines it makes nothing. picture: the format of what it is drawn into.
bool particles_create(Gpu& gpu, VkDescriptorSetLayout textures, VkFormat picture, ParticleLines lines, Particles& out);
void particles_destroy(Gpu& gpu, Particles& particles);
// In two parts, as the fog. particles_trace follows the sparks, with rays, beside others (see fog_trace).
// output, view_proj: of the finished picture, without jitter. distance: as particles_draw will get it.
void particles_trace(Gpu& gpu, Particles& particles, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const PathScene& scene, const GBuffer& gbuffer,
                     const ViewRays& output, const glm::mat4& view_proj, const ViewRays& drawn, double clock, const MirrorDistance& distance, const ParticleSettings& settings);
// Adds them to `picture`, which is in SHADER_READ_ONLY_OPTIMAL and read by `readers`, before and after.
void particles_draw(Particles& particles, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& picture,
                    const MirrorDistance& distance, const PathScene& scene, VkPipelineStageFlags2 readers);
