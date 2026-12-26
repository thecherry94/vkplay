// A small stand-in for a game: a text file says what comes and goes while the scene runs (--things <file>), so that tests, films and measurements can use base/comings.h.
//
//     run rests 40 crate barrel             room for so many things that rest (or sways, moves), of these meshes: names of objects in the scene, with _ for a blank
//     at 0.5 a comes crate 1 0 -3 90        after half a second `a` appears: x y z, and turned by so many degrees; then perhaps its size, and how far it sways
//     at 2 a moves 1 0 -4 90                only for what moves: from there it goes on at the pace of its next line
//     at 3 a goes
//     at 4 many comes crate 0 0 0 0 1 0 25  25 of them, a metre apart in rows: many.0 to many.24
#pragma once

#include "base/comings.h"

#include <map>
#include <string>
#include <string_view>
#include <vector>

struct ThingsScript {
    struct Event {
        enum class What { Comes, Moves, Goes } what = What::Comes;
        double at = 0;
        std::string who, mesh;
        glm::vec3 place = {};
        float yaw = 0, size = 1, sways = 1;
        uint32_t count = 1;
    };
    struct Run {
        Kind kind = Kind::Rests;
        uint32_t count = 0;
        std::vector<std::string> meshes;
    };
    std::vector<Run> runs;
    std::vector<Event> events;              // in the order of time
};
// Why it cannot be used, with the line; empty: fine.
std::string things_read(std::string_view text, ThingsScript& out);
// The runs with numbers of meshes in place of names. Empty and the reason in the log, if the scene has no such object.
bool things_wishes(const ThingsScript& script, const ModelData& data, std::vector<ComingWish>& out, std::map<std::string, uint32_t>& meshes);

class ThingsPlayer {
public:
    void start(ThingsScript script, std::map<std::string, uint32_t> meshes);
    // Everything that is due by now, counted in seconds of the scene.
    void step(Comings& comings, double seconds);

private:
    struct Thing {
        uint32_t run = 0;
        Handle handle;
        glm::mat4 from = glm::mat4(1), to = glm::mat4(1);
        double leaves = 0, arrives = 0;     // on its way between these moments
    };
    ThingsScript script_;
    std::map<std::string, uint32_t> meshes_;
    std::map<std::string, Thing> things_;
    size_t next_ = 0;
};
