// Where the image stands that a surface shows of something else: what the
// denoiser and the guides of Ray Reconstruction both have to know to find it
// again in the previous picture.
module mirror_image;

import gbuffer;
import pbr;

// book-begin: curvature
// How fast the surface turns away, per metre, along the line on which its
// pixel moves: 1 / radius for a ball, 0 for a floor, negative for a hollow.
// Read a few pixels apart, so that a normal map does not count as a shape.
public float curvature_along(int2 pixel, float2 motion, ViewRays view)
{
    const float far = length(motion);
    if (!(far > 0.01)) return 0;
    const int2 step = int2(round(motion / far * 3));
    if (any(pixel - step < 0) || any(pixel - step >= int2(view.size.xy)) || any(pixel + step < 0) || any(pixel + step >= int2(view.size.xy))) return 0;
    const GSurface a = load_surface(uint2(pixel - step), view), b = load_surface(uint2(pixel + step), view);
    if (!a.exists || !b.exists) return 0;
    const float3 along = b.position - a.position;
    return dot(b.surface.n - a.surface.n, along) / max(dot(along, along), 1e-8);
}
// book-end: curvature

// How much of the way to the mirror's image light of this roughness goes. Rough
// surfaces blur the mirrored picture until it sticks to them.
public float image_share(float roughness)
{
    const float smooth = 1 - ggx_alpha(roughness);
    return smooth * (sqrt(smooth) + ggx_alpha(roughness));
}
