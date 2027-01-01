// Meshes that arrive while the scene runs, from files: a thread reads one and makes everything of it that the card wants (arrival.h), the second queue brings it there and builds
// its structure (beside.h), and only then may something of it be put into the scene (Comings::spawn). No frame waits for any of it.
//
// Its triangles go where room was left behind those of the scene, so shaders find them like all others, by numbers. The room is taken when the scene is loaded, once.
//
//     meshes_reserve(data, {.vertices = 200'000, .triangles = 200'000});       // before the model goes to the card
//     Handle car = meshes.load("car.glb");
//     if (meshes.ready(car)) comings.spawn(run, car, world);                   // any run whose places have as many parts, or more
#pragma once

#include "base/arrival.h"
#include "base/beside.h"
#include "base/comings_plan.h"
#include "base/fast_paths.h"
#include "base/room.h"
#include "base/texture_table.h"

#include <algorithm>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

// How much may be there at the same time, of all meshes that arrive together.
struct MeshRoom {
    uint32_t vertices = 0, triangles = 0, materials = 64, textures = 64;
    uint64_t structures = 0;                // bytes; 0: 100 for each triangle, which is ample once they are compacted
    uint32_t largest = kMostTrianglesInOne; // a mesh with more triangles is cut into pieces
    // Into so many equal rooms all of it is divided, and `load` says into which something goes. For large things of which a known number is there at a time: in one room gaps would decide. After
    // places of 350,000 and 390,000 triangles 60,000 are left in a corner of 800,000, and the next one of 400,000 does not fit, although its room is free.
    uint32_t berths = 1;
};
constexpr uint32_t kMostMeshesThatArrive = 1024;
// Says why not; empty: done. Whoever puts the model on the card leaves the room free.
std::string meshes_reserve(ModelData& data, const MeshRoom& room);
// Whether the scene keeps its table of triangles (compact_answer) with room for so many more in it. q: as asked for the scene alone. Says why not; whoever hears that reserves nothing,
// since without the table all rays of the scene take longer. Where there is none anyway, any room will do.
std::string meshes_room_problem(const TableQuestion& q, uint32_t triangles);

// One that is on the card. A large one lies there in pieces (kMostTrianglesInOne), each with a structure of its own, since a single one would take too long to build.
struct ArrivedPiece {
    Arrival arrival;                        // its numbers are those of the tables; vertices, triangles and pictures are gone from here
    VkAccelerationStructureInstanceKHR entry = {};
};
struct ArrivedMesh {
    std::vector<ArrivedPiece> pieces;
    uint32_t parts() const                  // that a place needs for any of them
    {
        size_t most = 0;
        for (const ArrivedPiece& p : pieces) most = std::max(most, p.arrival.rows.size());
        return static_cast<uint32_t>(most);
    }
};

// Where the triangles of a mesh lie in the tables, for whoever draws it once more, beside the picture.
struct MeshShape {
    struct Part { uint32_t first_index = 0, index_count = 0, first_vertex = 0; bool both_sides = false; };      // both_sides: seen from behind as well
    std::vector<Part> parts;                // none: there is no such mesh
    glm::vec3 min = glm::vec3(1e9f), max = glm::vec3(-1e9f);        // in its own frame
};
MeshShape shape_of(const ArrivedMesh& mesh);

class Meshes {
public:
    struct Targets {
        const Model& model;
        const FastTriangles& triangles;     // without the table nothing is written there
        TextureTable& table;
        bool bc = true;                     // PictureSettings::compress
        std::filesystem::path cache;
        KnownTextures known = {};           // the scene's own, as far as they stay as they are: whoever arrives with one of these pictures wears that
    };
    Meshes();
    ~Meshes();
    bool create(Gpu& gpu, const MeshRoom& room, const Targets& to);
    void destroy(Gpu& gpu);                 // the card must have finished
    bool any() const { return parts_ != nullptr; }

    // object: only that one of the file, by its name; empty: all of it. A mesh for whose berth something else is just leaving waits for that.
    Handle load(const std::filesystem::path& file, std::string_view object = {}, uint32_t berth = 0);
    bool ready(Handle mesh) const;
    // Why it will never be ready; empty: it still may.
    std::string refused(Handle mesh) const;
    const ArrivedMesh* find(Handle mesh) const;     // only of one that is ready
    // Its room is free again some frames later. Nothing of it may stand in the scene: Comings::forget asks for that.
    bool unload(Handle mesh);

    // Once in a frame, before Comings::record and before anything is drawn. True: a mesh has become ready.
    bool frame(Gpu& gpu, VkCommandBuffer cmd, uint32_t slot, uint64_t frame);
    // For tests, whose pictures must not depend on a disk: until everything that was asked for has been read. The card's part still takes some frames.
    void wait_for_threads();
    // Everything that was asked for is there when this returns, or refused: for whoever has to wait anyway, between two frames only. What waits for room that something else is leaving goes on
    // waiting. False: the card is lost.
    bool finish(Gpu& gpu);

    struct Facts {
        uint32_t arrived = 0, refused = 0, gone = 0;
        double longest_ms = 0;              // the longest that a frame has worked for this
    };
    const Facts& facts() const;

private:
    struct Parts;                           // threads and what they share
    std::unique_ptr<Parts> parts_;
};
