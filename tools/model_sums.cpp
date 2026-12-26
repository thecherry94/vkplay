// What the loader makes of a glTF file, every part of it as one number, and what it says about the file. No GPU.
//   model_sums <empty folder for textures> <file>...
// scripts/same-models.cmake compares two builds with it. opening_times has the sum of the vertices and textures as well, but not
// of materials, objects, movement and skins: a mistake there would only be seen in a picture.
#include "base/model_data.h"
#include "base/people.h"
#include "base/texture_cache.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace {

// Structs with gaps between their members go in member by member: what stands in a gap is chance.
class Sum {
public:
    template <typename... T>
    Sum& of(const T&... values)
    {
        (bytes(&values, sizeof(values)), ...);
        return *this;
    }
    template <typename T>
    Sum& all(const std::vector<T>& items)
    {
        of(items.size());
        bytes(items.data(), items.size() * sizeof(T));
        return *this;
    }
    Sum& text(const std::string& words)
    {
        of(words.size());
        bytes(words.data(), words.size());
        return *this;
    }
    unsigned long long value() const { return sum; }

private:
    void bytes(const void* data, size_t size) { sum = hash_bytes({static_cast<const uint8_t*>(data), size}, sum); }
    uint64_t sum = 0;
};

Sum sum_of_materials(const ModelData& m)
{
    Sum s;
    for (const MaterialData& a : m.materials) {
        s.of(a.base_color, a.emissive, a.metallic, a.roughness, a.normal_scale, a.occlusion_strength, a.porosity, a.grain, a.age, a.pale, a.rust, a.sheltered, a.soft, a.alpha_mask, a.alpha_cutoff, a.double_sided, a.flickers);
        s.text(a.name).of(a.pane, a.clear, a.leaf, a.leaf_tint, a.bare, a.tex_base_color, a.tex_metal_rough, a.tex_normal, a.tex_occlusion, a.tex_emissive);
    }
    return s;
}

Sum sum_of_textures(const ModelData& m)
{
    // For somebody who waits only so much may stay uncompressed (kMostUncompressed). The threads' order decides which texture is the first beyond
    // that and gets compressed after all: in the town with real people one of 93.
    const bool by_chance = !m.uncompressed.empty() && std::ranges::any_of(m.textures, [](const TextureData& t) { return t.baked.format != TextureFormat::Rgba8; });
    Sum s;
    for (const TextureData& t : m.textures) {
        s.all(t.rgba).of(t.width, t.height, t.srgb, t.sampler.u, t.sampler.v, t.sampler.nearest);
        s.of(t.role.uses, t.role.alpha_cutoff, t.role.normal_map, t.role.normal_scale, t.role.roughness);
        if (by_chance) continue;
        s.of(t.baked.format, t.baked.srgb).all(t.baked.bytes);
        for (const TextureLevel& l : t.baked.levels) s.of(l.width, l.height, l.offset, l.size);
    }
    if (by_chance) return s;
    // Threads put these down in the order in which they are done.
    std::vector<UncompressedTexture> waiting = m.uncompressed;
    std::ranges::sort(waiting, {}, &UncompressedTexture::number);
    for (const UncompressedTexture& t : waiting) s.of(t.number, t.format).text(t.key);
    return s;
}

Sum sum_of_objects(const ModelData& m)
{
    Sum s;
    s.all(m.primitives).all(m.instances).of(m.swaying_instances, m.moving_instances, m.travelling_instances, m.zero_area_triangles);
    for (const MeshRange& r : m.meshes) s.of(r.first_primitive, r.primitive_count, r.windy);
    for (const NodeData& n : m.nodes) s.of(n.mesh, n.first_instance, n.world, n.moving, n.skin, n.sways, n.travels).text(n.name);
    return s;
}

Sum sum_of_movement(const ModelData& m)
{
    const AnimationData& a = m.animation;
    Sum s;
    s.all(a.times).all(a.values).all(a.rest).all(a.nodes);
    for (const std::string& name : a.names) s.text(name);
    for (const AnimationClip& clip : a.clips) {
        s.text(clip.name).of(clip.length);
        for (const AnimationChannel& c : clip.channels) s.of(c.pose, c.target, c.step, c.first_key, c.key_count, c.first_value);
    }
    if (a.people) for (const Person& p : a.people->persons) s.text(p.name).of(p.skeleton, p.first_node, p.length);
    return s;
}

Sum sum_of_skins(const ModelData& m)
{
    Sum s;
    for (const SkinData& skin : m.skins) s.all(skin.joints).all(skin.inverse_bind);
    s.all(m.skinned).all(m.rest).all(m.weights);
    return s;
}

void load(const char* file, const char* how, const PictureSettings& pictures, uint32_t animation, bool people = false)
{
    std::printf("%s, %s\n", file, how);
    ModelData m;
    const bool ok = model_load(file, m, pictures, animation) && (!people || people_of_model(file, m, pictures, true));
    std::printf("%s: %zu vertices %016llx, materials %016llx, textures %016llx, objects %016llx, movement %016llx, skins %016llx\n", ok ? "loaded" : "refused", m.vertices.size(),
                Sum().all(m.vertices).all(m.indices).value(), sum_of_materials(m).value(), sum_of_textures(m).value(), sum_of_objects(m).value(), sum_of_movement(m).value(), sum_of_skins(m).value());
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc < 3) {
        std::printf("usage: model_sums <empty folder for textures> <file>...\n");
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IONBF, 0);       // warnings take another way out and must not overtake
    for (int i = 2; i < argc; ++i) {
        load(argv[i], "pictures as in the file", {}, kAllAnimations);
        load(argv[i], "textures not compressed, every animation", {.bake = true, .compress = false}, kEveryAnimation);
        // The sum has their names in the cache as well: other names would mean that everybody's textures are made anew.
        load(argv[i], "textures for somebody who waits, the second animation", {.bake = true, .cache = std::filesystem::path(argv[1]) / std::to_string(i), .impatient = true}, 1);
        if (std::filesystem::exists(std::filesystem::path(argv[i]).replace_filename("people.txt"))) load(argv[i], "with everybody in its people.txt, in the rain", {.bake = true, .compress = false}, kAllAnimations, true);
    }
    return 0;
}
