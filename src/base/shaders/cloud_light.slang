// How light gets through clouds: how much cloud lies before a place and behind it, and what that leaves of the sun and of the sky.
// The numbers are fitted to light that wanders by chance through these very clouds (tests/test_cloud_walk.slang makes the walks, tools/sky/cloud_light.py fits).
module cloud_light;
import cloud_shape;

static const float PI = 3.14159265358979;

public float lobe(float g, float c) { return (1 - g * g) / (4 * PI * pow(max(1 + g * g - 2 * g * c, 1e-5), 1.5)); }

// Where a droplet sends light, by the cosine: nearly always almost straight on, but seven times in a hundred back, widely spread. With one lobe alone
// clouds opposite the sun are dull. The mean cosine is that of real droplets, 0.86.
public float droplet(float cosine) { return 0.93 * lobe(0.947, cosine) + 0.07 * lobe(-0.3, cosine); }

// How much cloud lies in one direction: looked for in ALL steps that double, the first one `first` long. The first
// FINE see the heads that shade each other, the rest the domes. All reads of a kind are under way at the same time.
public float cloud_towards<let ALL : int, let FINE : int>(Texture3D<float4> lumps, Texture3D<float4> wisps, SamplerState around, CloudField field, float2 place, float height, float cover, float3 way, float first)
{
    float depth = 0;
    [ForceUnroll]
    for (int k = 0; k < ALL; ++k) {
        const float step = first * float(1 << k), away = 1.5 * step - first;          // to the middle of this step
        const float3 p = float3(place.x, height, place.y) + way * away;
        const Inside i = inside_at(lumps, around, field, p.xz, p.y, cover);
        if (k < FINE) depth += step * cloud_at(wisps, around, field, p.xz, p.y, i, step);
        else depth += step * cloud_rough(field, i, step);
    }
    return depth;
}

// book-begin: others
// What stands between a cloud and the sun further away than a kilometre, up to five: other clouds, above all in the evening. x: share of the light that
// they let pass; y: how much cloud they are. Their share, and not only their thickness: light finds a gap or it does not, and
// the mean of a gap and of a cloud would be a cloud.
public float2 others_before(Texture3D<float4> lumps, SamplerState around, CloudField field, float2 place, float height, float3 way)
{
    float open = 1, depth = 0, away = 1.2;
    [ForceUnroll]
    for (int k = 0; k < 4; ++k) {
        const float3 p = float3(place.x, height, place.y) + way * away;
        const Inside i = inside_at(lumps, around, field, p.xz, p.y, cloud_cover(lumps, around, field, p.xz));
        const float there = i.up > field.layer.y ? 0 : saturate(i.s / 0.3 + 0.5);
        open *= 1 - there;
        depth += there * min(0.5 * away, 1) * 2 * field.layer.w;
        away *= 1.5;
    }
    return float2(open, depth);
}
// book-end: others

// book-begin: many-times
// Light in a cloud is scattered dozens of times. Three kinds of it: light that came straight from the sun and was turned once; light that was turned a few times and
// still knows roughly where it came from; and light that has forgotten it and wanders. Of that there is the more, the closer the side the sun shines on is, compared
// with the way out on the other side: it falls off in a straight line through the cloud, and not as a power.
// before, behind: how much cloud lies towards the sun and away from it, within a kilometre; others: see above.
float wandered(float before, float behind) { return (0.0353 * behind + 0.592) / (0.0353 * (before + behind) + 2 * 0.592); }
public float light_through(float before, float behind, float2 others, float cosine, float steep, float amount)
{
    const float straight = exp(-before) * droplet(cosine), turned = 0.841 * exp(-0.135 * before) * lerp(1 / (4 * PI), lobe(0.826, cosine), 0.737);
    // Out at the sides of a single cloud some of it gets lost. A closed cover has no sides.
    const float lit = wandered(before, behind) * (1 - exp(-0.134 * (before + behind))) * exp(-0.0118 * (1 - amount) * before);
    const float shaded = wandered(before + others.y, behind) * lerp(0.314, 1, amount);
    return others.x * (straight + turned) + 2.801 / (4 * PI) * steep * lerp(shaded, lit, others.x);
}
// Of the angle at which sunlight falls onto the clouds, from its sine: a low sun throws less onto them.
public float steepness(float sine) { return pow(max(abs(sine), 0.03), 0.378); }
// book-end: many-times

// Light from above wanders in from one side and light from below from the other, and they share the cloud between them. The share of what comes from above;
// the rest is that from below. over, under: how much cloud lies there.
public float share_from_above(float over, float under) { return (0.733 + 0.0559 * under) / (2 * 0.733 + 0.0559 * (over + under)); }
