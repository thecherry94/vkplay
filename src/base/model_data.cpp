// From a file to a model: the order of it all. What each step does stands in a file of its own (gltf_loader.h).
#include "base/model_data.h"

#include "base/gltf_loader.h"
#include "base/log.h"
#include "base/platform.h"

#include <algorithm>
#include <chrono>
#include <exception>

namespace fs = std::filesystem;

// book-begin: moving-last
// Numbers the objects so that all that can move come last: whatever is kept
// for moving things only is then one piece, and one comparison tells which
// is which. Among them those that travel come last, and of these the deformed
// ones, for the same reason.
void model_moving_last(ModelData& data)
{
    // What only sways in the wind stands between those that never move and those that do.
    const auto rank = [](const NodeData& n) { return n.moving == kNoNode ? (n.sways > 0.0f ? 1 : 0) : !n.travels ? 2 : n.skin == kNoSkin ? 3 : 4; };
    std::stable_sort(data.nodes.begin(), data.nodes.end(), [&](const NodeData& a, const NodeData& b) { return rank(a) < rank(b); });
    data.instances.clear();
    data.swaying_instances = data.moving_instances = data.travelling_instances = 0;
    for (NodeData& node : data.nodes) {
        const uint32_t first = data.meshes[node.mesh].first_primitive, count = data.meshes[node.mesh].primitive_count;
        node.first_instance = static_cast<uint32_t>(data.instances.size());
        for (uint32_t i = 0; i < count; ++i) data.instances.push_back({first + i, node.world, node.reserved != 0});
        if (node.moving != kNoNode) data.moving_instances += count;
        else if (node.sways > 0.0f) data.swaying_instances += count;
        if (node.travels) data.travelling_instances += count;
    }
}
// book-end: moving-last

namespace {

using Clock = std::chrono::steady_clock;
struct Moments {
    Clock::time_point start, reading, geometry, pictures;       // when each was done
};

// book-begin: loader-order
// Everything but materials and pictures. Returns why it cannot be had, or nothing.
std::string read_scene(GltfReading& in, const std::vector<MaterialUse>& uses, uint32_t animation)
{
    ModelData& out = in.out;
    GltfNodes nodes;
    GltfMeshes meshes;
    if (std::string problem = gltf_joints(*in.data, nodes); !problem.empty()) return problem;
    if (std::string problem = gltf_meshes(in, uses, meshes); !problem.empty()) return problem;
    gltf_animations(in, animation, nodes);
    if (std::string problem = gltf_objects(in, meshes, nodes); !problem.empty()) return problem;
    if (std::string problem = gltf_skins(in, meshes, nodes); !problem.empty()) return problem;
    if (!out.animation.nodes.empty() || !out.animation.clips.empty()) {
        gltf_keep_what_shows(out);
        // The matrices of what stands above a moving node are not from a key.
        if (std::string problem = animation_problem(out.animation); !problem.empty()) return problem;
        if (animation != kEveryAnimation) gltf_find_travellers(out);      // whoever is taken from a cast travels
        model_moving_last(out);
    } else if (std::ranges::any_of(out.nodes, [](const NodeData& n) { return n.sways > 0.0f; })) {
        model_moving_last(out);
    }
    return {};
}

// All steps in their order. Returns why the file cannot be loaded, or nothing.
std::string read_model(GltfReading& in, GltfPictures& pictures, uint32_t animation, Moments& done)
{
    if (std::string problem = gltf_open(in); !problem.empty()) return problem;
    done.reading = Clock::now();
    std::vector<MaterialUse> uses;
    if (std::string problem = gltf_materials(in, pictures, uses); !problem.empty()) return problem;
    pictures.begin();                // on other threads, while this one goes on
    if (std::string problem = read_scene(in, uses, animation); !problem.empty()) return problem;
    done.geometry = Clock::now();
    if (!pictures.end()) return "a texture is missing or damaged";
    done.pictures = Clock::now();
    return {};
}
// book-end: loader-order

void say_what_there_is(const std::string& name, const ModelData& out, size_t materials, const Moments& done)
{
    if (out.zero_area_triangles > 0) log_info("{}: {} triangles have no area", name, out.zero_area_triangles);
    const auto ms = [](Clock::time_point from, Clock::time_point to) { return std::chrono::duration<double, std::milli>(to - from).count(); };
    log_info("loaded {}: {} triangles, {} instances, {} materials, {} textures; {:.0f} ms reading, {:.0f} ms geometry, "
             "{:.0f} ms more for the pictures", name, out.indices.size() / 3, out.instances.size(), materials,
             out.textures.size(), ms(done.start, done.reading), ms(done.reading, done.geometry), ms(done.geometry, done.pictures));
    for (const AnimationClip& clip : out.animation.clips) log_info("animation '{}': {:.2f} s, {} channels", clip.name, clip.length, clip.channels.size());
    if (out.moving_instances > 0) log_info("{} of {} instances can move, {} of them leave their place", out.moving_instances, out.instances.size(), out.travelling_instances);
    if (out.skins.empty()) return;
    size_t joints = 0;
    for (const SkinData& skin : out.skins) joints += skin.joints.size();
    log_info("{} parts of meshes are deformed by {} joints, {} vertices", out.skinned.size(), joints, out.rest.size());
}

bool load(const fs::path& file, ModelData& out, const PictureSettings& settings, uint32_t animation)
{
    const std::string name = path_text(file);
    Moments done = {.start = Clock::now()};
    GltfReading in = {.path = file, .out = out};
    GltfPictures pictures(file, settings, out);         // after `in`, so that its threads end before what they read
    const std::string problem = read_model(in, pictures, animation, done);
    if (!problem.empty()) log_error("cannot load '{}': {}", name, problem);
    in.warnings.log(name);
    if (!problem.empty()) return false;

    say_what_there_is(name, out, in.data->materials_count, done);
    if (settings.bake) {
        size_t total = 0;
        for (const TextureData& t : out.textures) total += t.baked.bytes.size();
        log_info("textures for the GPU: {:.1f} MiB, {} of {} made anew, {} of them not compressed yet", static_cast<double>(total) / (1024.0 * 1024.0),
                 pictures.made_anew(), out.textures.size(), out.uncompressed.size());
    }
    return true;
}

}   // namespace

bool model_load(const fs::path& file, ModelData& out, const PictureSettings& pictures, uint32_t animation)
{
    out = {};
    bool ok = false;
    try {
        ok = load(file, out, pictures, animation);
    } catch (const std::exception& e) {   // out of memory, above all
        log_error("cannot load the model: {}", e.what());
    }
    if (!ok) out = {};
    return ok;
}
