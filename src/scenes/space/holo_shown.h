// The holograms of the scene (holo.h).
//
// Ships are drawn in the very frame in which a display asks for them, out of their own meshes, which lie on the card already: a small picture for each of two, his own and the target. Nobody asks: nothing is
// done. What is asked for while the displays are being put together is drawn by `draw`, which comes before the displays are.
// Everything else has been drawn beforehand, and is read once (holo_squares.h).
#pragma once

#include "base/gpu_timers.h"
#include "base/image.h"
#include "scenes/model/stage.h"
#include "scenes/space/holo.h"
#include "scenes/space/holo_squares.h"

#include <array>
#include <filesystem>
#include <functional>
#include <future>
#include <map>
#include <optional>
#include <string>
#include <vector>

struct Hulls;
struct HullShape;

// What belongs to a ship in there: its hull, its glass, and what moves on it, everything closed. No weapons: those lie behind their doors. at: in the ship's own frame. Nothing: a kind that has no mesh.
struct HoloPart {
    std::string mesh;
    glm::mat4 at = glm::mat4(1);
};
std::vector<HoloPart> holo_parts(ShipKind kind);
// Metres from the middle of a hull, whose box goes from `low` to `high`, to its farthest point. shape: as it was measured; nullptr: then half the diagonal.
float holo_reach(const HullShape* shape, const glm::vec3& low, const glm::vec3& high);
constexpr float kHoloFit = 0.985f;          // of its square is filled by the ball around a ship: with a little air, or the line around it would be cut off

// Deliberate mistakes (--set break=N); 1026 is in hologram_lines.slang.
constexpr uint32_t kBreakHoloStands = 1027, kBreakHoloAlways = 1028;        // a ship never turns; both are drawn whether somebody asks or not

class Holograms final : public HoloSource {
public:
    void reads(const std::filesystem::path& assets);        // begins to read the pictures, on a thread of its own; `resize` takes them
    // After the stage has been made. arrived: a mesh that is not in the scene's own file but has come from another one, by its name; nothing if it is not there.
    bool create(Gpu& gpu, const Stage& stage, const Hulls& hulls, std::function<Handle(std::string_view)> arrived);
    void resize(Gpu& gpu, VkExtent2D output);               // the GPU is idle. If there is no room for them on the card, the log says so, and there are none
    void draw(VkCommandBuffer cmd, GpuTimers* timers);      // after the scene, before the displays
    void destroy(Gpu& gpu);

    HoloPicture ship(ShipKind kind, int which, const glm::mat3& turned) override;
    HoloPicture picture(HoloThing thing, std::string_view name) override;
    uint32_t mistake = 0;

private:
    static constexpr int kBoth = 2;
    static constexpr uint32_t kLevels = 2;
    struct Body {                       // a kind, as far as it does not change
        std::vector<HoloPart> parts;
        glm::vec3 middle = {};
        float reach = 0;                // metres from there to its farthest point; 0: it has no mesh
    };
    const Body& body_of(ShipKind kind);
    Stage::Lies lies(const std::string& mesh) const;
    struct Wanted {
        ShipKind kind;
        glm::mat3 turned;
    };
    std::array<std::optional<Wanted>, kBoth> wanted_;
    std::map<ShipKind, Body> bodies_;
    const Stage* stage_ = nullptr;
    const Hulls* hulls_ = nullptr;
    std::function<Handle(std::string_view)> arrived_;

    uint32_t size_ = 0;                 // of each square, in pixels; twice as many are drawn each way
    GpuImage facing_, near_, marks_, lines_;        // both squares side by side; the first three with twice as many pixels each way
    VkImageView level_[kLevels] = {}, seen_ = VK_NULL_HANDLE;       // to write each level of `lines_`; and to look at it, as white with the lines in alpha
    ImTextureID id_ = {};
    VkDescriptorSetLayout set_layout_ = VK_NULL_HANDLE;
    VkPipelineLayout draw_layout_ = VK_NULL_HANDLE, lines_layout_ = VK_NULL_HANDLE;
    VkPipeline draw_ = VK_NULL_HANDLE, find_ = VK_NULL_HANDLE, widen_ = VK_NULL_HANDLE, half_ = VK_NULL_HANDLE;
    VkSampler sampler_ = VK_NULL_HANDLE;
    void forget_images(Gpu& gpu);

    struct Beforehand {                 // holo.png and holo.txt, in ordinary memory
        HoloSquares squares;
        uint32_t width = 0, height = 0;
        std::vector<std::vector<uint8_t>> levels;       // the largest first
    };
    static Beforehand read(const std::filesystem::path& folder);
    void take(Gpu& gpu);
    std::future<Beforehand> reading_;
    HoloSquares squares_;
    glm::vec2 one_ = {};                // of them, as a share of the picture
    GpuImage sheet_;
    VkImageView sheet_seen_ = VK_NULL_HANDLE;
    ImTextureID sheet_id_ = {};
};

// For looking at them (--set holo=N): 1 his own ship and the target, large in the middle of the picture, as large as they are drawn, and small below; they turn. 2: a kind that has no mesh here. 3: as 1, but they stand still.
void holo_show(HoloSource& holo, int what, ShipKind own, ShipKind target, double seconds, ImDrawList& list, glm::vec2 size);
// 4: everything that holo_wanted names, side by side; red: there is no picture of it.
void holo_show_all(HoloSource& holo, const std::vector<std::pair<HoloThing, std::string>>& names, ImDrawList& list, glm::vec2 size);
