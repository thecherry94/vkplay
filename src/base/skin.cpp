#include "base/skin.h"

#include "base/model_data.h"
#include "base/vertex_pack.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <numeric>

JointMatrix joint_matrix(const glm::mat4& world, const glm::mat4& inverse_bind)
{
    const glm::mat4 rows = glm::transpose(world * inverse_bind);
    return {{rows[0], rows[1], rows[2]}};
}

bool joint_usable(const JointMatrix& m)
{
    constexpr float kMost = 1e6f;
    for (const glm::vec4& row : m.rows) {
        for (int i = 0; i < 4; ++i) {
            if (!(std::abs(row[i]) <= kMost)) return false;   // NaN too
        }
    }
    return true;
}

// book-begin: weights
bool skin_weights(const float joints[4], const float weights[4], SkinWeights& out)
{
    out = {};
    double sum = 0;
    bool plain = true;
    for (int i = 0; i < 4; ++i) {
        plain = plain && weights[i] >= 0.0f && std::isfinite(weights[i]);
        sum += weights[i];
    }
    if (!plain || !(sum > 1e-6)) {
        out.weights[0] = 65535;
        return false;
    }
    // Rounded down, and what is missing goes to the heaviest: a sum of
    // anything but 1 would pull the vertex towards the origin.
    int left = 65535, heaviest = 0;
    for (int i = 0; i < 4; ++i) {
        out.weights[i] = static_cast<uint16_t>(weights[i] / sum * 65535.0);
        // A joint without weight may be any number in a file. It must not be read.
        out.joints[i] = out.weights[i] > 0 ? static_cast<uint16_t>(std::clamp(joints[i], 0.0f, 65535.0f)) : uint16_t{0};
        left -= out.weights[i];
        if (weights[i] > weights[heaviest]) heaviest = i;
    }
    out.weights[heaviest] = static_cast<uint16_t>(out.weights[heaviest] + left);
    out.joints[heaviest] = static_cast<uint16_t>(std::clamp(joints[heaviest], 0.0f, 65535.0f));
    return true;
}
// book-end: weights

// book-begin: skin-vertex
ModelVertex skin_vertex(const ModelVertex& rest, const SkinWeights& w, std::span<const JointMatrix> joints, float side)
{
    glm::vec4 rows[3] = {};
    for (int i = 0; i < 4; ++i) {
        const JointMatrix& m = joints[w.joints[i]];
        for (int row = 0; row < 3; ++row) rows[row] += static_cast<float>(w.weights[i]) / 65535.0f * m.rows[row];
    }
    const glm::vec3 x(rows[0]), y(rows[1]), z(rows[2]);
    const auto turned = [&](const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, glm::vec3 v) { return glm::vec3(glm::dot(a, v), glm::dot(b, v), glm::dot(c, v)); };
    const auto unit = [](glm::vec3 v, glm::vec3 otherwise) {
        const float length = glm::length(v);
        return length > 1e-18f ? v / length : otherwise;
    };
    ModelVertex v = rest;
    v.position = turned(x, y, z, rest.position) + glm::vec3(rows[0].w, rows[1].w, rows[2].w);
    // Normals need the inverse transpose; the cofactors are that times the
    // determinant, whose sign `side` takes away again.
    v.normal = unit(turned(glm::cross(y, z), glm::cross(z, x), glm::cross(x, y), rest.normal) * side, rest.normal);
    v.tangent = glm::vec4(unit(turned(x, y, z, glm::vec3(rest.tangent)), glm::vec3(rest.tangent)), rest.tangent.w * side);
    return v;
}
// book-end: skin-vertex

float skin_side(std::span<const JointMatrix> joints)
{
    int mirrored = 0;
    for (const JointMatrix& m : joints) {
        const glm::vec3 x(m.rows[0]), y(m.rows[1]), z(m.rows[2]);
        const float determinant = glm::dot(x, glm::cross(y, z));
        mirrored += determinant < 0.0f ? 1 : determinant > 0.0f ? -1 : 0;
    }
    return mirrored > 0 ? -1.0f : 1.0f;
}

float skin_scale(std::span<const JointMatrix> joints)
{
    float most = 0.0f;
    for (const JointMatrix& m : joints) {
        for (int axis = 0; axis < 3; ++axis) most = std::max(most, glm::length(glm::vec3(m.rows[0][axis], m.rows[1][axis], m.rows[2][axis])));
    }
    return most;
}

// ---- For the GPU --------------------------------------------------------------

std::vector<uint32_t> skin_pack(const ModelData& data)
{
    std::vector<uint32_t> words(data.rest.size() * kRestWords);
    for (size_t i = 0; i < data.rest.size(); ++i) {
        uint32_t* to = &words[i * kRestWords];
        std::memcpy(to, &data.rest[i].position, kPositionBytes);
        pack_directions(data.rest[i], to + 3);
        const SkinWeights& w = data.weights[i];
        for (int k = 0; k < 2; ++k) {
            to[5 + k] = w.joints[2 * k] | static_cast<uint32_t>(w.joints[2 * k + 1]) << 16;
            to[7 + k] = w.weights[2 * k] | static_cast<uint32_t>(w.weights[2 * k + 1]) << 16;
        }
    }
    return words;
}

std::vector<SkinJob> skin_jobs(const ModelData& data, const PackedVertices& packed)
{
    std::vector<uint32_t> first_joint;
    uint32_t joints = 0;
    for (const SkinData& skin : data.skins) {
        first_joint.push_back(joints);
        joints += static_cast<uint32_t>(skin.joints.size());
    }
    std::vector<SkinJob> jobs;
    for (const SkinnedPart& part : data.skinned) {
        const Primitive& p = data.primitives[part.primitive];
        const PackedPart& at = packed.parts[part.primitive];
        jobs.push_back({
            .count = p.vertex_count,
            .first_rest = part.first_rest,
            .first_vertex = p.first_vertex,
            .first_attribute = at.first_attribute,
            .attribute_words = at.attribute_words(),
            .first_joint = first_joint[part.skin],
            .joint_count = static_cast<uint32_t>(data.skins[part.skin].joints.size()),
            .side = part.side,
        });
    }
    return jobs;
}

// book-begin: skin-problem
std::string skin_problem(const ModelData& data, const PackedVertices& packed, std::span<const uint32_t> rest, std::span<const SkinJob> jobs,
                         uint32_t joint_count, uint32_t most_groups)
{
    if (jobs.size() != data.skinned.size()) return "a deformed part is missing";
    // Deformed objects are the last instances, in the same order: whoever draws
    // them finds the ways by that.
    if (data.skinned.size() > data.moving_instances || data.moving_instances > data.instances.size()) return "more parts are deformed than can move";
    for (size_t n = 0; n < data.skinned.size(); ++n) {
        if (data.instances[data.instances.size() - data.skinned.size() + n].primitive != data.skinned[n].primitive) return "deformed parts are out of order";
    }
    if (rest.size() != data.rest.size() * kRestWords || data.weights.size() != data.rest.size()) return "undeformed vertices are missing";
    std::vector<bool> taken(data.primitives.size());
    uint64_t next = 0;
    for (size_t n = 0; n < jobs.size(); ++n) {
        const SkinJob& j = jobs[n];
        const auto bad = [&](const char* what) { return std::format("deformed part {}: {}", n, what); };
        const uint32_t primitive = data.skinned[n].primitive;
        if (primitive >= data.primitives.size() || primitive >= packed.parts.size()) return bad("a part of a mesh that does not exist");
        // vertices_problem has followed the places of every part, and that no
        // two overlap. So it is enough that a job writes a whole part, its own,
        // and that no other job has it.
        const Primitive& p = data.primitives[primitive];
        const PackedPart& at = packed.parts[primitive];
        if (taken[primitive]) return bad("two jobs write the same vertices");
        taken[primitive] = true;
        if (j.count != p.vertex_count || j.first_vertex != p.first_vertex || j.first_attribute != at.first_attribute ||
            j.attribute_words != at.attribute_words()) {
            return bad("it would write into other vertices");
        }
        if (j.count == 0 || (uint64_t(j.count) + kSkinGroup - 1) / kSkinGroup > most_groups) return bad("nothing to do, or too much for one dispatch");
        if (j.first_rest != next) return bad("its undeformed vertices are those of another");     // they also place the ways
        next += j.count;
        if (next > data.rest.size()) return bad("undeformed vertices outside their buffer");
        if (j.joint_count == 0 || uint64_t(j.first_joint) + j.joint_count > joint_count) return bad("joints outside their buffer");
        if (j.side != 1.0f && j.side != -1.0f) return bad("a side that is none");
        for (uint32_t i = 0; i < j.count; ++i) {
            const uint32_t* w = &rest[size_t(j.first_rest + i) * kRestWords + 5];
            for (const uint32_t joint : {w[0] & 0xffff, w[0] >> 16, w[1] & 0xffff, w[1] >> 16}) {
                if (joint >= j.joint_count) return bad("a vertex hangs on a joint that does not exist");
            }
        }
    }
    // Written and read by nobody else: a still part must not lie among them, nor
    // may two of them overlap. In the order of their places, it is enough to
    // look at neighbours, and at the one that has reached furthest so far.
    std::vector<uint32_t> order(data.primitives.size());
    std::iota(order.begin(), order.end(), 0u);
    std::sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) { return data.primitives[a].first_vertex < data.primitives[b].first_vertex; });
    uint64_t still_end = 0, bent_end = 0;       // how far each kind has reached
    for (const uint32_t i : order) {
        const Primitive& p = data.primitives[i];
        if (p.vertex_count == 0) continue;
        if (p.first_vertex < bent_end || (taken[i] && p.first_vertex < still_end)) return "vertices that do not deform would be written";
        uint64_t& end = taken[i] ? bent_end : still_end;
        end = std::max(end, uint64_t(p.first_vertex) + p.vertex_count);
    }
    return {};
}
// book-end: skin-problem
