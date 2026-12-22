#include "ray_scene.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace {

constexpr int kBins = 16;
constexpr uint32_t kLeafSize = 4;

float half_area(glm::vec3 size)
{
    return size.x * size.y + size.y * size.z + size.z * size.x;
}

struct Builder {
    RayScene& scene;
    std::vector<glm::vec3> lo, hi, centre;
    std::vector<uint32_t> order;

    void split(uint32_t index, uint32_t first, uint32_t count, int depth);
};

// Splits where the sum of (surface area x triangles) of the halves is
// smallest, tried at the borders of 16 slices along each axis.
void Builder::split(uint32_t index, uint32_t first, uint32_t count, int depth)
{
    glm::vec3 node_lo(1e30f), node_hi(-1e30f), c_lo(1e30f), c_hi(-1e30f);
    for (uint32_t i = first; i < first + count; ++i) {
        node_lo = glm::min(node_lo, lo[order[i]]);
        node_hi = glm::max(node_hi, hi[order[i]]);
        c_lo = glm::min(c_lo, centre[order[i]]);
        c_hi = glm::max(c_hi, centre[order[i]]);
    }
    // A little larger, so that rounding cannot hide a flat box.
    const glm::vec3 pad = glm::max(glm::abs(node_lo), glm::abs(node_hi)) * 1e-6f + 1e-7f;
    scene.nodes[index] = {node_lo - pad, node_hi + pad, first, count};
    if (count <= kLeafSize || depth > 60) return;

    float best = half_area(node_hi - node_lo) * static_cast<float>(count);
    int best_axis = -1, best_bin = 0;
    const auto bin_of = [&](uint32_t t, int axis) {
        const float x = (centre[t][axis] - c_lo[axis]) / (c_hi[axis] - c_lo[axis]);
        return std::min(static_cast<int>(x * kBins), kBins - 1);
    };
    for (int axis = 0; axis < 3; ++axis) {
        if (!(c_hi[axis] - c_lo[axis] > 1e-7f)) continue;
        glm::vec3 bin_lo[kBins], bin_hi[kBins];
        uint32_t bin_count[kBins] = {};
        std::fill_n(bin_lo, kBins, glm::vec3(1e30f));
        std::fill_n(bin_hi, kBins, glm::vec3(-1e30f));
        for (uint32_t i = first; i < first + count; ++i) {
            const int b = bin_of(order[i], axis);
            bin_lo[b] = glm::min(bin_lo[b], lo[order[i]]);
            bin_hi[b] = glm::max(bin_hi[b], hi[order[i]]);
            ++bin_count[b];
        }
        float right_cost[kBins] = {};
        glm::vec3 l(1e30f), h(-1e30f);
        uint32_t n = 0;
        for (int b = kBins - 1; b > 0; --b) {
            l = glm::min(l, bin_lo[b]);
            h = glm::max(h, bin_hi[b]);
            n += bin_count[b];
            right_cost[b] = n ? half_area(h - l) * static_cast<float>(n) : 0;
        }
        l = glm::vec3(1e30f), h = glm::vec3(-1e30f), n = 0;
        for (int b = 0; b + 1 < kBins; ++b) {
            l = glm::min(l, bin_lo[b]);
            h = glm::max(h, bin_hi[b]);
            n += bin_count[b];
            if (n == 0 || n == count) continue;
            const float cost = half_area(h - l) * static_cast<float>(n) + right_cost[b + 1];
            if (cost < best) best = cost, best_axis = axis, best_bin = b;
        }
    }
    if (best_axis < 0) return;
    const auto middle = std::partition(order.begin() + first, order.begin() + first + count,
                                       [&](uint32_t t) { return bin_of(t, best_axis) <= best_bin; });
    const uint32_t left = static_cast<uint32_t>(middle - order.begin()) - first;
    const uint32_t child = static_cast<uint32_t>(scene.nodes.size());
    scene.nodes.resize(child + 2);
    scene.nodes[index].first = child;
    scene.nodes[index].count = 0;
    split(child, first, left, depth + 1);
    split(child + 1, first + left, count - left, depth + 1);
}

bool hit_triangle(const RayTriangle& t, glm::vec3 o, glm::vec3 d, float t_min, float t_max, RayHit& hit)
{
    const glm::vec3 p = glm::cross(d, t.e2);
    const float det = glm::dot(t.e1, p);
    if (det == 0.0f) return false;
    const float inv = 1.0f / det;
    const glm::vec3 s = o - t.a;
    const float u = glm::dot(s, p) * inv;
    if (!(u >= 0.0f && u <= 1.0f)) return false;
    const glm::vec3 q = glm::cross(s, t.e1);
    const float v = glm::dot(d, q) * inv;
    if (!(v >= 0.0f && u + v <= 1.0f)) return false;
    const float at = glm::dot(t.e2, q) * inv;
    if (!(at > t_min && at < t_max)) return false;
    hit.t = at, hit.u = u, hit.v = v, hit.front = (det > 0.0f) != t.mirrored, hit.found = true;
    return true;
}

bool solid_at(const RayScene& scene, const RayTriangle& t, const RayHit& hit, bool skip_backs)
{
    const ModelData& m = *scene.model;
    const Primitive& part = m.primitives[m.instances[t.instance].primitive];
    const MaterialData& material = m.materials[part.material];
    if (skip_backs && !hit.front && !material.double_sided) return false;
    if (!material.alpha_mask) return true;
    float alpha = material.base_color.a;
    if (material.tex_base_color >= 0) {
        const ModelVertex* v[3];
        for (int i = 0; i < 3; ++i) v[i] = &m.vertices[part.first_vertex + m.indices[t.first_index + i]];
        const float w = 1.0f - hit.u - hit.v;
        alpha *= sample_texture(m.textures[material.tex_base_color], w * v[0]->u + hit.u * v[1]->u + hit.v * v[2]->u,
                                w * v[0]->v + hit.u * v[1]->v + hit.v * v[2]->v)
                     .a;
    }
    return alpha >= material.alpha_cutoff;
}

// Calls found(hit) for hits nearer than t_max; it returns the new t_max.
template <typename Found>
void walk(const RayScene& scene, glm::vec3 o, glm::vec3 d, float t_min, float t_max, bool skip_backs, Found&& found)
{
    if (scene.triangles.empty()) return;
    const glm::vec3 inv = 1.0f / d;
    const auto enter = [&](const RayScene::Node& n) {
        const glm::vec3 a = (n.min - o) * inv, b = (n.max - o) * inv;
        // std::min and max keep the first argument when the other is NaN (0 x infinity).
        float in = t_min, out = t_max;
        for (int k = 0; k < 3; ++k) {
            in = std::max(in, std::min(a[k], b[k]));
            out = std::min(out, std::max(a[k], b[k]));
        }
        return in <= out ? in : 1e30f;
    };
    uint32_t stack[128];
    int top = 0;
    if (enter(scene.nodes[0]) < 1e30f) stack[top++] = 0;
    while (top > 0) {
        const RayScene::Node& node = scene.nodes[stack[--top]];
        if (node.count > 0) {
            if (enter(node) >= 1e30f) continue;   // something nearer was found meanwhile
            for (uint32_t i = node.first; i < node.first + node.count; ++i) {
                RayHit hit;
                if (!hit_triangle(scene.triangles[i], o, d, t_min, t_max, hit)) continue;
                if (!solid_at(scene, scene.triangles[i], hit, skip_backs)) continue;
                hit.triangle = i;
                t_max = found(hit);
            }
            continue;
        }
        const float a = enter(scene.nodes[node.first]), b = enter(scene.nodes[node.first + 1]);
        const uint32_t first_nearer = a <= b ? 0u : 1u;
        if (std::max(a, b) < 1e30f) stack[top++] = node.first + 1 - first_nearer;
        if (std::min(a, b) < 1e30f) stack[top++] = node.first + first_nearer;
    }
}

}   // namespace

void pose_model(ModelData& model, double seconds)
{
    if (model.animation.nodes.empty()) return;
    std::vector<NodePose> poses;
    std::vector<glm::mat4> worlds;
    animation_worlds(model.animation, seconds, poses, worlds);
    for (const NodeData& node : model.nodes) {
        if (node.moving == kNoNode || node.skin != kNoSkin) continue;
        for (uint32_t i = 0; i < model.meshes[node.mesh].primitive_count; ++i) model.instances[node.first_instance + i].world = worlds[node.moving];
    }
    for (const SkinnedPart& part : model.skinned) {
        const SkinData& skin = model.skins[part.skin];
        std::vector<JointMatrix> joints;
        for (size_t j = 0; j < skin.joints.size(); ++j) joints.push_back(joint_matrix(worlds[skin.joints[j]], skin.inverse_bind[j]));
        const Primitive& p = model.primitives[part.primitive];
        for (uint32_t v = 0; v < p.vertex_count; ++v) model.vertices[p.first_vertex + v] = skin_vertex(model.rest[part.first_rest + v], model.weights[part.first_rest + v], joints, part.side);
    }
}

RayScene ray_scene_build(const ModelData& model, uint32_t first, uint32_t end)
{
    RayScene scene;
    scene.model = &model;
    for (uint32_t i = first; i < std::min(end, static_cast<uint32_t>(model.instances.size())); ++i) {
        const Instance& instance = model.instances[i];
        const Primitive& part = model.primitives[instance.primitive];
        // Mirroring turns the winding around; the front must stay the front.
        const bool mirrored = glm::determinant(glm::mat3(instance.world)) < 0.0f;
        for (uint32_t k = 0; k + 2 < part.index_count; k += 3) {
            glm::vec3 p[3];
            for (uint32_t c = 0; c < 3; ++c) {
                const uint32_t index = model.indices[part.first_index + k + c];
                p[c] = glm::vec3(instance.world * glm::vec4(model.vertices[part.first_vertex + index].position, 1.0f));
            }
            scene.triangles.push_back({p[0], p[1] - p[0], p[2] - p[0], i, part.first_index + k, mirrored});
        }
    }
    const uint32_t count = static_cast<uint32_t>(scene.triangles.size());
    if (count == 0) return scene;
    Builder b{scene, {}, {}, {}, {}};
    for (const RayTriangle& t : scene.triangles) {
        const glm::vec3 p1 = t.a + t.e1, p2 = t.a + t.e2;
        b.lo.push_back(glm::min(t.a, glm::min(p1, p2)));
        b.hi.push_back(glm::max(t.a, glm::max(p1, p2)));
        b.centre.push_back((b.lo.back() + b.hi.back()) * 0.5f);
    }
    b.order.resize(count);
    std::iota(b.order.begin(), b.order.end(), 0u);
    scene.nodes.reserve(count);
    scene.nodes.resize(1);
    b.split(0, 0, count, 0);
    std::vector<RayTriangle> sorted;
    sorted.reserve(count);
    for (uint32_t t : b.order) sorted.push_back(scene.triangles[t]);
    scene.triangles = std::move(sorted);
    return scene;
}

RayHit ray_nearest(const RayScene& scene, glm::vec3 origin, glm::vec3 direction, float t_min, float t_max, bool skip_backs)
{
    RayHit best;
    walk(scene, origin, direction, t_min, t_max, skip_backs, [&](const RayHit& hit) {
        best = hit;
        return hit.t;
    });
    return best;
}

bool ray_is_blocked(const RayScene& scene, glm::vec3 origin, glm::vec3 direction, float t_min, float t_max)
{
    bool blocked = false;
    walk(scene, origin, direction, t_min, t_max, false, [&](const RayHit&) {
        blocked = true;
        return -1e30f;   // nothing is nearer than that: the search ends
    });
    return blocked;
}

void ray_all(const RayScene& scene, glm::vec3 origin, glm::vec3 direction, float t_min, float t_max, std::vector<RayHit>& out)
{
    out.clear();
    walk(scene, origin, direction, t_min, t_max, false, [&](const RayHit& hit) {
        out.push_back(hit);
        return t_max;
    });
}

glm::vec4 sample_texture(const TextureData& texture, float u, float v)
{
    const auto wrap = [](int i, int n, SamplerDesc::Wrap mode) {
        if (mode == SamplerDesc::Wrap::Clamp) return std::clamp(i, 0, n - 1);
        const int m = mode == SamplerDesc::Wrap::Mirror ? 2 * n : n;
        i = (i % m + m) % m;
        return i < n ? i : 2 * n - 1 - i;
    };
    const int w = static_cast<int>(texture.width), h = static_cast<int>(texture.height);
    const float x = u * static_cast<float>(w) - 0.5f, y = v * static_cast<float>(h) - 0.5f;
    const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(x0), fy = y - static_cast<float>(y0);
    glm::vec4 sum(0.0f);
    for (int j = 0; j < 2; ++j) {
        for (int i = 0; i < 2; ++i) {
            const int px = wrap(x0 + i, w, texture.sampler.u), py = wrap(y0 + j, h, texture.sampler.v);
            const uint8_t* c = &texture.rgba[(static_cast<size_t>(py) * w + px) * 4];
            sum += glm::vec4(c[0], c[1], c[2], c[3]) * ((i ? fx : 1 - fx) * (j ? fy : 1 - fy) / 255.0f);
        }
    }
    return sum;
}
