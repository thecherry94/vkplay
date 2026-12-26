// The fourth number of the light image (hdr), as long as it holds nothing but the light that surfaces send out by themselves: what kind of
// surface a pixel shows. Written while the G-buffer is filled, read by whoever lights it, and by nobody else in no other way than here. Ask only
// where a surface is: elsewhere the image holds anything, and a wrong number would lead to a wrong address. Once the light is put together, the
// same number says how much of the surface is seen through fog and steam.
module surface_mark;

// book-begin: surface-mark
//    1           kOrdinary   most surfaces
//    0.5         kCoarse     one of a coarse mesh; how far the smooth surface lies above the triangle has still to be found out (find_rise.slang)
//    0 to 0.49   kRisen      that has been done: so many metres
//   -1 - n       kSkinless   a leaf, or something bare (leaves.slang), of material n
//    2 + n       kClearBody  solid glass or water (clear.slang) of material n; half a unit more: behind a window pane
// Half a float keeps whole numbers up to 2048, so materials with such numbers come first (gltf_materials.cpp).
public static const uint kOrdinary = 0, kCoarse = 1, kRisen = 2, kSkinless = 3, kClearBody = 4;
public struct SurfaceMark {
    public uint kind;
    public uint material;       // kSkinless, kClearBody
    public float rise;          // kRisen, metres
    public bool behind_window;  // kClearBody
};
static const float kHighestRise = 0.49, kWaiting = 0.5, kFirstClear = 2, kWindow = 0.5;

public float write_mark(uint kind, uint material = 0, float rise = 0, bool behind_window = false)
{
    if (kind == kCoarse) return kWaiting;
    if (kind == kRisen) return clamp(rise, 0, kHighestRise);
    if (kind == kSkinless) return -1 - float(material);
    if (kind == kClearBody) return kFirstClear + float(material) + (behind_window ? kWindow : 0);
    return 1;
}
public SurfaceMark read_mark(float number)
{
    SurfaceMark m = {kOrdinary, 0, 0, false};
    if (number >= kFirstClear) {
        m.kind = kClearBody;
        m.material = uint(number - kFirstClear);
        m.behind_window = frac(number) > 0;
    } else if (number < 0) {
        m.kind = kSkinless;
        m.material = uint(-1 - number);
    } else if (number < kWaiting) {
        m.kind = kRisen;
        m.rise = number;
    } else if (number < 1) {
        m.kind = kCoarse;
    }
    return m;
}
// book-end: surface-mark
