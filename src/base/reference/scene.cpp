#include "base/reference/scene.h"

#include "base/roundness.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace ref {

namespace {

// ---- Textures ---------------------------------------------------------------

int wrapped(int i, int size, SamplerDesc::Wrap wrap)
{
    if (wrap == SamplerDesc::Wrap::Clamp) return std::clamp(i, 0, size - 1);
    const int period = wrap == SamplerDesc::Wrap::Mirror ? 2 * size : size;
    i = (i % period + period) % period;
    return i < size ? i : period - 1 - i;
}

double from_srgb(double v)
{
    return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
}

glm::dvec4 texel(const TextureData& t, int x, int y)
{
    const size_t at = (size_t(wrapped(y, int(t.height), t.sampler.v)) * t.width + size_t(wrapped(x, int(t.width), t.sampler.u))) * 4;
    const uint8_t* p = t.rgba.data() + at;
    glm::dvec4 v = glm::dvec4(p[0], p[1], p[2], p[3]) / 255.0;
    if (t.srgb) v = {from_srgb(v.r), from_srgb(v.g), from_srgb(v.b), v.a};
    return v;
}

// The finest level, as rays see it. Texel centres are at halves.
glm::dvec4 sample(const Scene& scene, int texture, dvec2 uv)
{
    if (texture < 0) return glm::dvec4(1.0);
    const TextureData& t = scene.textures[size_t(texture)];
    const double x = uv.x * t.width, y = uv.y * t.height;
    if (t.sampler.nearest) return texel(t, int(std::floor(x)), int(std::floor(y)));
    const double fx = std::floor(x - 0.5), fy = std::floor(y - 0.5);
    const int ix = int(fx), iy = int(fy);
    return glm::mix(glm::mix(texel(t, ix, iy), texel(t, ix + 1, iy), x - 0.5 - fx),
                    glm::mix(texel(t, ix, iy + 1), texel(t, ix + 1, iy + 1), x - 0.5 - fx), y - 0.5 - fy);
}

// ---- The tree ----------------------------------------------------------------

void bounds_of(const Triangle& t, dvec3& lo, dvec3& hi)
{
    for (const Corner& c : t.corners) {
        lo = glm::min(lo, c.position);
        hi = glm::max(hi, c.position);
    }
}

// Halves the list at the median along the longest side until few are left.
void build(Scene& scene, uint32_t node, uint32_t first, uint32_t count)
{
    constexpr double kFar = std::numeric_limits<double>::max();
    dvec3 lo(kFar), hi(-kFar);
    for (uint32_t i = first; i < first + count; ++i) bounds_of(scene.triangles[i], lo, hi);
    scene.nodes[node] = {lo, hi, first, count};
    if (count <= 4) return;

    const dvec3 size = hi - lo;
    const int axis = size.x >= size.y && size.x >= size.z ? 0 : size.y >= size.z ? 1 : 2;
    const auto middle = [axis](const Triangle& t) {
        return t.corners[0].position[axis] + t.corners[1].position[axis] + t.corners[2].position[axis];
    };
    const auto begin = scene.triangles.begin() + first;
    std::nth_element(begin, begin + count / 2, begin + count,
                     [&](const Triangle& a, const Triangle& b) { return middle(a) < middle(b); });
    const uint32_t children = uint32_t(scene.nodes.size());
    scene.nodes.resize(scene.nodes.size() + 2);
    scene.nodes[node].first = children;
    scene.nodes[node].count = 0;
    build(scene, children, first, count / 2);
    build(scene, children + 1, first + count / 2, count - count / 2);
}

struct Ray {
    dvec3 origin, direction, inverse;
    double t_min;
};

Ray make_ray(dvec3 origin, dvec3 direction)
{
    // Doubles know a point in a scene of some metres to 1e-15 m. A start
    // 1e-9 m away is far above that and far below anything one could see.
    const dvec3 a = glm::abs(origin);
    return {origin, direction, 1.0 / direction, 1e-9 * (1.0 + std::max({a.x, a.y, a.z}))};
}

bool meets_box(const Ray& ray, const Node& node, double t_max)
{
    double from = 0.0, to = t_max;
    for (int i = 0; i < 3; ++i) {
        double a = (node.lo[i] - ray.origin[i]) * ray.inverse[i], b = (node.hi[i] - ray.origin[i]) * ray.inverse[i];
        if (a > b) std::swap(a, b);
        // Flat boxes and rays along an axis give 0 * infinity: NaN fails
        // both comparisons, and the box stays in the running.
        if (a > from) from = a;
        if (b < to) to = b;
    }
    return from <= to * (1.0 + 1e-12) + 1e-12;
}

// Moeller and Trumbore 1997: solve origin + t direction = a + b e1 + c e2.
bool meets_triangle(const Scene& scene, const Ray& ray, uint32_t index, double t_max, bool backs, const SceneRules& rules, Hit& hit)
{
    const Triangle& t = scene.triangles[index];
    const dvec3 e1 = t.corners[1].position - t.corners[0].position, e2 = t.corners[2].position - t.corners[0].position;
    const dvec3 p = glm::cross(ray.direction, e2);
    const double det = glm::dot(e1, p);
    if (det == 0.0) return false;
    const dvec3 s = ray.origin - t.corners[0].position;
    const double b = glm::dot(s, p) / det;
    if (!(b >= 0.0 && b <= 1.0)) return false;
    const dvec3 q = glm::cross(s, e1);
    const double c = glm::dot(ray.direction, q) / det;
    if (!(c >= 0.0 && b + c <= 1.0)) return false;
    const double distance = glm::dot(e2, q) / det;
    if (!(distance > ray.t_min && distance < t_max)) return false;

    const MaterialData& m = scene.materials[t.material];
    if (!backs && !m.double_sided && glm::dot(t.normal, ray.direction) > 0.0) return false;
    if (m.alpha_mask && !rules.holes_filled) {
        const dvec2 uv = (1.0 - b - c) * t.corners[0].uv + b * t.corners[1].uv + c * t.corners[2].uv;
        if (m.base_color.a * sample(scene, m.tex_base_color, uv).a < m.alpha_cutoff) return false;
    }
    hit = {distance, index, b, c};
    return true;
}

template <bool kAny>
Hit search(const Scene& scene, const Ray& ray, bool backs, const SceneRules& rules)
{
    Hit best;
    double t_max = std::numeric_limits<double>::infinity();
    uint32_t stack[64];
    int depth = 0;
    stack[depth++] = 0;
    while (depth > 0) {
        const Node& node = scene.nodes[stack[--depth]];
        if (!meets_box(ray, node, t_max)) continue;
        if (node.count == 0) {   // the tree is balanced: 32 levels at most
            stack[depth++] = node.first;
            stack[depth++] = node.first + 1;
            continue;
        }
        for (uint32_t i = node.first; i < node.first + node.count; ++i) {
            if (meets_triangle(scene, ray, i, t_max, backs, rules, best)) {
                if (kAny) return best;
                t_max = best.t;
            }
        }
    }
    return best;
}

}   // namespace

void scene_from_model(const ModelData& model, Scene& out)
{
    out = {};
    out.materials = model.materials;
    out.textures = model.textures;
    for (const Instance& instance : model.instances) {
        const Primitive& p = model.primitives[instance.primitive];
        const glm::dmat4 world(instance.world);
        const glm::dmat3 linear(world);
        const double det = glm::determinant(linear);
        if (det == 0.0) continue;   // squashed flat
        const glm::dmat3 normal = glm::transpose(glm::inverse(linear));
        const bool coarse = is_coarse(model, instance);
        for (uint32_t i = 0; i + 2 < p.index_count; i += 3) {
            Triangle t;
            t.material = p.material;
            t.coarse = coarse;
            for (uint32_t k = 0; k < 3; ++k) {
                const ModelVertex& v = model.vertices[p.first_vertex + model.indices[p.first_index + i + k]];
                // glTF 2.0: the bitangent is the cross product of normal and
                // tangent, times w; that is, of both in the world. (A mirror
                // must mirror it too, and that a cross product does not do.)
                const auto unit = [](const dvec3& a) { return a / std::max(glm::length(a), 1e-150); };   // 0 where an object is flat
                const dvec3 n = unit(normal * dvec3(v.normal)), tangent = unit(linear * dvec3(v.tangent));
                const double side = det < 0.0 ? -v.tangent.w : v.tangent.w;
                t.corners[k] = {dvec3(world * glm::dvec4(dvec3(v.position), 1.0)), n, tangent, side * glm::cross(n, tangent), dvec2(v.u, v.v)};
            }
            const dvec3 n = glm::cross(t.corners[1].position - t.corners[0].position, t.corners[2].position - t.corners[0].position);
            const double area = glm::length(n);
            if (area == 0.0) continue;
            // Mirroring turns the winding round; the front stays the front.
            t.normal = n / (det < 0.0 ? -area : area);
            out.triangles.push_back(t);
        }
    }
    out.nodes.resize(1);
    build(out, 0, 0, uint32_t(out.triangles.size()));
}

bool scene_from_file(const std::filesystem::path& file, Scene& out)
{
    ModelData model;
    if (!model_load(file, model)) return false;
    scene_from_model(model, out);
    return true;
}

Hit closest_hit(const Scene& scene, dvec3 origin, dvec3 direction, bool backs, const SceneRules& rules)
{
    return search<false>(scene, make_ray(origin, direction), backs, rules);
}

Hit closest_hit_slow(const Scene& scene, dvec3 origin, dvec3 direction, bool backs, const SceneRules& rules)
{
    const Ray ray = make_ray(origin, direction);
    Hit best;
    double t_max = std::numeric_limits<double>::infinity();
    for (uint32_t i = 0; i < scene.triangles.size(); ++i) {
        if (meets_triangle(scene, ray, i, t_max, backs, rules, best)) t_max = best.t;
    }
    return best;
}

dvec3 light_through(const Scene& scene, dvec3 origin, dvec3 direction, const SceneRules& rules)
{
    // One thing after the other. No scene here has more than a few panes in a row.
    dvec3 share(1.0);
    for (int panes = 0; panes < 64; ++panes) {
        const Hit hit = closest_hit(scene, origin, direction, true, rules);
        if (hit.triangle == kNothing) return share;
        if (scene.materials[scene.triangles[hit.triangle].material].pane == 0.0f || rules.panes_block) return dvec3(0.0);
        const SurfacePoint p = surface_at(scene, hit, origin, direction, rules);
        share *= (1.0 - pane_mirrors(glm::dot(p.plane_normal, direction), p.pane, rules.one_face)) * p.surface.base;
        origin = p.position;
    }
    return dvec3(0.0);
}

// book-begin: sun-start
bool sun_start(const Scene& scene, const Hit& hit, const SurfacePoint& p, dvec3 to_sun, const SceneRules& rules, dvec3& start)
{
    const Triangle& t = scene.triangles[hit.triangle];
    const double height = glm::dot(p.plane_normal, to_sun);
    start = p.position;
    if (t.coarse && !rules.nothing_round && height > -std::sqrt(0.5) && height < 0.5) {
        dvec3 corners[3], normals[3], sum(0.0);
        for (int i = 0; i < 3; ++i) corners[i] = t.corners[i].position - p.position, sum += t.corners[i].normal;
        for (int i = 0; i < 3; ++i) normals[i] = glm::dot(sum, p.plane_normal) < 0.0 ? -t.corners[i].normal : t.corners[i].normal;
        const double rise = round_rise(corners, normals, p.plane_normal);
        if (rise > kLeastRise) {
            start += p.plane_normal * round_rise_towards(rise, height);
            return true;
        }
    }
    return height > 0.0;
}
// book-end: sun-start

// book-begin: surface
SurfacePoint surface_at(const Scene& scene, const Hit& hit, dvec3 origin, dvec3 direction, const SceneRules& rules)
{
    const Triangle& t = scene.triangles[hit.triangle];
    const MaterialData& m = scene.materials[t.material];
    const double a = 1.0 - hit.b - hit.c;
    const auto blend = [&](auto Corner::* member) {
        return a * t.corners[0].*member + hit.b * t.corners[1].*member + hit.c * t.corners[2].*member;
    };
    const dvec2 uv = blend(&Corner::uv);

    SurfacePoint p;
    p.position = origin + hit.t * direction;
    p.plane_normal = t.normal;
    p.surface.base = dvec3(m.base_color) * dvec3(sample(scene, m.tex_base_color, uv));
    if (rules.colour_squared) p.surface.base *= p.surface.base;
    const glm::dvec4 metal_rough = sample(scene, m.tex_metal_rough, uv);
    p.surface.metallic = std::clamp(m.metallic * metal_rough.b, 0.0, 1.0);
    p.surface.roughness = std::clamp(m.roughness * metal_rough.g, 0.0, 1.0);
    p.surface.leaf = double(m.leaf);
    p.surface.leaf_tint = dvec3(m.leaf_tint);
    p.surface.bare = m.bare;
    p.pane = double(m.pane);
    p.clear = double(m.clear);
    p.front = glm::dot(t.normal, direction) <= 0.0;
    p.emission = dvec3(m.emissive) * dvec3(sample(scene, m.tex_emissive, uv));

    dvec3 n = glm::normalize(blend(&Corner::normal));
    if (m.tex_normal >= 0 && !rules.normal_map_ignored) {
        const dvec3 bend = (dvec3(sample(scene, m.tex_normal, uv)) * 2.0 - 1.0) * dvec3(m.normal_scale, m.normal_scale, 1.0);
        n = glm::normalize(glm::normalize(blend(&Corner::tangent)) * bend.x + glm::normalize(blend(&Corner::bitangent)) * bend.y +
                           n * bend.z);
    }
    if (glm::dot(t.normal, direction) > 0.0) {   // seen from behind
        p.plane_normal = -p.plane_normal;
        if (!rules.back_not_flipped) n = -n;
    }
    // Agreed with the renderer: what n mirrors to rises from the triangle by at
    // least h (1 - h) / 4, where h is the height of the viewer, or n is turned
    // towards the triangle's normal until it does. Here by halving the way, 60 times. One
    // that points into the triangle is folded out of it before.
    if (glm::dot(n, p.plane_normal) < 0.0) n = glm::reflect(n, p.plane_normal);
    const auto mirrors_high_enough = [&](dvec3 m) {
        const double viewer = -glm::dot(p.plane_normal, direction);
        return -2.0 * glm::dot(m, direction) * glm::dot(m, p.plane_normal) - viewer >= 0.25 * viewer * (1.0 - viewer);
    };
    if (!mirrors_high_enough(n)) {
        dvec3 good = p.plane_normal, bad = n;
        for (int i = 0; i < 60; ++i) {
            const dvec3 between = good + bad;
            if (glm::dot(between, between) < 1e-24) break;
            const dvec3 middle = glm::normalize(between);
            (mirrors_high_enough(middle) ? good : bad) = middle;
        }
        n = good;
    }
    p.surface.n = n;
    return p;
}
// book-end: surface

}   // namespace ref
