// How rough a small round thing looks. A pixel that covers an eye from one lid to the other sees lamps in many directions at once. A path per pixel
// and frame finds one of them now and then, and then with all its strength: a flash in an eye. So a smooth thing is taken to be as rough as its normal
// turns within the pixel. Then every frame shows the mean of what is mirrored there, a small and steady light.
//
// After Kaplanyan and others 2016, "Filtering Distributions of Normals for Shading Antialiasing", and Tokuyoshi and Kaplanyan 2019, "Improved Geometric
// Specular Antialiasing", whose two numbers these are. Two things are different here. They take the turning from the pixels beside this one, we from the
// corners of the triangle. And they add up the turning in both directions; we take the smaller one. That is right for a ball. A pipe turns in one
// direction only and stays as it is: a lamp in it is a line along the whole pipe, which some pixel finds in every frame, and chrome lives by such lines.
module spread;

static const float kSoftSpot = 0.159155;    // 1 / (2 pi): the variance of a pixel, taken for a round spot with soft edges
static const float kMost = 0.18;            // of alpha squared: more than that is no highlight any more
static const float kFlat = 1e-7;            // what rounding makes of a flat thing

// book-begin: spread
// n_x, n_y: how much the normal changes to the next pixel right, and down. Of alpha squared: so much is added. Nothing for what is flat or bent one way only.
public float spread_added(float3 n_x, float3 n_y)
{
    // Of the ellipse of normals that a round pixel sees, the shorter half axis, squared: the area of both, divided by the longer one.
    const float a = dot(n_x, n_x), b = dot(n_x, n_y), c = dot(n_y, n_y), longer = 0.5 * (a + c + sqrt((a - c) * (a - c) + 4 * b * b));
    const float3 area = cross(n_x, n_y);
    return min(2 * kSoftSpot * dot(area, area) / max(longer, 1e-20), kMost) - kFlat;
}
// Where nothing is added it stays as it is, to the last bit.
public float spread_by(float roughness, float added)
{
    if (!(added > 0)) return roughness;
    const float alpha = roughness * roughness;
    return min(sqrt(sqrt(alpha * alpha + added)), 1);
}
public float spread_roughness(float roughness, float3 n_x, float3 n_y) { return spread_by(roughness, spread_added(n_x, n_y)); }
// book-end: spread
