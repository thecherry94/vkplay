// The panes on the way of light, without a ray that looks for them: base/panes.h
// makes a short list of them, and the way is held against each by arithmetic.
// (With a ray, as the eye looks for them: panes_between in raytrace.slang.)
module pane_sheets;

import glass;
import raytrace;
import scene_data;

// Must match PaneSheets in base/panes.h, which says what the numbers are.
public static const uint MOST_SHEETS = 16;
public struct PaneSheet { public float4 across, up, off, picture, edges; };
public struct PaneSheets {
    public uint4 count;
    public PaneSheet sheets[MOST_SHEETS];
    public float4 share[MOST_SHEETS / 4];
};

public struct PanesPassed {
    // What the glass of all panes on its way leaves of the light. That is all for
    // light from everywhere: what a pane keeps out of the sky's light, it throws
    // back of the light on this side. Whoever does not follow that takes it to be
    // just as bright.
    public float3 tints;
    public float clear;         // of light from one place, also this share: the rest is thrown back
};

// book-begin: panes-passed
// The way from `origin` to `end` times the ray. A pane is flat, so the ray meets
// its plane once, and two dot products say whether that is inside the sheet.
// Every ray asks this and nearly none passes a pane, but 32 of them wait for each
// other. So first all sheets without any branch, and only then what the few
// panes on the way do. The list is a uniform buffer, which a GPU keeps close by:
// behind an address, reading it takes longer than the arithmetic.
public PanesPassed panes_passed(SceneRef scene, ConstantBuffer<PaneSheets> panes, float3 origin, float3 ray, float end, uint mistake)
{
    const float4 from = float4(origin, 1);
    const uint count = min(panes.count.x, MOST_SHEETS);
    uint passed = 0;            // one bit for each
    for (uint i = 0; i < count; ++i) {
        const PaneSheet s = panes.sheets[i];
        const float t = -dot(s.off, from) / dot(s.off.xyz, ray);
        const float4 at = float4(origin + t * ray, 1);
        const float x = dot(s.across, at), y = dot(s.up, at);
        const float most = max(max(x, y), s.picture.w * (x + y));
        passed |= t > 0 && t < end && min(x, y) >= 0 && most <= 1 ? 1u << i : 0;
    }
    PanesPassed all = {float3(1), 1};
    while (passed != 0) {
        const uint number = firstbitlow(passed);
        const PaneSheet s = panes.sheets[number];
        const float share = panes.share[number / 4][number % 4];
        passed &= passed - 1;
        const float towards = dot(s.off.xyz, ray);
        const float4 at = float4(origin - dot(s.off, from) / towards * ray, 1);
        const float x = dot(s.across, at), y = dot(s.up, at);
        const float4 picture = s.picture, edges = s.edges;
        const Material m = load_material(scene.materials + uint(picture.z));
        const float3 tint = m.base_color.rgb * sample_finest(m.textures.x, picture.xy + x * edges.xy + y * edges.zw).rgb;
        const Pane pane = pane_shares(abs(towards) / length(ray), -m.emissive_metallic.a, tint, mistake);
        all.tints *= pane.tint * share + (1 - share);
        all.clear *= mistake == kPassesAll ? 1 : 1 - pane.mirrors * share;
    }
    return all;
}
// book-end: panes-passed
