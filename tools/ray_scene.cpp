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
    std::vector<RayScene::Node>& nodes;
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
    nodes[index] = {node_lo - pad, node_hi + pad, first, count};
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
    const uint32_t child = static_cast<uint32_t>(nodes.size());
    nodes.resize(child + 2);
    nodes[index].first = child;
    nodes[index].count = 0;
    split(child, first, left, depth + 1);
    split(child + 1, first + left, count - left, depth + 1);
}

// Sorts triangles into a tree at the end of `nodes`, whose leaves count from the start of `triangles`; returns its root.
uint32_t plant_tree(std::vector<RayTriangle>& triangles, size_t from, std::vector<RayScene::Node>& nodes)
{
    Builder b{nodes, {}, {}, {}, {}};
    const uint32_t count = static_cast<uint32_t>(triangles.size() - from), root = static_cast<uint32_t>(nodes.size());
    if (count == 0) return root;
    for (size_t i = from; i < triangles.size(); ++i) {
        const RayTriangle& t = triangles[i];
        const glm::vec3 p1 = t.a + t.e1, p2 = t.a + t.e2;
        b.lo.push_back(glm::min(t.a, glm::min(p1, p2)));
        b.hi.push_back(glm::max(t.a, glm::max(p1, p2)));
        b.centre.push_back((b.lo.back() + b.hi.back()) * 0.5f);
    }
    b.order.resize(count);
    std::iota(b.order.begin(), b.order.end(), 0u);
    nodes.resize(root + 1);
    b.split(root, 0, count, 0);
    const std::vector<RayTriangle> was(triangles.begin() + static_cast<ptrdiff_t>(from), triangles.end());
    for (uint32_t i = 0; i < count; ++i) triangles[from + i] = was[b.order[i]];
    for (size_t n = root; n < nodes.size(); ++n) if (nodes[n].count > 0) nodes[n].first += static_cast<uint32_t>(from);
    return root;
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

// Walks a tree from its root, nearest boxes first. leaf(node) looks at what is in one and returns the new t_max.
template <typename Leaf>
void walk_tree(const std::vector<RayScene::Node>& nodes, uint32_t root, glm::vec3 o, glm::vec3 d, float t_min, float& t_max, Leaf&& leaf)
{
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
    if (enter(nodes[root]) < 1e30f) stack[top++] = root;
    while (top > 0) {
        const RayScene::Node& node = nodes[stack[--top]];
        if (node.count > 0) {
            if (enter(node) < 1e30f) t_max = leaf(node);      // else something nearer was found meanwhile
            continue;
        }
        const float a = enter(nodes[node.first]), b = enter(nodes[node.first + 1]);
        const uint32_t first_nearer = a <= b ? 0u : 1u;
        if (std::max(a, b) < 1e30f) stack[top++] = node.first + 1 - first_nearer;
        if (std::min(a, b) < 1e30f) stack[top++] = node.first + first_nearer;
    }
}

// Calls found(hit) for hits nearer than t_max; it returns the new t_max.
template <typename Found>
void walk(const RayScene& scene, glm::vec3 o, glm::vec3 d, float t_min, float t_max, bool skip_backs, Found&& found)
{
    const auto look = [&](const std::vector<RayTriangle>& triangles, const RayScene::Node& node, glm::vec3 from, glm::vec3 along, uint32_t placed) {
        for (uint32_t i = node.first; i < node.first + node.count; ++i) {
            RayHit hit;
            RayTriangle t = triangles[i];
            if (placed) t.instance = scene.places[placed - 1].instance;
            if (!hit_triangle(t, from, along, t_min, t_max, hit)) continue;
            if (!solid_at(scene, t, hit, skip_backs)) continue;
            hit.triangle = i;
            hit.placed = placed;
            t_max = found(hit);
        }
        return t_max;
    };
    if (!scene.triangles.empty()) walk_tree(scene.nodes, 0, o, d, t_min, t_max, [&](const RayScene::Node& node) { return look(scene.triangles, node, o, d, 0); });
    if (scene.places.empty()) return;
    walk_tree(scene.place_nodes, 0, o, d, t_min, t_max, [&](const RayScene::Node& node) {
        for (uint32_t p = node.first; p < node.first + node.count; ++p) {
            // Not made as long as one again, the direction leaves every distance as it is in the world.
            const RayScene::KeptPlace& place = scene.places[p];
            const glm::vec3 from(place.to_part * glm::vec4(o, 1)), along(place.to_part * glm::vec4(d, 0));
            walk_tree(scene.kept_nodes, place.root, from, along, t_min, t_max, [&](const RayScene::Node& n) { return look(scene.kept, n, from, along, p + 1); });
        }
        return t_max;
    });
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

uint64_t placed_triangles(const ModelData& model)
{
    uint64_t all = 0;
    for (const Instance& i : model.instances) all += model.primitives[i.primitive].index_count / 3;
    return all;
}

RayScene ray_scene_build(const ModelData& model, uint32_t first, uint32_t end, bool keep)
{
    RayScene scene;
    scene.model = &model;
    end = std::min(end, static_cast<uint32_t>(model.instances.size()));
    std::vector<uint32_t> times(model.primitives.size(), 0), roots(model.primitives.size(), UINT32_MAX);
    if (keep) for (uint32_t i = first; i < end; ++i) ++times[model.instances[i].primitive];
    const auto add = [&](std::vector<RayTriangle>& to, const Primitive& part, const glm::mat4& world, uint32_t instance, bool mirrored) {
        for (uint32_t k = 0; k + 2 < part.index_count; k += 3) {
            glm::vec3 p[3];
            for (uint32_t c = 0; c < 3; ++c) {
                const uint32_t index = model.indices[part.first_index + k + c];
                p[c] = glm::vec3(world * glm::vec4(model.vertices[part.first_vertex + index].position, 1.0f));
            }
            to.push_back({p[0], p[1] - p[0], p[2] - p[0], instance, part.first_index + k, mirrored});
        }
    };
    std::vector<RayTriangle> boxes;                     // of the places: a triangle from corner to corner has the same box
    for (uint32_t i = first; i < end; ++i) {
        const Instance& instance = model.instances[i];
        const Primitive& part = model.primitives[instance.primitive];
        // Mirroring turns the winding around; the front must stay the front.
        const bool mirrored = glm::determinant(glm::mat3(instance.world)) < 0.0f;
        if (times[instance.primitive] < 2) {
            add(scene.triangles, part, instance.world, i, mirrored);
            continue;
        }
        if (part.index_count < 3) continue;
        uint32_t& root = roots[instance.primitive];
        if (root == UINT32_MAX) {
            const size_t from = scene.kept.size();
            add(scene.kept, part, glm::mat4(1), 0, false);
            root = plant_tree(scene.kept, from, scene.kept_nodes);
        }
        glm::vec3 lo(1e30f), hi(-1e30f);
        for (int c = 0; c < 8; ++c) {
            const glm::vec3 corner(instance.world * glm::vec4(c & 1 ? part.max.x : part.min.x, c & 2 ? part.max.y : part.min.y, c & 4 ? part.max.z : part.min.z, 1));
            lo = glm::min(lo, corner), hi = glm::max(hi, corner);
        }
        boxes.push_back({lo, hi - lo, glm::vec3(0), i, root, false});
    }
    plant_tree(scene.triangles, 0, scene.nodes);
    plant_tree(boxes, 0, scene.place_nodes);
    for (const RayTriangle& box : boxes) scene.places.push_back({glm::inverse(model.instances[box.instance].world), box.instance, box.first_index});
    return scene;
}

RayTriangle ray_triangle(const RayScene& scene, const RayHit& hit)
{
    if (hit.placed == 0) return scene.triangles[hit.triangle];
    RayTriangle t = scene.kept[hit.triangle];
    t.instance = scene.places[hit.placed - 1].instance;
    const glm::mat4& world = scene.model->instances[t.instance].world;
    t.mirrored = glm::determinant(glm::mat3(world)) < 0.0f;
    t.a = glm::vec3(world * glm::vec4(t.a, 1)), t.e1 = glm::vec3(world * glm::vec4(t.e1, 0)), t.e2 = glm::vec3(world * glm::vec4(t.e2, 0));
    return t;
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
