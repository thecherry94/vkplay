// A small stand-in for a game: a text file says what comes and goes while the scene runs (--things <file>), so that tests, films and measurements can use base/comings.h.
//
//     run rests 40 crate barrel             room for so many things that rest (or sways, moves), of these meshes: names of objects in the scene, with _ for a blank
//     at 0.5 a comes crate 1 0 -3 90        after half a second `a` appears: x y z, and turned by so many degrees; then perhaps its size, and how far it sways
//     at 2 a moves 1 0 -4 90                only for what moves: from there it goes on at the pace of its next line
//     at 3 a goes
//     room 200000 100000                    for meshes that arrive: so many vertices and triangles; then perhaps materials and textures (64 and 64), and
//                                           from how many triangles on a mesh is cut into pieces, each of which takes a place
//     run rests 10 *4                       and places for things of them, with at most four parts
//     at 1 car arrives car.gltf             a file beside the script is read. Whatever comes before it is ready comes as soon as it is
//     at 9 car leaves                       as soon as nothing of it stands there any more, and nothing waits for it
//     at 4 many comes crate 0 0 0 0 1 0 25  25 of them, a metre apart in rows: many.0 to many.24
#pragma once

#include "base/comings.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct ThingsScript {
    struct Event {
        enum class What { Comes, Moves, Goes, Arrives, Leaves } what = What::Comes;
        double at = 0;
        std::string who, mesh;              // Arrives: mesh is its file
        glm::vec3 place = {};
        float yaw = 0, size = 1, sways = 1;
        uint32_t count = 1;
    };
    struct Run {
        Kind kind = Kind::Rests;
        uint32_t count = 0;
        std::vector<std::string> meshes;
        uint32_t parts = 0;                 // not 0: for meshes that arrive
    };
    std::optional<MeshRoom> room;
    std::vector<Run> runs;
    std::vector<Event> events;              // in the order of time
};
// Why it cannot be used, with the line; empty: fine.
std::string things_read(std::string_view text, ThingsScript& out);
// The runs with numbers of meshes in place of names. Empty and the reason in the log, if the scene has no such object.
bool things_wishes(const ThingsScript& script, const ModelData& data, std::vector<ComingWish>& out, std::map<std::string, uint32_t>& meshes);

class ThingsPlayer {
public:
    // folder: where the files of meshes are that arrive.
    void start(ThingsScript script, std::map<std::string, uint32_t> meshes, std::filesystem::path folder = {});
    // Everything that is due by now, counted in seconds of the scene.
    void step(Comings& comings, Meshes& arriving, double seconds);
    const std::map<std::string, uint32_t>& meshes() const { return meshes_; }       // by the names of the objects that have them

private:
    struct Thing {
        uint32_t run = 0;
        Handle handle;
        glm::mat4 from = glm::mat4(1), to = glm::mat4(1);
        double leaves = 0, arrives = 0;     // on its way between these moments
    };
    bool come(Comings& comings, const Meshes& arriving, const ThingsScript::Event& e);      // false: its mesh is still on its way

    ThingsScript script_;
    std::map<std::string, uint32_t> meshes_;
    std::filesystem::path folder_;
    std::map<std::string, Handle> arriving_;
    std::vector<ThingsScript::Event> waiting_;      // for a mesh
    std::vector<std::string> leaving_;
    std::map<std::string, Thing> things_;
    size_t next_ = 0;
};
