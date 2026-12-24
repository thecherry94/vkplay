// Writes the scene "open land": a meadow in June, a lime tree, a valley and hills. Its plan is in land.h.
//   make_land <dir> [pictures]         <dir>/land.gltf and land.bin; pictures: also those in <dir>/textures
//   make_land map <dir>                map.png, the land from above: squares of 500 m, lines of 20 m
//   make_land tree <kind> <dir>        lime, oak, birch, spruce or bush, as it is seen from four distances, beside each other
//   make_land patch <dir>              a small piece of land for tests (trial.cpp)
//   make_land trial "<form>" <dir>     a trial (trial.cpp): the same plants in one of several forms
#include "land.h"

#include <cstdio>
#include <string>

int main(int argc, char** argv)
{
    if (argc == 3 && std::string(argv[1]) == "map") return land::write_map(argv[2]) ? 0 : 1;
    const bool patch = argc == 3 && std::string(argv[1]) == "patch", one_tree = argc == 4 && std::string(argv[1]) == "tree", trial = argc == 4 && (one_tree || std::string(argv[1]) == "trial"), pictures = argc == 3 && std::string(argv[2]) == "pictures";
    if (!trial && !patch && argc != 2 && !pictures) {
        std::printf("usage: make_land <dir> [pictures]\n       make_land map <dir>\n       make_land tree lime|oak|birch|spruce|bush <dir>\n       make_land trial \"leaves six|two|card|boughs|few\"|\"meadow 1|2|4|8|thin|one\" <dir>\n");
        return 2;
    }
    const std::filesystem::path dir = argv[trial ? 3 : patch ? 2 : 1];
    std::error_code error;
    std::filesystem::create_directories(dir / "textures", error);
    if (error) {
        std::printf("cannot use the folder %s\n", dir.string().c_str());
        return 1;
    }
    if (trial || patch || pictures) if (!land::write_pictures(dir / "textures", !one_tree)) return 1;
    land::materials(one_tree);
    if (patch) return land::write_patch(dir) ? 0 : 1;
    if (one_tree) return land::write_tree(argv[2], dir) ? 0 : 1;
    if (trial) return land::write_trial(argv[2], dir) ? 0 : 1;
    land::grounds();
    land::rocks();
    land::woods();
    land::valley();
    land::meadow();
    land::all_stand();
    const ModelFile& f = land::file();
    std::printf("%zu triangles stored, %zu shown; %d meshes, %d objects\n", f.triangles_stored, f.triangles_shown, f.mesh_count, f.node_count);
    return f.write(dir, "land", "make_land") && land::write_poses(dir) ? 0 : 1;
}
