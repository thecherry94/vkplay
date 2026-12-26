// Writes the quarter around the mender's lane: <dir>/town.gltf and town*.bin, its sky, and the pictures in <dir>/textures.
//   make_town <lane.gltf> <dir> [<sources>|own|list]
// <lane.gltf>: the lane that becomes one street of it, with or without somebody who walks there. It stays as it is; only the two walls
// that closed its cross street are gone, because the street goes on now. <dir> holds crumpled.txt (blender/crumpled.py) and people.txt already.
// <sources>: the downloaded pictures (cmake -P scripts/fetch-night-alley-sources.cmake); without them everything but the pictures is
// written; own: the pictures that need none of them. list: also prints from where to look at each shop, to judge them all at close range.
//   make_town --person <lane.gltf> <dir> <out>
// writes <out>/town_person.gltf instead: the same town around another lane, one with a person made by others
// (scripts/fetch-person.cmake). Pictures stay in <dir>. <out> must not be committed.
//   make_town --world <lane.gltf> <dir> <out> <number>
// writes <out>/town_<number>.gltf, a quarter for a world out of several files (base/world_file.h), if it is not there or older than this program or the
// lane: its southern street leads out into the open, and what lies around it is somebody else's. Number 1 has the houses of the town itself, any other
// number others. With a lane that has somebody in it, the name ends in _person.
//
// What is to be seen here: that a town need not repeat itself although it is made of few parts, how far light from hundreds of lamps
// carries in wet streets, and what a renderer has to do when there is much more to see than one lane.
#include "town.h"

#include "base/platform.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

// What moves there: steam, fire, people, and where these have room to go round somebody.
constexpr const char* kLivesThere[] = {"steam.txt", "particles.txt", "people.txt", "free_ground.png"};

int main(int argc, char** argv)
{
    namespace fs = std::filesystem;
    g_round_within = 0.0025f;      // about a pixel from three metres away: half as much would make the files larger than their 30 MB
    const std::string first = argc > 1 ? argv[1] : "";
    const int number = argc == 6 && first == "--world" ? std::atoi(argv[5]) : 0;
    const bool world = number > 0 && number < 100, person = argc == 5 && first == "--person", elsewhere = world || person, list = argc == 4 && std::string(argv[3]) == "list";
    if (!elsewhere && argc != 3 && argc != 4) {
        std::printf("usage: make_town <lane.gltf> <dir> [<sources>|own|list]\n       make_town --person <lane.gltf> <dir> <out>\n       make_town --world <lane.gltf> <dir> <out> <number>\n");
        return 2;
    }
    const fs::path lane = argv[elsewhere ? 2 : 1], dir = argv[elsewhere ? 3 : 2], out = elsewhere ? fs::path(argv[4]) : dir;
    const std::string name = world ? "town_" + std::to_string(number) + (lane.stem().string().ends_with("person") ? "_person" : "") : person ? "town_person" : "town";
    std::error_code error;
    if (world) {
        const auto age = [](const fs::path& file) { std::error_code none; const auto t = fs::last_write_time(file, none); return none ? fs::file_time_type::min() : t; };
        fs::path self = executable_dir() / "make_town";
        if (!fs::exists(self, error)) self += ".exe";
        const bool is_fresh = age(out / (name + ".gltf")) > std::max(age(self), age(lane));
        error.clear();
        // Who walks there and what steams may have changed since, and that costs nothing to copy.
        for (const char* what : kLivesThere) if (number == 1 && is_fresh) fs::copy_file(dir / what, out / what, fs::copy_options::overwrite_existing, error);
        if (is_fresh) return error ? 1 : 0;
        std::printf("making quarter %d of the town, once, in %s; that takes a few seconds\n", number, out.string().c_str());
        std::fflush(stdout);
        town::in_a_world = true;
        if (number > 1) town::dice = Rng(2412 + 1000 * static_cast<uint64_t>(number));
    }
    fs::create_directories(elsewhere ? out : dir / "textures", error);
    const auto way_to = [&](const fs::path& folder) { return error ? "" : fs::relative(folder, out, error).generic_string() + "/"; };
    const std::string shared = way_to(lane.parent_path()), pictures = elsewhere ? way_to(dir) : "";
    if (error) {
        std::printf("cannot use the folder %s\n", out.string().c_str());
        return 1;
    }
    if (!elsewhere && !town::write_sky(dir)) return 1;
    if (argc == 4 && !list && !town::write_textures(std::string(argv[3]) == "own" ? "" : argv[3], dir / "textures")) return 1;
    if (!town::read_crumpled(dir / "crumpled.txt")) return 1;
    if (!fs::exists(dir / "people.txt") || !town::read_people(dir / "people.txt")) {       // without it another town would come out: flags and bicycles keep out of people's ways
        std::printf("cannot read %s\n", path_text(dir / "people.txt").c_str());
        return 1;
    }

    alley::materials();     // for what is not in a file: which of them are smooth, and how much water they take
    if (!alley::file.begin_with(lane, shared, {"cross street end"})) return 1;
    alley::file.pictures_from = pictures;
    town::materials();
    town::grounds();
    town::quarter();
    town::train();
    town::square();
    town::furniture();
    town::small_things_in_the_street();
    town::far_town();

    for (const town::ShopPlaced& s : town::shops_placed) if (list) std::printf("%d %.2f,1.60,%.2f,%.1f,1\n", s.shop, s.stand.x, s.stand.y, s.yaw);
    const ModelFile& f = alley::file;
    std::printf("%d houses; %zu triangles stored, %zu shown, both without the lane's; %d materials, %d meshes, %d objects; %zu .bin files\n",
                town::house_count, f.triangles_stored, f.triangles_shown, f.material_count, f.mesh_count, f.node_count, f.bins.size());
    if (!f.write_after(out, name, "make_town")) return 1;
    // What lies beside the town's file is looked for beside this one as well. In a world only the first quarter has it, and ways through that are the world's own.
    for (const char* what : kLivesThere) if (person || number == 1) fs::copy_file(dir / what, out / what, fs::copy_options::overwrite_existing, error);
    for (const char* what : {"poses.txt", "flight.txt", "walk.txt", "square.txt"}) if (person) fs::copy_file(dir / what, out / what, fs::copy_options::overwrite_existing, error);
    return error ? 1 : 0;
}
