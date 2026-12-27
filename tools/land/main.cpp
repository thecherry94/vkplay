// Writes the scene "open land": a meadow in June, a lime tree, a valley and hills. Its plan is in land.h.
//   make_land <dir> [pictures]         <dir>/land.gltf and land.bin; pictures: also those in <dir>/textures
//   make_land fresh <dir>              all of it, but only if it is not there or older than this program
//   make_land world <dir>              likewise, but with places for quarters of a town, and world.txt, which puts them there (world.cpp)
//   make_land lake <dir>               likewise, with a lake in its valley (lake.cpp)
//   make_land map <dir>                map.png, the land from above: squares of 500 m, lines of 20 m
//   make_land tree <kind> <dir>        lime, oak, birch, spruce or bush, as it is seen from four distances, beside each other
//   make_land patch <dir>              a small piece of land for tests (trial.cpp)
//   make_land growing <dir>            a smaller one with a map of what grows on it (growth.cpp)
//   make_land field <kind> <size> <dir> [r g b]     a field of one thing that grows (growing.cpp), on ground of that colour or on earth
//   make_land trial "<form>" <dir>     a trial (trial.cpp): the same plants in one of several forms
#include "land.h"

#include "base/platform.h"

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <string>
#include <thread>

namespace {

namespace fs = std::filesystem;

// What there is beside the land itself.
enum class With { Nothing, Towns, Lake };

// The whole land. Places for towns, or a lake, have been said before: begin_world, begin_lake.
bool make(const fs::path& dir, With with = With::Nothing)
{
    land::materials(false);
    land::grounds();
    land::rocks();
    land::woods();
    land::valley();
    land::meadow();
    land::crops();
    land::track();
    land::lake();
    if (!land::write_growth(dir)) return false;
    land::all_stand();
    const ModelFile& f = land::file();
    std::printf("%zu triangles stored, %zu shown; %d meshes, %d objects\n", f.triangles_stored, f.triangles_shown, f.mesh_count, f.node_count);
    return f.write(dir, "land", "make_land") &&
           (with == With::Towns ? land::write_world(dir) : land::write_poses(dir) && land::write_life(dir)) && land::write_lake(dir);
}

// With its pictures, which are painted meanwhile: neither needs anything of the other.
bool make_all(const fs::path& dir, With with = With::Nothing)
{
    if (with == With::Towns) land::begin_world();       // before anybody asks where its roads are: the painter does as well
    if (with == With::Lake) land::begin_lake();
    bool painted = false;
    std::thread painter([&] {
        try {
            painted = land::write_pictures(dir / "textures", true, with != With::Nothing);
        } catch (const std::exception& e) {     // a folder that cannot be written, or no memory
            std::printf("make_land: %s\n", e.what());
        }
    });
    bool built = false;
    try {
        built = make(dir, with);
    } catch (...) {
        painter.join();
        throw;
    }
    painter.join();
    return painted && built;
}

// Whether there is a land that this very program, or a later one, has written.
bool is_fresh(const fs::path& dir)
{
    std::error_code error;
    const fs::file_time_type made = fs::last_write_time(dir / "land.gltf", error);
    if (error) return false;
    for (const char* name : {"make_land", "make_land.exe"}) {
        const fs::file_time_type built = fs::last_write_time(executable_dir() / name, error);
        if (!error) return made > built;
    }
    return true;
}

// It is too large for Git, so it is made where it is wanted, and again when the program has changed. Beside the old one: whoever stops
// this half way leaves no half land behind.
bool freshen(const fs::path& dir, With with)
{
    if (is_fresh(dir)) return true;
    std::printf("making the land, once, in %s; that takes about half a minute\n", path_text(dir).c_str());
    std::fflush(stdout);
    fs::path half = dir;
    half += ".half";
    fs::remove_all(half);
    fs::create_directories(half / "textures");
    if (!make_all(half, with)) return false;
    fs::remove_all(dir);
    fs::rename(half, dir);
    return true;
}

int run(int argc, char** argv)
{
    const std::string what = argc > 1 ? argv[1] : "";
    if (argc == 3 && what == "map") return land::write_map(argv[2]) ? 0 : 1;
    if (argc == 3 && (what == "fresh" || what == "world" || what == "lake")) return freshen(argv[2], what == "world" ? With::Towns : what == "lake" ? With::Lake : With::Nothing) ? 0 : 1;
    if ((argc == 5 || argc == 8) && what == "field") {
        const fs::path dir = argv[4];
        fs::create_directories(dir);
        land::materials(false);
        const glm::vec3 ground = argc == 8 ? glm::vec3(std::atof(argv[5]), std::atof(argv[6]), std::atof(argv[7])) : glm::vec3(-1);
        const int kind = std::atoi(argv[2]), size = std::atoi(argv[3]);
        if (kind < 0 || kind >= land::kGrowing || size < 0 || size > 3) return 2;
        return land::write_field(kind, size, ground, dir) ? 0 : 1;
    }
    const bool growing = argc == 3 && what == "growing", patch = argc == 3 && (what == "patch" || growing), one_tree = argc == 4 && what == "tree", trial = argc == 4 && (one_tree || what == "trial"), pictures = argc == 3 && std::string(argv[2]) == "pictures";
    if (!trial && !patch && argc != 2 && !pictures) {
        std::printf("usage: make_land <dir> [pictures]\n       make_land fresh <dir>\n       make_land world <dir>\n       make_land lake <dir>\n       make_land map <dir>\n       make_land patch <dir>\n       make_land tree lime|oak|birch|spruce|bush <dir>\n"
                    "       make_land trial \"leaves six|two|card|boughs|few\"|\"meadow 1|2|4|8|thin|one\" <dir>\n");
        return 2;
    }
    const fs::path dir = argv[trial ? 3 : patch ? 2 : 1];
    fs::create_directories(dir / "textures");
    if (!trial && !patch) return (pictures ? make_all(dir) : make(dir)) ? 0 : 1;
    if (!land::write_pictures(dir / "textures", !one_tree)) return 1;
    land::materials(one_tree);
    return (growing ? land::write_growing(dir) : patch ? land::write_patch(dir) : one_tree ? land::write_tree(argv[2], dir) : land::write_trial(argv[2], dir)) ? 0 : 1;
}

}   // namespace

int main(int argc, char** argv)
{
    try {
        return run(argc, argv);
    } catch (const std::exception& e) {         // a folder that cannot be written, or no memory
        std::printf("make_land: %s\n", e.what());
        return 1;
    }
}
