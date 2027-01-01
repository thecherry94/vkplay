// Things that come and go while the scene runs: a game's, grass around whoever walks, pieces of a world. Reserve places when the scene is loaded, then put things there and take
// them away whenever you like. The rules of the places and of collecting stand in comings_plan.h.
//
//     comings_reserve(data, {{Kind::Rests, 200, {crate, barrel}}});        // before the model goes to the card
//     Handle h = comings.spawn(0, crate, world);                           // seen a tenth of a second later at most
//     comings.remove(h);
//
// Not yet: panes, clear bodies and lamps among them, and the rain does not notice a new roof.
#pragma once

#include "base/accel.h"
#include "base/ages.h"
#include "base/comings_plan.h"
#include "base/fast_paths.h"
#include "base/meshes.h"
#include "base/model.h"
#include "base/moving.h"
#include "base/skinning.h"
#include "base/sway.h"

#include <span>
#include <string>

enum class Kind : uint8_t { Rests, Sways, Moves };

constexpr uint32_t kMostPlaces = 1u << 23;      // rows of all objects together: a hit names them with 24 bits

// So many places for things of these meshes (numbers in ModelData::meshes). All meshes of a run must have the same number of parts. Meshes that arrive (meshes.h) may stand in any
// run if they have as many parts or fewer; for a run that is only for them, `meshes` is empty and `parts` says how many.
struct ComingWish {
    Kind kind = Kind::Rests;
    uint32_t count = 0;
    std::vector<uint32_t> meshes;
    uint32_t parts = 0;
};
constexpr uint32_t kMostParts = 64;
// Adds the places to the model, as objects of these meshes that are not there. Says why not; empty: done. Whoever uses the model after that treats NodeData::reserved as nothing.
std::string comings_reserve(ModelData& data, std::span<const ComingWish> wishes);

struct ComingRun {
    Kind kind = Kind::Rests;
    uint32_t count = 0, parts = 0;          // places; rows that each of them has in the table of objects
    uint32_t first_place = 0;               // counted over all runs
    uint32_t first_entry = 0;               // in the lists of the top level
    uint32_t first_row = 0;                 // in the table of objects
    std::vector<uint32_t> meshes;           // what may come. Place i holds number i % size of them when the scene is loaded: the pattern of its rows
    ComingPlaces places{};
};

// What it writes into. Everything that has a row for each object.
struct ComingTargets {
    Model& model;
    SceneAccel& accel;
    MovingScene& moving;
    Skinning& skinning;
    Sway& sway;
    const FastTriangles& triangles;
    const Ages& ages;
};

// A deliberate mistake (--set break=855): only the top level of one frame slot hears of a change.
constexpr uint32_t kBreakOneList = 855;
// And two of Comings::shift: what moves seems to have come all that way in one frame; what rests stays behind.
constexpr uint32_t kBreakShiftMoves = 1010, kBreakRestStays = 1012;

class Comings {
public:
    // After everything else about the model is on the card. first: CompactTriangles::first; things: AgesFound::things; either may be empty.
    bool create(Gpu& gpu, const ModelData& data, const ComingTargets& to, std::span<const uint32_t> first, std::span<const AgedThing> things);
    void destroy(Gpu& gpu);
    bool any() const { return !runs_.empty(); }
    std::span<const ComingRun> runs() const { return runs_; }
    // Of a mesh that some run names, whether anything of it stands there or not.
    MeshShape shape_of(uint32_t mesh) const;

    // Something appears. run: the number of its wish in comings_reserve, from 0 on; mesh: a number of ModelData::meshes that the run names. sways: only for those that do, 1 is like grass. now: in this frame, whatever it costs.
    // Nothing comes back if no place is free, or the place in the world is impossible; the log says so once.
    Handle spawn(uint32_t run, uint32_t mesh, const glm::mat4& world, float sways = 1, bool now = false);
    // The same with a mesh that has arrived. Nothing comes back if it is not ready, or has more parts than the run has room for. A large one takes a place for each of its pieces;
    // the handle is for all of them.
    Handle spawn(uint32_t run, const Meshes& meshes, Handle mesh, const glm::mat4& world, float sways = 1, bool now = false);
    // Nothing of this mesh will come any more. False: something of it still stands in the tables; ask again in a later frame. Afterwards Meshes::unload may be called.
    bool forget(Handle mesh);
    bool remove(uint32_t run, Handle handle, bool now = false);     // false: it is not there any more
    bool move(uint32_t run, Handle handle, const glm::mat4& world); // only Kind::Moves; seen in this frame

    // Everything that is there, that waits to come, or that has been told to move, stands `by` further on from the next `record` on. That is no movement: what is remembered of the frame before
    // goes along (moving), so nobody sees it. For a middle of the world that travels with whoever flies. Whatever is handed in afterwards counts from the new middle.
    void shift(glm::vec3 by, MovingScene& moving, uint32_t mistake = 0);

    // Once in a frame, before anything moves or sways in it. seconds: a clock that never goes back. True: something is another thing now, so whoever adds up frames begins again.
    bool record(Gpu& gpu, VkCommandBuffer cmd, uint32_t slot, uint64_t frame, double seconds, const ComingTargets& to, uint32_t mistake = 0);

    struct Facts {
        uint64_t came = 0, went = 0, changes = 0;       // changes: frames in which the tables were changed
        uint32_t most_at_once = 0;
        uint32_t builds = 0;                            // SceneAccel::built_for_strangers
        uint32_t shifts = 0;
    };
    const Facts& facts() const { return facts_; }

private:
    ComingRun* run_of(uint32_t place);
    void put(const ComingRun& run, uint32_t place, const ComingChange& change, const ComingTargets& to);
    void refuse(const std::string& why);

    // What the rows of a mesh look like in its run, for each part.
    struct Pattern {
        std::vector<GpuInstance> rows;
        std::vector<uint32_t> first;                    // of its triangles
        std::vector<AgedThing> things;
        std::vector<ModelDraw> draws;
        std::vector<uint32_t> ways;                     // Skinning::starts
        std::vector<glm::vec3> min, max;
        std::vector<float> rises;                       // rise_of: a round thing shows its corners from a certain size on
        VkAccelerationStructureInstanceKHR entry = {};
        SwayPlace sway;
    };
    std::vector<ComingRun> runs_;
    std::vector<std::vector<Pattern>> patterns_;        // of each run, for each of its meshes
    const Pattern& pattern_of(const ComingRun& run, const ComingChange& change) const;
    Pattern pattern_from(const ArrivedPiece& piece, uint32_t run, float sways) const;
    bool valid(const ComingRun& run, const glm::mat4& world, float sways);
    // Of meshes that have arrived: ComingChange::mesh is kArrived, the number of the piece, and that of the mesh.
    static constexpr uint32_t kArrived = 1u << 31, kPieceShift = 16, kNumber = (1u << kPieceShift) - 1;
    static_assert(kMostMeshesThatArrive <= kNumber && kMostPieces << kPieceShift < kArrived);
    struct Arrived {
        Handle mesh;
        std::vector<std::vector<Pattern>> patterns;     // of each run, as far as something of it has stood there, for each piece
        uint32_t stand = 0;                             // so many places are of it, or will be
    };
    std::map<uint32_t, Arrived> arrived_;               // by number
    std::map<uint32_t, uint32_t> wears_;                // which of them a place is of
    std::map<uint32_t, std::vector<Handle>> companions_;    // of the place of a first piece: where the others are
    std::vector<ComingChange> stands_;                  // of each place: who is there; if nobody is, still where and what the last one was
    bool shifted_ = false;                              // since the last `record`
    std::vector<uint32_t> draw_of_;                     // which of Model::draws belongs to a row
    ComingChanges changes_;
    std::vector<AccelRow> rows_now_, rows_later_;       // entries for the list of this slot, and those of the frame before for the other one
    std::map<uint32_t, glm::mat4> hands_;               // where something is to be that is moved, by its place
    std::vector<uint32_t> hands_before_, sway_before_;  // of each run: how many of MovingScene::by_hand and of SwayTables::places stand before its own
    Facts facts_;
    uint64_t frame_ = 0;
    bool refused_ = false, dear_ = false;

    // The way of new rows to the card: one buffer for each slot, and what goes where.
    struct Rows {
        VkBuffer to = VK_NULL_HANDLE;
        std::vector<VkBufferCopy> copies;
    };
    void write(Rows& rows, VkDeviceSize offset, const void* from, VkDeviceSize size);
    std::vector<uint8_t> bytes_;
    Rows instances_, triangles_, things_, places_, ways_;
    GpuBuffer staging_[kFramesInFlight];
};
