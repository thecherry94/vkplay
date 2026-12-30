// Light and smoke that a game starts at any time: shots, beams, flashes, engines, sparks, shields, and the stars behind all that. Drawn over the finished picture, where no
// denoiser and no memory of earlier frames can smear them, and hidden by whatever stands before them.
//
// The card remembers nothing. Where an effect is and how bright follows from how it began and from the clock, and is worked out anew in every frame. So nothing can be left over, and when
// the middle of the world moves (Stage::shift) that is one addition.
//
//     effect_add(effects, {.look = Look::Flash, .place = p, .light = {40, 20, 8}, .size = 12, .grows = 30, .life = 0.6f});       // lives by itself
//     effect_show(effects, {.look = Look::Beam, .place = a, .other = b, .light = {0, 8, 20}, .size = 0.3f});                    // for this frame only
//
// They light nothing: what is to do that gets a lamp as well (free_lamps.h).
#pragma once

#include "base/buffer.h"
#include "base/gbuffer.h"
#include "base/gpu.h"
#include "base/gpu_timers.h"

#include <array>
#include <span>
#include <optional>
#include <vector>

enum class Look : uint8_t {
    Dot,        // a soft round light
    Streak,     // a line of light from `place`, its bright head, back to `other`
    Beam,       // the same, as bright from end to end
    Flash,      // a hot middle and a wide halo
    Smoke,      // hides what is behind it; `light` is its own colour in the light that there is
    Disc,       // evenly bright with a sharp edge
    Flame,      // of an engine, from its nozzle at `place` to `other`: a white core with bright knots, thinner and fainter towards its end
    Fire,       // a ball of burning gas that turns into smoke, looked through step by step. `other`: x its age as a share of its life, y which one of many, z how hot it begins; light: of the hottest gas
    Glare,      // what a lens makes of something very bright at `place`: a soft halo, six fine rays and a long line across. Nothing cuts it in two: it fades as a whole when the bright thing, `other.x` metres in radius,
                // goes behind something. size: as a share of the picture's height, however far away it is
    Ghost,      // the same light once more, thrown back between the glasses of the lens: a pale disc on the line through the middle of the picture. other.y: where on it, 1 is the bright thing, -1 opposite to it
    Rift,       // where something enormous comes out of nowhere: a storm of dark gas that turns about an axis, lit from its middle, with lightning in it, looked through step by step. other: the axis, of length 1 + its age
                // in seconds; light: of the middle; hides: whole hundredths how dense it is, and as the rest, 0 to 0.99, how wide its middle has opened (rift_hides)
};
struct EffectNow {
    Look look = Look::Dot;
    glm::vec3 place = {}, other = {};
    glm::vec3 light = glm::vec3(1);     // in the units of the picture before exposure
    float size = 1;                     // metres: its radius
    float hides = 0;                    // Smoke: how much of what is behind it
};
struct EffectBirth {
    Look look = Look::Dot;
    glm::vec3 place = {}, speed = {};   // m/s
    glm::vec3 light = glm::vec3(1);
    float size = 1, grows = 0;          // metres, and metres a second at first; it slows down
    float life = 1;                     // seconds
    float hides = 0;
    float tail = 0;                     // Streak: so many seconds of its way. Fire: how hot it begins, 1 as a rule
    glm::vec3 along = {};               // Streak: the part of its speed that whatever it came from had as well. Its tail shows only the rest, as somebody sees it who flies along
};
constexpr float rift_hides(float dense, float open) { return static_cast<float>(static_cast<int>(dense * 100 + 0.5f)) + (open < 0 ? 0.0f : open > 0.99f ? 0.99f : open); }
constexpr uint32_t kMostEffects = 4096;         // of each of the two kinds

// A piece of a shield where something hits it: a net of corners that lies on whatever surface the game says, so it bends along with a ship. Nothing of it is seen beyond `radius`.
constexpr uint32_t kPatchSide = 13;             // corners along each side; those at its edge lie `radius` away from the middle
struct EffectPatch {
    struct Corner {
        glm::vec3 place = {}, normal = {};
        glm::vec2 cell = {};                    // metres on the surface, by which its cells are counted: when these stay with the ship, so do the cells
    };
    std::array<Corner, kPatchSide * kPatchSide> corners;
    glm::vec3 light = glm::vec3(1);
    float radius = 1;                           // metres
    float strong = 1;                           // of the shield, 0 to 1: the weaker, the more of its cells are dark
    float curtain = 0;                          // above 0: no spot but a curtain that covers all of the net, and its clock in seconds; `radius` is how wide its cells are
    float ring = 0;                             // 0 to 1: how far a ring has run from the middle to the edge; 1: there is none
};
constexpr uint32_t kMostPatches = 32;

struct StarField {
    float strength = 0;                 // 0: none
    glm::vec3 to_planet = {0, -1, 0};   // hides those behind it
    float planet_degrees = 0;
    glm::vec3 ring = {};                // axis of a ring around it, which hides them as well; 0: none
    std::array<glm::vec4, 8> others = {};       // other bodies that hide them: a direction, w: the sine of half its width; 0: none
};

struct Effects {
    struct Living {
        EffectBirth birth;
        double born = 0;
    };
    std::vector<Living> living;
    std::vector<EffectNow> now;         // of this frame
    std::vector<EffectPatch> patches;   // likewise
    double clock = 0;
    StarField stars;
    glm::vec3 to_sun = {0, 1, 0};       // of length 1; it lights the smoke of a fire,
    glm::vec3 sun = glm::vec3(1);       //   this strongly

    VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline draw = VK_NULL_HANDLE, draw_stars = VK_NULL_HANDLE, draw_patches = VK_NULL_HANDLE;
    GpuBuffer frames[kFramesInFlight], list[kFramesInFlight], net[kFramesInFlight];
};

// ---- What a game says -----------------------------------------------------------
void effect_add(Effects& effects, const EffectBirth& birth);        // when it is full, whoever ends soonest makes room
void effect_show(Effects& effects, const EffectNow& effect);
void effect_show(Effects& effects, const EffectPatch& patch);
void effects_shift(Effects& effects, glm::vec3 by);
void effects_forget(Effects& effects);                              // all of them, at once

// ---- Pure arithmetic ------------------------------------------------------------
// How it looks at this age, from 0 to its life.
EffectNow effect_at(const EffectBirth& birth, float age);
// What of a line lies before the eye, which is at 0. A line that passes beside it is seen up to the edge of the picture; one that would go through the head ends two and a half metres before it.
struct LineSeen {
    glm::vec3 from, to;
};
LineSeen line_before_eye(glm::vec3 from, glm::vec3 to, glm::vec3 ahead);
// Close to the eye a line is never seen wider than kThickest: its radius over its distance (THICKEST in effects.slang). Up to a place it grows with the distance, from there on it is `wide`; that place, or
// nothing if all of the line lies on one side of it. Drawn in one piece, it would be thinner than a pixel for most of its way.
constexpr float kThickest = 0.006f;
std::optional<glm::vec3> line_knee(const LineSeen& line, float wide, glm::vec3 ahead);
// Everything that is to be drawn, the farthest first, since smoke hides what is behind it. Those behind the eye are left out.
std::vector<EffectNow> effects_in_sight(const Effects& effects, glm::vec3 eye, glm::vec3 ahead);

// ---- On the card ----------------------------------------------------------------
bool effects_create(Gpu& gpu, VkFormat picture, Effects& out);
void effects_destroy(Gpu& gpu, Effects& effects);
// Adds them to `picture`, which is in SHADER_READ_ONLY_OPTIMAL and read by `readers`, before and after. output: its view, without jitter; drawn: that of the G-buffer. to_screen: from a place, seen from the camera, onto it. dt: seconds until the next frame.
void effects_draw(Gpu& gpu, Effects& effects, VkCommandBuffer cmd, uint32_t slot, GpuTimers* timers, const GBuffer& gbuffer, const GpuImage& picture, const ViewRays& output, const ViewRays& drawn,
                  const glm::mat4& to_screen, float dt, VkPipelineStageFlags2 readers);
