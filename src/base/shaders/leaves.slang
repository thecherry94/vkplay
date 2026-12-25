// Leaves that light goes through, and things without a skin that mirrors (Leaf and `finish` in pbr.slang): how a picture and a path come to know of them.
// The files say it with KHR_materials_diffuse_transmission and KHR_materials_specular (leaf_from in base/gltf_materials.cpp).
module leaves;

import pbr;
import scene_data;

// Deliberate mistakes (--set break=N).
static const uint kLeafOpaque = 536,        // no light goes through
                  kLeafUntinted = 537,      // what does has the colour of what comes back
                  kBareMirrors = 538;       // what is bare has a skin after all
public static const uint kLeafSunBefore = 539;     // the sun behind a leaf does not count
static const uint kBareForgotten = 630;            // where nothing but bare things is marked, the mark is not read

// book-begin: leaf-mark
// The G-buffer keeps no more of them than the number of their material. It stands where other surfaces have a 1 and clear bodies more
// than that (kClearMark in clear.slang): in the fourth number of the light that a surface sends out by itself. Ask only where a surface is:
// elsewhere that image holds anything, and a wrong number would lead to a wrong address.
public float leaf_mark(uint material) { return -1 - float(material); }
public Leaf leaf_at(float mark, StoredMaterial* materials, inout Surface s, uint mistake)
{
    if (!(mark < 0)) return { 0, float3(1) };
    const Material m = load_material(materials + uint(-1 - mark));
    s.finish = m.finish;
    return leaf_or_wrong(m.leaf, s, mistake);
}
// Where there are no leaves, only bare things have such a number, and nobody needs to look it up.
public uint finish_at(float mark, uint mistake) { return mark < 0 && mistake != kBareForgotten ? kBare : kSkin; }
// book-end: leaf-mark

public Leaf leaf_or_wrong(Leaf leaf, inout Surface s, uint mistake)
{
    if (mistake == kLeafOpaque) leaf.share = 0;
    if (mistake == kLeafUntinted) leaf.tint = 1;
    if (mistake == kBareMirrors) s.finish = kSkin;
    return leaf;
}
