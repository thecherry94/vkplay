// Writes our second scene, "the umbrella mender's lane": <dir>/night_alley.gltf,
// night_alley.bin, night_sky.hdr and the pictures in <dir>/textures.
//   make_night_alley <dir> [<sources>]
// <sources>: the downloaded pictures (cmake -P scripts/fetch-night-alley-sources.cmake).
// Without it everything but the pictures is written.
//   make_night_alley --person <files> <dir> <out> [step=0.018] [joints=150] [walk=0]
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

namespace alley {

using glm::vec3;

namespace {

Material photo(const char* name, const char* base, const char* normal, const char* orm, vec3 tint = vec3(1), float roughness = 1, float metallic = 0, float relief = 1)
{
    return {.name = name, .color = tint, .roughness = roughness, .metallic = metallic, .base = base, .normal = normal, .orm = orm, .normal_scale = relief};
}
void plain(const char* name, vec3 color, float roughness, float metallic = 0) { file.material({.name = name, .color = color, .roughness = roughness, .metallic = metallic}); }
// Plain, but used: dust and scratches from one picture.
void used(const char* name, vec3 color, float roughness) { file.material({.name = name, .color = color, .roughness = roughness, .base = "grime_base.jpg", .orm = "grime_orm.jpg"}); }
void lamp(const char* name, vec3 light, const char* picture = nullptr, vec3 color = vec3(0.35f)) { file.material({.name = name, .color = color, .roughness = 0.4f, .emissive = light, .light = picture}); }

}   // namespace

void materials()
{
    // What water gets into gets darker when it is wet: stone, brick, wood, paper, cloth. Not listed: paint, metal,
    // glass, glaze, plastic, leaves, and the oiled cloth of umbrellas and coat.
    file.porosity = {{"asphalt", 0.9f}, {"kerb", 0.8f}, {"paving", 0.8f}, {"concrete", 0.8f}, {"concrete pole", 0.8f}, {"plaster", 1.0f}, {"plaster foot", 1.0f},
                     {"render", 1.0f}, {"warm wall", 1.0f}, {"ceiling", 1.0f}, {"brick dark", 0.9f}, {"brick dark foot", 0.9f}, {"brick red", 0.9f}, {"brick red foot", 0.9f},
                     {"advert", 0.6f}, {"cedar", 0.8f}, {"wood light", 0.8f}, {"wood dark", 0.5f}, {"rust", 0.5f}, {"clay", 0.9f}, {"carton", 1.0f}, {"cardboard", 1.0f},
                     {"posters", 0.5f}, {"menu", 0.6f}, {"cloth red", 0.8f}, {"cloth mustard", 0.8f}, {"cloth teal", 0.8f}, {"cloth cream", 0.8f}, {"cloth plum", 0.8f},
                     {"cloth signs", 0.8f}, {"trousers", 0.8f}, {"fur", 0.6f}, {"leather", 0.3f}, {"soot", 0.5f}};
    file.grain = {{"asphalt", 0.008f}};
    // Rain leaves everything smoother than its photograph, so the roughness is turned down.
    file.material(photo("asphalt", "ground_base.jpg", "ground_normal.jpg", "ground_orm.jpg"));
    file.material(photo("kerb", "concrete_base.jpg", "concrete_normal.jpg", "concrete_orm.jpg", vec3(1), 0.50f, 0, 0.8f));
    file.material(photo("paving", "concrete_base.jpg", "concrete_normal.jpg", "concrete_orm.jpg", vec3(0.70f), 0.42f, 0, 0.8f));
    file.material(photo("concrete", "concrete_base.jpg", "concrete_normal.jpg", "concrete_orm.jpg", vec3(0.88f), 0.75f));
    file.material(photo("plaster", "plaster_base.jpg", "plaster_normal.jpg", "plaster_orm.jpg", vec3(1), 0.75f));
    file.material(photo("render", "render_base.jpg", "render_normal.jpg", "render_orm.jpg", vec3(0.52f, 0.52f, 0.50f), 0.8f));
    file.material(photo("warm wall", "inside_base.jpg", "render_normal.jpg", "render_orm.jpg", vec3(0.95f, 0.80f, 0.58f), 0.9f));
    file.material(photo("brick dark", "brick_dark_base.jpg", "brick_dark_normal.jpg", "brick_dark_orm.jpg", vec3(1), 0.70f));
    file.material(photo("brick red", "brick_red_base.jpg", "brick_red_normal.jpg", "brick_red_orm.jpg", vec3(1), 0.70f));
    // The lowest 0.8 m: splashed, darker and smoother.
    file.material(photo("brick dark foot", "brick_dark_foot_base.jpg", "brick_dark_normal.jpg", "brick_dark_foot_orm.jpg", vec3(1), 0.70f));
    file.material(photo("brick red foot", "brick_red_foot_base.jpg", "brick_red_normal.jpg", "brick_red_foot_orm.jpg", vec3(1), 0.70f));
    file.material({.name = "advert", .roughness = 0.62f, .base = "advert_base.jpg", .normal = "advert_normal.jpg"});   // worn paint on "brick red"
    file.material(photo("plaster foot", "plaster_foot_base.jpg", "plaster_normal.jpg", "plaster_foot_orm.jpg", vec3(1), 0.75f));
    file.material(photo("tiles", "tiles_base.jpg", "tiles_normal.jpg", "tiles_orm.jpg", vec3(0.62f, 0.80f, 0.78f), 0.8f));
    file.material(photo("cedar", "cedar_base.jpg", "cedar_normal.jpg", "cedar_orm.jpg", vec3(1), 0.8f));
    file.material(photo("wood dark", "paint_base.jpg", "paint_normal.jpg", "paint_orm.jpg", vec3(0.20f, 0.125f, 0.080f), 0.8f));
    file.material(photo("wood light", "paint_base.jpg", "paint_normal.jpg", "paint_orm.jpg", vec3(1.0f, 0.66f, 0.36f), 0.7f));
    file.material(photo("paint green", "paint_base.jpg", "paint_normal.jpg", "paint_orm.jpg", vec3(0.12f, 0.36f, 0.29f), 0.55f));
    file.material(photo("iron sheet", "iron_sheet_base.jpg", "iron_sheet_normal.jpg", "iron_sheet_orm.jpg", vec3(1), 0.7f, 0.7f));
    file.material(photo("iron plain", "enamel_base.jpg", "enamel_normal.jpg", "enamel_orm.jpg", vec3(0.55f, 0.57f, 0.58f), 0.75f, 0.8f));
    file.material(photo("shutter", "shutter_base.jpg", "shutter_normal.jpg", "shutter_orm.jpg", vec3(1), 0.7f, 1));
    file.material(photo("shutter blue", "shutter_base.jpg", "shutter_normal.jpg", "shutter_orm.jpg", vec3(0.45f, 0.80f, 1.0f), 0.7f, 0.5f));
    file.material(photo("rust", "rust_base.jpg", "rust_normal.jpg", "rust_orm.jpg", vec3(1), 0.8f, 1));
    file.material(photo("tread", "tread_base.jpg", "tread_normal.jpg", "tread_orm.jpg", vec3(1), 0.7f, 1));
    file.material(photo("cast iron", "tread_base.jpg", "drops_normal.jpg", "tread_orm.jpg", vec3(0.75f), 0.7f, 1, 0.3f));
    for (const auto& [name, tint] : {std::pair{"enamel white", vec3(1)}, {"enamel cream", vec3(0.92f, 0.84f, 0.66f)}, {"enamel grey", vec3(0.40f, 0.43f, 0.45f)}, {"enamel red", vec3(0.68f, 0.068f, 0.044f)}, {"enamel green", vec3(0.088f, 0.256f, 0.184f)}, {"enamel blue", vec3(0.08f, 0.19f, 0.34f)}, {"stair paint", vec3(0.11f, 0.176f, 0.168f)}, {"sign back dark", vec3(0.08f, 0.13f, 0.21f)}}) {
        file.material(photo(name, "enamel_base.jpg", "enamel_normal.jpg", "enamel_orm.jpg", tint, 0.75f));
    }
    for (const auto& [name, tint] : {std::pair{"canopy red", vec3(0.50f, 0.028f, 0.020f)}, {"canopy mustard", vec3(0.56f, 0.30f, 0.035f)}, {"canopy teal", vec3(0.030f, 0.22f, 0.24f)}, {"canopy plum", vec3(0.20f, 0.045f, 0.16f)}, {"canopy cream", vec3(0.60f, 0.54f, 0.42f)}}) {
        file.material({.name = name, .color = tint, .roughness = 1, .normal = "drops_normal.jpg", .orm = "drops_orm.jpg", .both_sides = true});
    }
    for (const auto& [name, tint] : {std::pair{"cloth red", vec3(0.42f, 0.03f, 0.025f)}, {"cloth mustard", vec3(0.52f, 0.30f, 0.05f)}, {"cloth teal", vec3(0.04f, 0.20f, 0.22f)}, {"cloth cream", vec3(0.58f, 0.52f, 0.41f)}, {"cloth plum", vec3(0.17f, 0.05f, 0.14f)}}) plain(name, tint, 0.85f);
    file.material({.name = "signs", .roughness = 0.45f, .base = "signs_base.jpg"});
    file.material({.name = "menu", .roughness = 0.75f, .base = "menu_base.jpg"});
    file.material({.name = "cloth signs", .roughness = 0.9f, .base = "signs_base.jpg", .both_sides = true});
    file.material({.name = "vending side", .roughness = 0.22f, .base = "vending_side.jpg"});
    file.material({.name = "carton", .roughness = 0.8f, .base = "carton_base.jpg"});
    file.material({.name = "posters", .roughness = 0.38f, .base = "posters_base.jpg", .both_sides = true});

    plain("steel", vec3(0.56f, 0.57f, 0.58f), 0.28f, 1);
    plain("chrome", vec3(0.70f, 0.71f, 0.72f), 0.12f, 1);
    plain("brass", vec3(0.80f, 0.58f, 0.25f), 0.25f, 1);
    plain("steel dark", vec3(0.045f, 0.048f, 0.052f), 0.32f);
    plain("soot", vec3(0.022f), 0.7f);
    plain("cable", vec3(0.024f), 0.35f);
    plain("rubber", vec3(0.026f), 0.45f);
    used("leather", vec3(0.075f, 0.036f, 0.020f), 0.46f);
    plain("lacquer", vec3(0.030f, 0.022f, 0.020f), 0.15f);
    used("stool", vec3(0.34f, 0.045f, 0.030f), 0.32f);
    plain("ceiling", vec3(0.36f, 0.31f, 0.25f), 0.8f);
    used("concrete pole", vec3(0.24f, 0.24f, 0.23f), 0.72f);
    used("cardboard", vec3(0.36f, 0.24f, 0.13f), 1.00f);
    plain("tape", vec3(0.42f, 0.30f, 0.16f), 0.30f);
    used("clay", vec3(0.30f, 0.13f, 0.075f), 0.65f);
    plain("stem", vec3(0.07f, 0.11f, 0.03f), 0.5f);
    file.material({.name = "fur", .color = vec3(0.034f, 0.029f, 0.026f), .roughness = 0.55f});
    plain("cat's eye", vec3(0.55f, 0.46f, 0.05f), 0.05f);
    file.material({.name = "leaf", .color = vec3(0.045f, 0.125f, 0.035f), .roughness = 0.25f, .both_sides = true});
    file.material({.name = "leaf yellow", .color = vec3(0.60f, 0.40f, 0.045f), .roughness = 0.35f, .both_sides = true});
    file.material({.name = "paint bicycle", .color = vec3(0.50f, 0.52f, 0.42f), .roughness = 0.22f, .both_sides = true});
    plain("porcelain", vec3(0.72f, 0.71f, 0.67f), 0.12f);
    plain("porcelain blue", vec3(0.10f, 0.17f, 0.34f), 0.12f);
    file.material({.name = "pane", .color = vec3(0.93f, 0.96f, 0.945f), .roughness = 0, .pane = 1.52f});
    plain("glass dark", vec3(0.022f, 0.026f, 0.030f), 0.05f);
    // Bottles, full ones: closed bodies that light goes through and is bent by. What a centimetre leaves of it.
    file.material({.name = "glass green", .color = {0.52f, 0.76f, 0.55f}, .roughness = 0.06f, .clear = 1.45f});
    file.material({.name = "glass brown", .color = {0.79f, 0.705f, 0.30f}, .roughness = 0.06f, .clear = 1.45f});
    plain("lens red", vec3(0.45f, 0.02f, 0.02f), 0.10f);
    used("plastic red", vec3(0.50f, 0.030f, 0.022f), 0.46f);
    used("plastic orange", vec3(0.62f, 0.20f, 0.025f), 0.46f);
    used("plastic yellow", vec3(0.62f, 0.42f, 0.030f), 0.51f);
    used("plastic teal", vec3(0.025f, 0.28f, 0.28f), 0.46f);
    used("plastic blue", vec3(0.030f, 0.10f, 0.36f), 0.51f);
    used("plastic green", vec3(0.030f, 0.105f, 0.060f), 0.51f);
    used("plastic pale", vec3(0.55f, 0.56f, 0.54f), 0.51f);
    used("plastic dark", vec3(0.040f, 0.042f, 0.046f), 0.51f);

    // The board behind the neon shines a little by itself: with no glare in the camera,
    // that is what makes the letters look lit.
    lamp("sign back", vec3(0.42f, 0.024f, 0.012f), nullptr, vec3(0.30f, 0.022f, 0.016f));
    lamp("glow coral", vec3(10.0f, 1.25f, 0.62f));
    lamp("festoon", vec3(15.0f, 8.2f, 3.2f));
    lamp("dish", vec3(17.0f, 10.8f, 5.7f));
    lamp("glow amber", vec3(9.0f, 4.0f, 0.80f));
    lamp("glow gold", vec3(8.0f, 4.2f, 1.05f));
    lamp("glow ice", vec3(6.0f, 9.0f, 10.0f));
    lamp("glow teal", vec3(0.80f, 9.0f, 7.5f));
    lamp("lantern", vec3(1.8f, 0.95f, 0.45f), "lantern_light.jpg");
    lamp("lamp warm", vec3(8.0f, 4.8f, 2.25f));
    lamp("canopy lamp", vec3(4.6f, 2.6f, 1.15f));
    lamp("cart lamp", vec3(6.0f, 3.4f, 1.5f));
    lamp("bulb", vec3(13.0f, 7.4f, 3.2f));
    lamp("tube cold", vec3(2.6f, 3.6f, 3.2f));
    lamp("tube shutter", vec3(3.2f, 5.0f, 5.4f));
    lamp("back bar", vec3(1.9f, 0.95f, 0.36f));
    lamp("box warm", vec3(2.4f), "signs_light.jpg");
    lamp("box cold", vec3(2.0f, 2.4f, 2.6f), "signs_light.jpg");
    lamp("window warm", vec3(1.9f, 1.55f, 1.15f), "windows_light.jpg");
    lamp("window cold", vec3(0.55f, 0.95f, 1.5f), "windows_light.jpg");
    lamp("shop front", vec3(0.75f, 1.45f, 1.45f), "front_light.jpg");
    lamp("vending light", vec3(2.6f, 3.5f, 4.2f));
    lamp("button red", vec3(3.0f, 0.15f, 0.08f));
    lamp("button green", vec3(0.15f, 2.2f, 0.9f));
}

}   // namespace alley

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
    if (argc >= 5 && std::string(argv[1]) == "--person") {
        alley::PersonOptions options;
        for (int i = 5; i < argc; ++i) {
            const std::string word = argv[i];
            const auto value = [&](const char* name) { const size_t n = std::string(name).size(); return word.compare(0, n, name) == 0 ? word.c_str() + n : nullptr; };
            if (const char* v = value("step=")) options.step = std::clamp(static_cast<float>(std::atof(v)), 0.008f, 0.05f);
            else if (const char* j = value("joints=")) options.coat_joints = std::clamp(std::atoi(j), 8, 170);
            else if (const char* o = value("walk=")) options.only_walk = std::atoi(o) != 0;
            else if (const char* m = value("mistake=")) options.mistake = static_cast<uint32_t>(std::atoi(m));
        }
        return with_person(argv[2], argv[3], argv[4], options);
    }
    if (argc != 2 && argc != 3) {
        std::printf("usage: make_night_alley <dir> [<sources>]\n       make_night_alley --person <files> <dir> <out> [step=0.018] [joints=150] [walk=0]\n");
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
