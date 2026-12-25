// What grows where wheels and boots go: low, tough, and never alone. Plantain and clover lie flat, rye grass comes back after every wheel, and from both sides the meadow hangs over.
#include "plants.h"

#include <algorithm>
#include <cmath>

namespace land {

namespace {

vec3 beside(vec3 at, Rng& rng, float reach)
{
    const float a = rng.in(0, 2 * kPi), r = reach * std::sqrt(rng.unit());
    return at + r * vec3(std::cos(a), 0, std::sin(a));
}

void tuft(MeshData& m, Rng& rng, vec3 at, int blades, float reach, float low, float high, float wide, float dry, float towards = -1)
{
    const float tall = rng.in(0.8f, 1.2f);
    for (int i = 0; i < blades; ++i) {
        // Most go where the light is, the others anywhere.
        const float way = towards < 0 || rng.unit() < 0.3f ? -1.0f : std::fmod(towards + rng.in(-1.1f, 1.1f) + 2 * kPi, 2 * kPi);
        blade(m, rng, beside(at, rng, reach), tall * rng.in(low, high), wide * rng.in(0.0026f, 0.0056f), dry, 3, Look::Close, way);
    }
}

// Broad leaves with ribs, pressed to the ground, and one or two spikes.
void plantain(MeshData& m, Rng& rng, vec3 at, float size)
{
    const int leaves = 7 + static_cast<int>(rng.next() % 5);
    const float turned = rng.in(0, 7);
    for (int i = 0; i < leaves; ++i) {
        const float young = static_cast<float>(i) / static_cast<float>(leaves), a = turned + 2.4f * static_cast<float>(i);
        broad_leaf(m, rng, at, a, size * (1 - 0.45f * young) * rng.in(0.85f, 1.15f), size * 0.42f * (1 - 0.3f * young), 0.15f + 0.75f * young, 0.12f + 0.5f * young, 0.55f, 4);
    }
    for (int spikes = static_cast<int>(rng.next() % 3); spikes-- > 0;) {
        const std::vector<vec3> path = stalk(m, rng, at, size * rng.in(1.1f, 1.9f), 0.0022f, Stalk, Look::Close);
        head(m, rng, path, 2, Look::Near);
    }
}

// Three leaflets on a thin stalk, thirty times.
void clover(MeshData& m, Rng& rng, vec3 at, float reach)
{
    for (int i = 0; i < 26; ++i) {
        const vec3 root = beside(at, rng, reach);
        const std::vector<vec3> path = bow(root, rng.in(0, 2 * kPi), rng.in(0.025f, 0.065f), rng.in(0.005f, 0.03f), 0.05f, 2);
        MeshData stem = ribbon(path, std::vector<vec3>(3, vec3(0.7f, 0, 0.7f)), {0.0012f, 0.0011f, 0.0010f}, 0, 0);
        for (Vertex& v : stem.vertices) v.uv = swatch(Stalk, 0.4f);
        append(m, stem);
        const float a = rng.in(0, 7), size = rng.in(0.010f, 0.017f);
        for (int k = 0; k < 3; ++k) broad_leaf(m, rng, path.back(), a + 2.0944f * static_cast<float>(k), size, 0.92f * size, rng.in(0.0f, 0.35f), 0.25f, 0.62f, 2);
    }
    for (int i = static_cast<int>(rng.next() % 4); i-- > 0;) {
        const std::vector<vec3> path = stalk(m, rng, beside(at, rng, reach), rng.in(0.05f, 0.10f), 0.0015f, Stalk, Look::Close);
        ball(m, rng, path.back(), 0.008f, 22, 0.0085f, White);
    }
}

void dandelion(MeshData& m, Rng& rng, vec3 at)
{
    const float turned = rng.in(0, 7), size = rng.in(0.09f, 0.15f);
    for (int i = 0; i < 12; ++i) {
        // Teeth: three lobes one behind the other, narrow between them.
        const float a = turned + 2.4f * static_cast<float>(i) + rng.in(-0.2f, 0.2f), length = size * rng.in(0.7f, 1.1f), rise = rng.in(0.05f, 0.5f);
        broad_leaf(m, rng, at, a, length, 0.17f * length, rise, 0.3f + 0.4f * rise, 0.70f, 4);
        for (const float t : {0.25f, 0.5f, 0.75f}) {
            const vec3 way(std::cos(a), 0, std::sin(a)), there = at + way * (length * t) + vec3(0, length * (rise * t - (0.3f + 0.4f * rise) * t * t - 0.025f * t), 0);      // on the rib, which is folded down
            for (const float s : {-1.0f, 1.0f}) broad_leaf(m, rng, there, a + s * 1.9f, 0.13f * length * (0.7f + t * 0.4f), 0.07f * length, 0.05f, 0.1f, 0.3f, 1);
        }
    }
    for (int i = static_cast<int>(rng.next() % 3); i-- > 0;) stalk(m, rng, at, rng.in(0.10f, 0.22f), 0.0034f, Stalk, Look::Close);     // its seeds have flown
}

void lying(MeshData& m, Rng& rng, vec3 at, float length, float wide, int color)      // a dry stalk or blade on the ground
{
    const float a = rng.in(0, 2 * kPi), bend = rng.in(-0.25f, 0.25f), rolled = rng.in(-0.5f, 0.5f);
    const vec3 way(std::cos(a), 0, std::sin(a)), side(-way.z, 0, way.x);
    std::vector<vec3> path;
    for (int i = 0; i <= 3; ++i) {
        const float t = static_cast<float>(i) / 3;
        path.push_back(at + way * (length * (t - 0.5f)) + side * (bend * length * t * (1 - t) * 2) + vec3(0, 0.003f + rng.in(0, 0.006f), 0));
    }
    MeshData strip = ribbon(path, std::vector<vec3>(4, glm::normalize(side + vec3(0, rolled, 0))), {wide, wide, wide * 0.9f, wide * 0.5f}, 0, 0);
    const vec2 uv = swatch(color, rng.in(0, 1));
    for (Vertex& v : strip.vertices) v.uv = uv;
    append(m, strip);
}

// Last year's leaf: a shell whose rims have come up.
void dead_leaf(MeshData& m, Rng& rng, vec3 at)
{
    const float a = rng.in(0, 2 * kPi), length = rng.in(0.025f, 0.055f), wide = length * rng.in(0.5f, 0.8f), cups = rng.in(0.10f, 0.35f);
    const mat4 stands = frame(at + vec3(0, 0.002f, 0), vec3(std::cos(a), rng.in(-0.1f, 0.25f), std::sin(a)), vec3(rng.in(-0.3f, 0.3f), 1, rng.in(-0.3f, 0.3f)));
    MeshData leaf;
    const auto point = [&](float x, float z, float up) { leaf.vertices.push_back({vec3(stands * glm::vec4((x - 0.5f) * length, up * length, z * wide, 1)), {}, swatch(DeadLeaf, 0.35f + 0.6f * std::abs(z) + 0.3f * x)}); };
    point(0, 0, cups * 0.5f), point(0.5f, 0, 0), point(1, 0, cups);
    for (const float s : {1.0f, -1.0f}) point(0.28f, 0.42f * s, cups * rng.in(0.3f, 1)), point(0.68f, 0.36f * s, cups * rng.in(0.5f, 1.4f));
    leaf.indices = {0, 3, 1, 3, 4, 1, 4, 2, 1, 0, 1, 5, 5, 1, 6, 6, 1, 2};
    flat_normals(leaf);
    append(m, leaf);
}

}   // namespace

MeshData clump(Clump kind, uint64_t seed)
{
    Rng rng(seed * 131 + 700 + static_cast<uint64_t>(kind));
    MeshData m;
    const vec3 middle(0);
    switch (kind) {
        case Clump::Rye:
            tuft(m, rng, middle, 60, 0.075f, 0.05f, 0.17f, 1, 0.14f);
            for (int i = 0; i < 4; ++i) {
                const std::vector<vec3> path = stalk(m, rng, beside(middle, rng, 0.05f), rng.in(0.14f, 0.27f), 0.0016f, rng.unit() < 0.4f ? DryStalk : Stalk, Look::Close);
                head(m, rng, path, 2, Look::Near);
            }
            break;
        case Clump::Turf: tuft(m, rng, middle, 190, 0.17f, 0.025f, 0.080f, 0.95f, 0.18f); break;
        case Clump::Plantain:
            plantain(m, rng, middle, rng.in(0.06f, 0.10f));
            if (rng.unit() < 0.6f) plantain(m, rng, beside(middle, rng, 0.14f), rng.in(0.04f, 0.07f));
            tuft(m, rng, middle, 45, 0.15f, 0.02f, 0.07f, 0.9f, 0.2f);
            break;
        case Clump::Clover: clover(m, rng, middle, 0.13f); break;
        case Clump::Dandelion:
            dandelion(m, rng, middle);
            tuft(m, rng, middle, 45, 0.16f, 0.03f, 0.09f, 0.9f, 0.15f);
            break;
        case Clump::Tall:
            tuft(m, rng, middle, 46, 0.07f, 0.22f, 0.58f, 1.15f, 0.20f);
            for (int i = 0; i < 4; ++i) head(m, rng, stalk(m, rng, beside(middle, rng, 0.07f), rng.in(0.55f, 0.95f), 0.0020f, rng.unit() < 0.3f ? DryStalk : Stalk, Look::Close), i % 3, Look::Close);
            break;
        default:                            // 40 cm along the edge, and towards +X, over the track, there is light
            for (int i = 0; i < 4; ++i) {
                const vec3 at(rng.in(-0.10f, 0.05f), 0, 0.12f * static_cast<float>(i) - 0.18f + rng.in(-0.04f, 0.04f));
                tuft(m, rng, at, 20, 0.035f, 0.10f, 0.34f, 1, 0.18f, 0);
                if (rng.unit() < 0.5f) head(m, rng, stalk(m, rng, at, rng.in(0.28f, 0.50f), 0.0018f, rng.unit() < 0.3f ? DryStalk : Stalk, Look::Close), static_cast<int>(rng.next() % 3), Look::Close);
            }
            for (int i = 0; i < 14; ++i) lying(m, rng, {rng.in(-0.12f, 0.14f), 0, rng.in(-0.2f, 0.2f)}, rng.in(0.05f, 0.16f), 0.0028f, OldStraw);
            break;
    }
    return m;
}

// They lean in the wind and do not tremble: too low for that.
int clump_mesh(Clump kind, uint64_t any)
{
    static std::vector<int> made[static_cast<int>(Clump::Count)];
    std::vector<int>& of = made[static_cast<int>(kind)];
    if (of.empty()) for (uint64_t i = 0; i < (kind == Clump::Beside ? 5u : 3u); ++i) of.push_back(file().mesh("clump", {{"meadow", clump(kind, i)}}));
    return of[any % of.size()];
}

MeshData strewn(uint64_t seed, int straws, int leaves, float radius)
{
    Rng rng(seed * 137 + 5);
    MeshData m;
    for (int i = 0; i < straws; ++i) lying(m, rng, beside({}, rng, radius), rng.in(0.03f, 0.13f), rng.in(0.0016f, 0.0032f), rng.unit() < 0.5f ? DryStalk : OldStraw);
    for (int i = 0; i < leaves; ++i) dead_leaf(m, rng, beside({}, rng, radius));
    return m;
}

}   // namespace land
