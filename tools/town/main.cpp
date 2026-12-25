// Writes the quarter around the mender's lane: <dir>/town.gltf and town*.bin, its sky, and the pictures in <dir>/textures.
//   make_town <lane.gltf> <dir> [<sources>|own|list]
// <lane.gltf>: the lane that becomes one street of it, with or without somebody who walks there. It stays as it is; only the two walls
// that closed its cross street are gone, because the street goes on now. <dir> holds crumpled.txt (blender/crumpled.py) already.
// <sources>: the downloaded pictures (cmake -P scripts/fetch-night-alley-sources.cmake); without them everything but the pictures is
// written; own: the pictures that need none of them. list: also prints from where to look at each shop, to judge them all at close range.
//   make_town --person <lane.gltf> <dir> <out>
// writes <out>/town_person.gltf instead: the same town around another lane, one with a person made by others
// (scripts/fetch-person.cmake). Pictures stay in <dir>. <out> must not be committed.
//
// What is to be seen here: that a town need not repeat itself although it is made of few parts, how far light from hundreds of lamps
// carries in wet streets, and what a renderer has to do when there is much more to see than one lane.
#include "town.h"

#include <algorithm>
#include <cstdio>
#include <string>

int main(int argc, char** argv)
{
    namespace fs = std::filesystem;
    g_round_within = 0.0025f;      // about a pixel from three metres away: half as much would make the files larger than their 30 MB
    const bool person = argc == 5 && std::string(argv[1]) == "--person", list = argc == 4 && std::string(argv[3]) == "list";
    if (!person && argc != 3 && argc != 4) {
        std::printf("usage: make_town <lane.gltf> <dir> [<sources>|own|list]\n       make_town --person <lane.gltf> <dir> <out>\n");
        return 2;
    }
    const fs::path lane = argv[person ? 2 : 1], dir = argv[person ? 3 : 2], out = person ? fs::path(argv[4]) : dir;
    std::error_code error;
    fs::create_directories(person ? out : dir / "textures", error);
    const auto way_to = [&](const fs::path& folder) { return error ? "" : fs::relative(folder, out, error).generic_string() + "/"; };
    const std::string shared = way_to(lane.parent_path()), pictures = person ? way_to(dir) : "";
    if (error) {
        std::printf("cannot use the folder %s\n", out.string().c_str());
        return 1;
    }
    if (!person && !town::write_sky(dir)) return 1;
    if (argc == 4 && !list && !town::write_textures(std::string(argv[3]) == "own" ? "" : argv[3], dir / "textures")) return 1;
    if (!town::read_crumpled(dir / "crumpled.txt")) return 1;

    alley::materials();     // for what is not in a file: which of them are smooth, and how much water they take
    if (!alley::file.begin_with(lane, shared, {"cross street end"})) return 1;
    alley::file.pictures_from = pictures;
    town::materials();
    town::grounds();
    town::quarter();
    town::train();
    town::square();
    town::furniture();
    town::far_town();

    for (const town::ShopPlaced& s : town::shops_placed) if (list) std::printf("%d %.2f,1.60,%.2f,%.1f,1\n", s.shop, s.stand.x, s.stand.y, s.yaw);
    const ModelFile& f = alley::file;
    std::printf("%d houses; %zu triangles stored, %zu shown, both without the lane's; %d materials, %d meshes, %d objects; %zu .bin files\n",
                town::house_count, f.triangles_stored, f.triangles_shown, f.material_count, f.mesh_count, f.node_count, f.bins.size());
    if (!f.write_after(out, person ? "town_person" : "town", "make_town")) return 1;
    // What lies beside the town's file is looked for beside this one as well.
    for (const char* name : {"poses.txt", "flight.txt", "walk.txt", "square.txt", "steam.txt", "particles.txt", "people.txt"}) if (person) fs::copy_file(dir / name, out / name, fs::copy_options::overwrite_existing, error);
    return error ? 1 : 0;
}
