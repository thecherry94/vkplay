// Puts what grows around whoever looks: reads the map beside a model, reserves places for it when the scene is loaded, and hands in what comes and what goes while the camera moves.
// Which squares those are growth.h works out; how they get into the scene is a matter of comings.h.
#pragma once

#include "base/comings.h"
#include "base/growth.h"

#include <atomic>
#include <filesystem>
#include <future>
#include <memory>
#include <span>
#include <string>
#include <vector>

// The map of a model file: <its name>.growth beside it. Without one, or if it is damaged (the log says so), nothing changes.
void growth_read(const std::filesystem::path& model, ModelData& data);
// For a model that becomes part of a larger one: where it stands there, and what its meshes are called. Empty, or why it cannot be.
std::string growth_move(GrowthMap& map, const glm::mat4& place, std::span<const uint32_t> mesh_now);

// What has to be reserved. Empty without a map.
std::vector<ComingWish> growth_wishes(const ModelData& data);

// Deliberate mistakes (--set break=N): what goes is forgotten, but stays; whoever stays is taken for somebody else.
// 917: choosing goes on until five frames have asked for it in vain; 918: it takes half a second from the moment a frame asks, and a window waits for it all the same.
constexpr int kBreakGrowsOn = 915, kBreakGrowsMixed = 916, kBreakChoosesSlowly = 917, kBreakWindowWaits = 918;

class Growing {
public:
    // comings: in which growth_wishes have been reserved. somebody_waits: squares that are late are better than a frame that is. Without anybody each film has to be the same.
    void start(const ModelData& data, const Comings& comings, bool somebody_waits);
    bool any() const { return map_ != nullptr; }
    // Once in a frame, before Comings::record. seconds: since the frame before. cut: the camera has jumped, so everything has to be there at once.
    void step(Comings& comings, glm::vec3 eye, float seconds, bool cut, const GrowthReach& wanted, int mistake = 0);

    struct Facts {
        uint32_t there = 0, most = 0, steps = 0;    // things now, at most, and how often they were chosen anew
        uint32_t late = 0;                          // frames in a window that went on with the old ones, since the new ones were not chosen yet
        glm::vec2 around = {};                      // for which place, and a sum over all of them: the same place, the same sum
        uint64_t sum = 0;
        // Milliseconds at most, but for the first time: what choosing took beside the frames, how long a frame has waited because it was not done yet, and what handing in took of a frame.
        float chosen_in = 0, waited = 0, handed_in = 0;
    };
    const Facts& facts() const { return facts_; }

private:
    // What stands around a place, and what has to be done for that.
    struct Chosen {
        std::vector<GrownSquare> squares;
        glm::vec2 around = {};
        GrowthChange change;
        std::vector<glm::mat4> places;              // of those that come
        float took = 0;                             // milliseconds
    };
    Chosen choose(glm::vec2 at, int mistake) const;
    void hand_in(Comings& comings, Chosen chosen, bool at_once, int mistake);

    std::shared_ptr<const GrowthMap> map_;
    std::vector<GrowthGrid> grids_;
    GrowthGround ground_;
    std::vector<uint32_t> runs_;                    // for each mesh of the model: the run in which it comes and goes
    std::vector<GrownSquare> now_;                  // only changed while nobody is choosing
    std::vector<Handle> handles_;                   // of each of them
    glm::vec2 stands_ = {}, before_ = {};
    GrowthReach reach_;
    float waited_ = 0;                              // seconds since somebody began to choose
    bool in_a_hurry_ = false;
    Facts facts_;
    std::atomic<uint32_t> asked_ = 0;               // how often a frame wanted what was perhaps not chosen yet, for the threads of mistakes 917 and 918
    uint32_t asked_before_ = 0;                     // what it was when that thread was sent off
    std::future<Chosen> chosen_;                    // the last member: it reads the others until it is done
};
