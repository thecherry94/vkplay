// Puts what grows around whoever looks: reads the map beside a model, reserves places for it when the scene is loaded, and hands in what comes and what goes while the camera moves.
// Which squares those are growth.h works out; how they get into the scene is a matter of comings.h.
#pragma once

#include "base/comings.h"
#include "base/growth.h"

#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

// The map of a model file: <its name>.growth beside it. Without one, or if it is damaged (the log says so), nothing changes.
void growth_read(const std::filesystem::path& model, ModelData& data);
// For a model that becomes part of a larger one: where it stands there, and what its meshes are called. Empty, or why it cannot be.
std::string growth_move(GrowthMap& map, const glm::mat4& place, std::span<const uint32_t> mesh_now);

// What has to be reserved: places for whatever sways, and then for what does not. Empty without a map.
std::vector<ComingWish> growth_wishes(const ModelData& data);

class Growing {
public:
    // first_run: that of the first of growth_wishes.
    void start(const ModelData& data, uint32_t first_run);
    bool any() const { return map_ != nullptr; }
    // Once in a frame, before Comings::record. seconds: since the frame before. cut: the camera has jumped, so everything has to be there at once.
    void step(Comings& comings, glm::vec3 eye, float seconds, bool cut, const GrowthReach& reach, int mistake = 0);

    struct Facts {
        uint32_t there = 0, most = 0, steps = 0;    // things now, at most, and how often they were chosen anew
        float slowest = 0;                          // milliseconds of the processor for one step, but for the first
    };
    const Facts& facts() const { return facts_; }

private:
    std::shared_ptr<const GrowthMap> map_;
    std::vector<GrowthGrid> grids_;
    GrowthGround ground_;
    std::vector<uint8_t> rests_;                    // for each mesh of the model: whether it is one of the second run
    std::vector<GrownSquare> now_, next_;
    std::vector<Handle> handles_, kept_;            // of `now_`
    glm::vec2 stands_ = {}, before_ = {};
    GrowthReach reach_;
    uint32_t run_ = 0;
    bool started_ = false;
    Facts facts_;
};
