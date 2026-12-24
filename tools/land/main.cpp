// Writes the scene "open land": a meadow in June, a lime tree, a valley and hills. Its plan is in land.h.
//   make_land <dir> [pictures]         <dir>/land.gltf and land.bin; pictures: also those in <dir>/textures
//   make_land map <dir>                map.png, the land from above
//   make_land trial "<form>" <dir>     a trial (trial.cpp): the same plants in one of several forms
#include "land.h"

#include <cstdio>
#include <string>

int main(int argc, char** argv)
{
    if (argc == 3 && std::string(argv[1]) == "map") return land::write_map(argv[2]) ? 0 : 1;
    const bool trial = argc == 4 && std::string(argv[1]) == "trial", pictures = argc == 3 && std::string(argv[2]) == "pictures";
    if (!trial && argc != 2 && !pictures) {
        std::printf("usage: make_land <dir> [pictures]\n       make_land map <dir>\n       make_land trial \"leaves six|two|card|boughs|few\"|\"meadow 1|2|4|8|thin|one\" <dir>\n");
        return 2;
    }
    const std::filesystem::path dir = argv[trial ? 3 : 1];
    std::error_code error;
    std::filesystem::create_directories(dir / "textures", error);
    if (error) {
        std::printf("cannot use the folder %s\n", dir.string().c_str());
        return 1;
    }
    if (trial || pictures) if (!land::write_pictures(dir / "textures")) return 1;
    land::materials();
    if (trial) return land::write_trial(argv[2], dir) ? 0 : 1;
    land::grounds();
    land::rocks();
    land::trees();
    land::meadow();
    const ModelFile& f = land::file();
    std::printf("%zu triangles stored, %zu shown; %d meshes, %d objects\n", f.triangles_stored, f.triangles_shown, f.mesh_count, f.node_count);
    return f.write(dir, "land", "make_land") && land::write_poses(dir) ? 0 : 1;
}
