// Writes our second scene, "the umbrella mender's lane": <dir>/night_alley.gltf,
// night_alley.bin, night_sky.hdr and the pictures in <dir>/textures.
//   make_night_alley <dir> [<sources>]
// <sources>: the downloaded pictures (cmake -P scripts/fetch-night-alley-sources.cmake).
// Without it everything but the pictures is written.
//   make_night_alley --person <files> <dir> <out> [step=0.0165] [fine=0.011] [joints=150] [walk=0] [falls=5]
// writes <out>/night_alley_person.gltf instead: the same lane, taken from <dir>, but with a person made by others,
// whose files scripts/fetch-person.cmake has put into <files>. It takes some minutes. <out> must not be committed.
//
// An original design: a narrow lane at night, just after rain. What the
// path tracer has to show here is light that arrives by detours: signs
// mirrored in puddles, warm rooms that light the ground before them, coloured
// light meeting on wet stone, and darkness in between. The plan: alley.h.
#include "alley.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace {

int with_person(const std::filesystem::path& from, const std::filesystem::path& lane, const std::filesystem::path& out, const alley::PersonOptions& options)
{
    namespace fs = std::filesystem;
    std::error_code error;
    fs::create_directories(out / "textures", error);
    const std::string shared = fs::relative(lane, out, error).generic_string() + "/";
    if (error) {
        std::printf("cannot use the folder %s\n", out.string().c_str());
        return 1;
    }
    alley::materials();
    alley::street();
    alley::houses();
    alley::shops();
    alley::signs();
    alley::things();
    alley::write_movements();
    if (!alley::person_walks(from, out / "textures", options)) return 1;
    if (options.only_walk) return 0;
    // What lies beside the lane's file is looked for beside this one as well.
    for (const char* name : {"poses.txt", "flight.txt", "steam.txt", "particles.txt"}) fs::copy_file(lane / name, out / name, fs::copy_options::overwrite_existing, error);
    return alley::file.write_last(out, shared, "night_alley", "make_night_alley") ? 0 : 1;
}

}   // namespace

int main(int argc, char** argv)
{
    namespace fs = std::filesystem;
    g_round_within = 0.0015f;       // less than a pixel from two metres away
    if (argc >= 5 && std::string(argv[1]) == "--person") {
        alley::PersonOptions options;
        for (int i = 5; i < argc; ++i) {
            const std::string word = argv[i];
            const auto value = [&](const char* name) { const size_t n = std::string(name).size(); return word.compare(0, n, name) == 0 ? word.c_str() + n : nullptr; };
            if (const char* v = value("step=")) options.step = std::clamp(static_cast<float>(std::atof(v)), 0.008f, 0.05f);
            else if (const char* f = value("fine=")) options.fine = std::clamp(static_cast<float>(std::atof(f)), 0.006f, 0.05f);
            else if (const char* s = value("falls=")) options.falls = static_cast<float>(std::atof(s));
            else if (const char* j = value("joints=")) options.coat_joints = std::clamp(std::atoi(j), 8, 170);
            else if (const char* o = value("walk=")) options.only_walk = std::atoi(o) != 0;
            else if (const char* m = value("mistake=")) options.mistake = static_cast<uint32_t>(std::atoi(m));
        }
        return with_person(argv[2], argv[3], argv[4], options);
    }
    if (argc != 2 && argc != 3) {
        std::printf("usage: make_night_alley <dir> [<sources>]\n       make_night_alley --person <files> <dir> <out> [step=0.0165] [fine=0.011] [joints=150] [walk=0]\n");
        return 2;
    }
    const fs::path dir = argv[1];
    std::error_code error;
    fs::create_directories(dir / "textures", error);
    if (error) {
        std::printf("cannot create %s\n", argv[1]);
        return 1;
    }
    if (argc == 3 && !alley::write_textures(argv[2], dir / "textures")) return 1;
    if (!alley::write_sky(dir)) return 1;
    alley::materials();
    alley::street();
    alley::houses();
    alley::shops();
    alley::signs();
    alley::things();
    alley::write_movements();
    alley::walker();
    const ModelFile& f = alley::file;
    std::printf("%zu triangles stored, %zu shown; %d materials, %d meshes, %d objects, %d pictures; %.2f MB of geometry\n", f.triangles_stored, f.triangles_shown,
                f.material_count, f.mesh_count, f.node_count, f.image_count, static_cast<double>(f.bins[0].size()) / 1e6);
    return f.write(dir, "night_alley", "make_night_alley") ? 0 : 1;
}
