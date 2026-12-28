// What surfaces are made of: glTF's materials in our words, and what cannot be said in them. Where a file asks for more than
// we can draw, it gets the nearest that we can, and a warning.
#include "base/gltf_loader.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <set>

namespace {

// book-begin: uv-mapping
UvMapping uv_mapping(const cgltf_texture_view& view)
{
    UvMapping m = {.set = view.texcoord};
    if (view.has_transform) {
        const cgltf_texture_transform& t = view.transform;
        if (t.has_texcoord) m.set = t.texcoord;
        const float c = std::cos(t.rotation), s = std::sin(t.rotation);
        // Scaled, then turned, then moved. Columns: what u, v and 1 become.
        // The extension's formula turns the other way than its own example;
        // this is the example's way and that of Khronos' viewer.
        m.transform = glm::mat3x2(c * t.scale[0], -s * t.scale[0], s * t.scale[1], c * t.scale[1], t.offset[0], t.offset[1]);
    }
    return m;
}
// book-end: uv-mapping

// Reads one material after the other.
struct Materials {
    GltfReading& in;
    GltfPictures& pictures;
    std::set<std::string, std::less<>> lacking;   // extensions used in a way we cannot show

    std::string read(const cgltf_material& source, MaterialData& m, MaterialUse& use);
    bool glass_from(const cgltf_material& source, MaterialData& m);
    void clear_body(const cgltf_material& source, MaterialData& m);
    void leaf_from(const cgltf_material& source, MaterialData& m);
    void unsupported_extensions(const cgltf_material& source, bool glass, const MaterialData& leaf);
    bool fits_in(const cgltf_material& source, const cgltf_texture_view& view, const char* label, MaterialUse& use);
    void textures(const cgltf_material& source, MaterialData& m, MaterialUse& use);
};

// What stands in the file as a number, "extras" for rain and for people who walk included.
MaterialData numbers_of(const cgltf_material& source)
{
    MaterialData m;
    if (source.has_pbr_metallic_roughness) {
        const cgltf_pbr_metallic_roughness& pbr = source.pbr_metallic_roughness;
        m.base_color = {pbr.base_color_factor[0], pbr.base_color_factor[1], pbr.base_color_factor[2], pbr.base_color_factor[3]};
        m.metallic = pbr.metallic_factor;
        m.roughness = pbr.roughness_factor;
    }
    m.emissive = {source.emissive_factor[0], source.emissive_factor[1], source.emissive_factor[2]};
    if (source.has_emissive_strength) m.emissive *= source.emissive_strength.emissive_strength;
    m.normal_scale = source.normal_texture.texture ? source.normal_texture.scale : 1.0f;
    m.occlusion_strength = source.occlusion_texture.texture ? source.occlusion_texture.scale : 1.0f;
    m.alpha_mask = source.alpha_mode == cgltf_alpha_mode_mask;
    m.alpha_cutoff = source.alpha_cutoff;
    m.double_sided = source.double_sided != 0;
    if (source.name) m.name = source.name;

    const char* extras = source.extras.data;
    // Without a word: what is rough and no metal is porous.
    m.porosity = std::clamp(gltf_extra(extras, "\"porosity\"", (1.0f - m.metallic) * glm::smoothstep(0.4f, 0.8f, m.roughness)), 0.0f, 1.0f);
    m.grain = std::clamp(gltf_extra(extras, "\"grain\"", 0.0f), 0.0f, 1.0f);
    m.age = std::clamp(gltf_extra(extras, "\"age\"", 0.0f), 0.0f, 1.0f);
    m.stone = gltf_extra(extras, "\"stone\"", 0.0f) != 0.0f;
    if (m.stone) m.grain = 0.01f;
    m.pale = std::clamp(gltf_extra(extras, "\"pale\"", 0.0f), 0.0f, 1.0f);
    m.rust = std::clamp(gltf_extra(extras, "\"rust\"", 0.0f), 0.0f, 1.0f);
    m.sheltered = gltf_extra(extras, "\"sheltered\"", 0.0f) > 0.0f;
    m.soft = gltf_extra(extras, "\"soft\"", m.alpha_mask ? 1.0f : 0.0f) > 0.0f;
    return m;
}

// Whether a renderer can calculate with it.
bool sane(const MaterialData& m)
{
    const float numbers[] = {m.base_color.r, m.base_color.g, m.base_color.b, m.base_color.a, m.emissive.r, m.emissive.g, m.emissive.b,
                             m.metallic, m.roughness, m.normal_scale, m.occlusion_strength, m.alpha_cutoff};
    return std::ranges::all_of(numbers, [](float v) { return std::abs(v) <= kMaxNumber; });      // written so that NaN fails too
}

std::string Materials::read(const cgltf_material& source, MaterialData& m, MaterialUse& use)
{
    m = numbers_of(source);
    use.unlit = source.unlit != 0;
    const bool glass = glass_from(source, m);
    if (!glass) leaf_from(source, m);
    if (source.alpha_mode == cgltf_alpha_mode_blend && !glass) in.warnings.add("a transparent material is drawn opaque", source.name);

    if (source.has_pbr_metallic_roughness && fits_in(source, source.pbr_metallic_roughness.base_color_texture, "base colour", use)) {
        m.tex_base_color = pictures.texture(source.pbr_metallic_roughness.base_color_texture, true, kUseColor);
    }
    if (source.unlit) {
        // Always in its own colour. Nearest to that comes black metal,
        // which reflects next to nothing, glowing in that colour.
        in.warnings.add("KHR_materials_unlit is drawn as a black surface that glows, so exposure changes it", source.name);
        m.emissive = glm::vec3(m.base_color);
        m.tex_emissive = m.tex_base_color;
        m.base_color = glm::vec4(0, 0, 0, m.base_color.a);
        m.metallic = m.roughness = m.normal_scale = m.occlusion_strength = 1.0f;
    } else {
        unsupported_extensions(source, glass, m);
        textures(source, m, use);
    }
    return sane(m) ? std::string() : std::format("material '{}' has an impossible value", printable(source.name));
}

// The first texture there is decides about the coordinates. One that
// needs others would land in the wrong places: better none.
bool Materials::fits_in(const cgltf_material& source, const cgltf_texture_view& view, const char* label, MaterialUse& use)
{
    if (!view.texture) return false;
    if (!view.texture->image) {
        in.warnings.add("a texture has no PNG or JPEG image and is ignored", source.name);
        return false;
    }
    const UvMapping uv = uv_mapping(view);
    if (!use.textured) {
        use.textured = true;
        use.uv = uv;
    }
    if (uv == use.uv) return true;
    if (uv.transform != use.uv.transform) lacking.insert("KHR_texture_transform");
    in.warnings.add(std::format("the {} texture is placed differently from the material's first texture (another "
                                "KHR_texture_transform or set of coordinates), which is not supported; left out", label),
                    source.name);
    return false;
}

// All but that of the base colour. A number that goes with a texture means nothing without it.
void Materials::textures(const cgltf_material& source, MaterialData& m, MaterialUse& use)
{
    const auto there = [](const cgltf_texture_view& view) { return view.texture && view.texture->image; };
    const cgltf_texture_view& metal_rough = source.pbr_metallic_roughness.metallic_roughness_texture;
    if (source.has_pbr_metallic_roughness && metal_rough.texture) {
        if (fits_in(source, metal_rough, "roughness", use)) m.tex_metal_rough = pictures.texture(metal_rough, false, kUseMetalRough);
        else if (there(metal_rough)) m.metallic = 0.0f;   // the texture would have said where; most things are not metal
    }
    if (fits_in(source, source.normal_texture, "normal", use)) m.tex_normal = pictures.texture(source.normal_texture, false, kUseNormal);
    if (fits_in(source, source.emissive_texture, "emissive", use)) m.tex_emissive = pictures.texture(source.emissive_texture, true, kUseColor);
    else if (there(source.emissive_texture)) m.emissive = glm::vec3(0.0f);
    if (fits_in(source, source.occlusion_texture, "occlusion", use)) m.tex_occlusion = pictures.texture(source.occlusion_texture, false, kUseOcclusion);
    if (m.clear > 0.0f) m.tex_base_color = m.tex_metal_rough = m.tex_normal = m.tex_occlusion = -1;
    if (m.tex_normal < 0) m.normal_scale = 1.0f;
    if (m.tex_occlusion < 0) m.occlusion_strength = 1.0f;
}

// Extensions that make a material look different from what we draw. Values
// that change nothing (a clear coat of strength 0) are fine.
void Materials::unsupported_extensions(const cgltf_material& m, bool glass, const MaterialData& leaf)
{
    const auto lack = [&](bool used, const char* extension, const char* effect) {
        if (!used) return;
        lacking.insert(extension);
        in.warnings.add(std::format("{} is not supported, {}", extension, effect), m.name);
    };
    const cgltf_pbr_metallic_roughness& pbr = m.pbr_metallic_roughness;
    // These speak about what is not metal.
    const bool all_metal = !(m.has_pbr_specular_glossiness && !m.has_pbr_metallic_roughness) &&
                           (!m.has_pbr_metallic_roughness || (pbr.metallic_factor >= 1.0f && !pbr.metallic_roughness_texture.texture));
    const auto any = [](const float (&colour)[3], float neutral) {
        return colour[0] != neutral || colour[1] != neutral || colour[2] != neutral;
    };
    const cgltf_specular& s = m.specular;
    lack(m.has_ior && !all_metal && !glass && m.ior.ior != 1.5f, "KHR_materials_ior", "drawn with the usual index of refraction 1.5");
    lack(m.has_specular && !all_metal && !leaf.bare &&
             (s.specular_factor != 1.0f || any(s.specular_color_factor, 1.0f) || s.specular_texture.texture || s.specular_color_texture.texture),
         "KHR_materials_specular", "drawn with the usual reflection of 4 %");
    lack(m.has_clearcoat && m.clearcoat.clearcoat_factor != 0.0f, "KHR_materials_clearcoat", "drawn without the coat");
    lack(m.has_transmission && !all_metal && !glass && m.transmission.transmission_factor != 0.0f, "KHR_materials_transmission", "drawn opaque");
    lack(m.has_diffuse_transmission && !all_metal && !(leaf.leaf > 0.0f) && m.diffuse_transmission.diffuse_transmission_factor != 0.0f,
         "KHR_materials_diffuse_transmission", "drawn opaque");
    lack(m.has_volume && !all_metal && !glass && m.volume.thickness_factor != 0.0f, "KHR_materials_volume", "drawn as a surface");
    lack(m.has_sheen && any(m.sheen.sheen_color_factor, 0.0f), "KHR_materials_sheen", "drawn without it");
    lack(m.has_iridescence && m.iridescence.iridescence_factor != 0.0f, "KHR_materials_iridescence", "drawn without it");
    lack(m.has_anisotropy && m.anisotropy.anisotropy_strength != 0.0f, "KHR_materials_anisotropy", "drawn equally rough in all directions");
    lack(m.has_dispersion && m.dispersion.dispersion != 0.0f, "KHR_materials_dispersion", "drawn without it");
    lack(m.has_pbr_specular_glossiness && !m.has_pbr_metallic_roughness, "KHR_materials_pbrSpecularGlossiness",
         "drawn as if nothing were said about the surface");
}

// book-begin: load-pane
// Glass that is thin and clear, all of it: light goes straight through. What
// else a file may do with it (a picture that says where it is clear, holes,
// a glow) leaves it as solid as it would be without the extension. With a
// thickness (KHR_materials_volume) it is no sheet but a closed body, and bends light.
bool Materials::glass_from(const cgltf_material& source, MaterialData& m)
{
    const cgltf_transmission& t = source.transmission;
    if (!source.has_transmission || source.unlit || !(t.transmission_factor >= 0.5f) || t.transmission_texture.texture || m.alpha_mask ||
        m.metallic >= 1.0f || m.emissive != glm::vec3(0.0f)) {
        return false;
    }
    if (t.transmission_factor < 1.0f) in.warnings.add("glass that lets only part of the light through is drawn as clear as glass can be", source.name);
    float refraction = source.has_ior ? source.ior.ior : 1.5f;
    if (!(refraction >= 1.0f && refraction <= kMostRefraction)) {
        in.warnings.add("glass has an index of refraction that no glass has; 1.5 is used", source.name);
        refraction = 1.5f;
    }
    // A tint takes light away. And a pane has no back.
    for (int c = 0; c < 3; ++c) m.base_color[c] = std::clamp(m.base_color[c], 0.0f, 1.0f);
    m.base_color.a = 1.0f;
    m.metallic = m.porosity = m.grain = 0.0f;
    if (source.has_volume && source.volume.thickness_factor > 0.0f && std::isfinite(source.volume.thickness_factor)) {
        if (in.out.materials.size() <= kMostClearMaterial) {
            m.clear = refraction;
            clear_body(source, m);
            return true;
        }
        in.warnings.add("solid glass is drawn as a thin pane: only the first 1000 materials of a file may be solid glass", source.name);
    }
    m.pane = refraction;
    m.double_sided = true;
    return true;
}
// book-end: load-pane
// book-begin: load-clear
// A file says after which way through the glass which colour is left. By the law of Beer and
// Lambert twice the way takes the same share twice, so that is a power of what one
// centimetre leaves, and that is what we keep. The base colour is meant to tint each face; we
// spread it over the thickness that the file names.
void Materials::clear_body(const cgltf_material& source, MaterialData& m)
{
    const cgltf_volume& v = source.volume;
    if (v.thickness_texture.texture) in.warnings.add("the thickness of a clear body is that of its shape, not that of a picture", source.name);
    if (source.normal_texture.texture || source.pbr_metallic_roughness.base_color_texture.texture) in.warnings.add("pictures on a clear body are left out", source.name);
    for (int c = 0; c < 3; ++c) {
        float left = std::pow(m.base_color[c], 0.01f / v.thickness_factor);
        if (v.attenuation_distance > 0.0f) left *= std::pow(std::clamp(v.attenuation_color[c], 0.0f, 1.0f), 0.01f / v.attenuation_distance);
        m.base_color[c] = std::isfinite(left) ? std::clamp(left, 0.0f, 1.0f) : 1.0f;
    }
    m.double_sided = false;
}
// book-end: load-clear
// book-begin: load-leaf
// Leaves, petals, paper: part of the light goes through and is scattered on the far side. The file gives that light a colour of its own, picture included. Ours has
// the picture of the base colour, times a tint, which is what a leaf needs. And things without a skin: of a meadow half a kilometre away
// no blade mirrors the horizon as a flat sheet would.
void Materials::leaf_from(const cgltf_material& source, MaterialData& m)
{
    const cgltf_diffuse_transmission& t = source.diffuse_transmission;
    const cgltf_specular& s = source.specular;
    const bool lets_through = source.has_diffuse_transmission && t.diffuse_transmission_factor > 0.0f, bare = source.has_specular && s.specular_factor == 0.0f && !s.specular_texture.texture;
    if (!(lets_through || bare) || source.unlit || m.metallic >= 1.0f) return;
    if (m.emissive != glm::vec3(0.0f) || in.out.materials.size() > kMostLeafMaterial) {
        in.warnings.add("a leaf that glows, or is not among the first 2000 materials, is drawn like any other surface", source.name);
        return;
    }
    m.bare = bare;
    m.metallic = 0.0f;
    if (!lets_through) return;
    m.leaf = std::min(t.diffuse_transmission_factor, 1.0f);
    const cgltf_texture* picture = source.has_pbr_metallic_roughness ? source.pbr_metallic_roughness.base_color_texture.texture : nullptr;
    if (t.diffuse_transmission_texture.texture || t.diffuse_transmission_color_texture.texture != picture) {
        in.warnings.add("the light that a leaf lets through has the picture of its base colour, not one of its own", source.name);
    }
    for (int c = 0; c < 3; ++c) {
        const float tint = t.diffuse_transmission_color_factor[c] / m.base_color[c];
        m.leaf_tint[c] = std::isfinite(tint) ? std::clamp(tint, 0.0f, 16.0f) : 0.0f;
    }
}
// book-end: load-leaf

// What is known about the use of each texture once all materials are read.
void texture_roles(ModelData& out)
{
    std::vector<bool> paired(out.textures.size());
    for (const MaterialData& m : out.materials) {
        if (m.alpha_mask && m.tex_base_color >= 0) {
            TextureRole& role = out.textures[static_cast<size_t>(m.tex_base_color)].role;
            // Several materials may cut the same texture differently; the first wins.
            if (!(role.uses & kUseMask)) role.alpha_cutoff = m.base_color.a > 0.0f ? m.alpha_cutoff / m.base_color.a : 2.0f;
            role.uses |= kUseMask;
        }
        if (m.tex_metal_rough >= 0) {
            // Small levels take in the roughness that their normal map lost.
            // Only if every material pairs the two alike.
            const size_t number = static_cast<size_t>(m.tex_metal_rough);
            TextureRole wanted = out.textures[number].role;
            wanted.normal_map = m.tex_normal;
            wanted.normal_scale = m.normal_scale;
            wanted.roughness = m.roughness;
            TextureRole& role = out.textures[number].role;
            if (!paired[number]) role = wanted;
            else if (!(role == wanted)) role.normal_map = -1;
            paired[number] = true;
        }
    }
}

}   // namespace

std::string gltf_materials(GltfReading& in, GltfPictures& pictures, std::vector<MaterialUse>& uses)
{
    Materials materials = {.in = in, .pictures = pictures};
    for (size_t i = 0; i < in.data->materials_count; ++i) {
        MaterialData m;
        MaterialUse use;
        if (std::string problem = materials.read(in.data->materials[i], m, use); !problem.empty()) return problem;
        in.out.materials.push_back(std::move(m));
        uses.push_back(use);
    }
    in.out.materials.push_back({});   // for triangles without one
    uses.push_back({});
    texture_roles(in.out);

    // "Required" means: rather not at all than wrongly.
    for (size_t i = 0; i < in.data->extensions_required_count; ++i) {
        const char* extension = in.data->extensions_required[i];
        if (materials.lacking.contains(std::string_view(extension))) return std::format("it needs the glTF extension {} in a way that is not supported", extension);
    }
    return {};
}
