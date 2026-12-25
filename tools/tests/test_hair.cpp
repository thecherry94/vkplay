// Finding hair in a photograph of a head (people/hair.h). The heads are made here: a ball whose picture is unrolled like the label of a bottle, with skin, an ear, a
// neck in the shade, hair that is dark, blond or black, and a beard. Skin is as grainy as in a photograph.
#include "../paint.h"
#include "../people/hair.h"

#include <cmath>
#include <cstdio>
#include <random>
#include <string>

using glm::vec2, glm::vec3;

static int g_failures = 0;
static void expect(bool right, const std::string& what)
{
    std::printf("%s %s\n", right ? "  ok" : "FAIL", what.c_str());
    g_failures += !right;
}

constexpr uint32_t kSide = 1024;            // as the pictures of the library, once they are halved
constexpr vec3 kEyes(0, 1.65f, -0.09f);

// u: around, 0.5 is ahead; v: from the crown down to the neck. A skull is 20 cm wide, and below it the neck goes straight down.
static vec3 on_head(vec2 uv)
{
    const float around = (uv.x - 0.5f) * 6.2832f, down = uv.y * 0.36f;
    const float angle = std::min(down / 0.10f, 2.3f), wide = 0.10f * std::sin(angle);
    return {wide * std::sin(around), 1.66f + 0.10f * std::cos(angle) - std::max(down - 0.23f, 0.0f), -wide * std::cos(around)};
}
enum class Region { Face, Scalp, Neck, Chin, Ear };
static Region region(vec3 at)
{
    const vec3 from = at - kEyes;
    if (std::abs(at.x) > 0.092f && std::abs(from.y) < 0.025f) return Region::Ear;
    if (from.y > 0.05f || (at.z > 0.02f && from.y > -0.055f)) return Region::Scalp;
    if (from.y < -0.075f) return at.z < -0.03f && from.y > -0.10f ? Region::Chin : Region::Neck;
    return Region::Face;
}

struct Head {
    const char* name;
    vec3 skin, hair;                   // linear
    float grain;                       // of the skin, as a share of its brightness
    bool beard, woman;
};
static MeshData ball()
{
    MeshData mesh;
    constexpr uint32_t n = 48;
    for (uint32_t y = 0; y <= n; ++y) for (uint32_t x = 0; x <= n; ++x) {
        const vec2 uv(static_cast<float>(x) / n, 0.02f + 0.96f * static_cast<float>(y) / n);
        Vertex v{};
        v.position = on_head(uv), v.normal = glm::normalize(v.position - vec3(0, 1.62f, 0) + vec3(0, 1e-4f, 0)), v.uv = uv;
        mesh.vertices.push_back(v);
    }
    for (uint32_t y = 0; y < n; ++y) for (uint32_t x = 0; x < n; ++x) {
        const uint32_t a = y * (n + 1) + x;
        for (const uint32_t i : {a, a + n + 1, a + 1, a + 1, a + n + 1, a + n + 2}) mesh.indices.push_back(i);
    }
    return mesh;
}
static PersonPicture photograph(const Head& head, const std::vector<Spot>& spots)
{
    PersonPicture p{kSide, kSide, std::vector<uint8_t>(size_t{kSide} * kSide * 4, 255)};
    std::mt19937 dice(5);
    const auto any = [&] { return static_cast<float>(dice() >> 8) / 16777216.0f * 2 - 1; };
    for (uint32_t y = 0; y < kSide; ++y) for (uint32_t x = 0; x < kSide; ++x) {
        const size_t i = size_t{y} * kSide + x;
        vec3 c(0);
        if (spots[i].at.y >= 0) {
            const Region where = region(spots[i].at);
            const bool hair = where == Region::Scalp || (where == Region::Chin && head.beard);
            // Strands are three pixels wide, and some of them lie in the shade of others.
            const float strand = std::sin(static_cast<float>(x) * 1.05f + 2 * noise3(vec3(x, y, 0) * 0.02f, 3)) + 0.4f * any();
            c = hair ? head.hair * std::exp(0.45f * strand) : head.skin * (1 + head.grain * 1.7f * any()) * (where == Region::Neck ? 0.28f : 1.0f);
            if (where == Region::Ear) c *= 0.8f + 0.3f * std::sin(static_cast<float>(y) * 0.12f);
        }
        for (int k = 0; k < 3; ++k) p.rgba[4 * i + static_cast<size_t>(k)] = byte(to_srgb(c[k]));
    }
    return p;
}

// The share of each region that is taken for hair. Within 25 pixels of a border, a centimetre and a half, nothing is asked: there it may go over gently.
struct Found {
    float face = 0, scalp = 0, neck = 0, chin = 0;
};
static Found look(const Head& head, uint32_t mistake = 0)
{
    const std::vector<Spot> spots = spots_of(ball(), kSide, kSide);
    const std::vector<float> hair = hair_in(photograph(head, spots), spots, kEyes, head.woman, mistake);
    float sum[5] = {}, count[5] = {};
    constexpr size_t kBorder = 25;
    const auto inner = [&](size_t i) {
        const size_t x = i % kSide, y = i / kSide;
        if (x < kBorder || y < kBorder || x >= kSide - kBorder || y >= kSide - kBorder) return false;
        for (const size_t n : {i, i - kBorder, i + kBorder, i - kBorder * kSide, i + kBorder * kSide}) if (spots[n].at.y < 0 || region(spots[n].at) != region(spots[i].at)) return false;
        return true;
    };
    for (size_t i = 0; i < spots.size(); ++i) if (inner(i)) sum[static_cast<int>(region(spots[i].at))] += hair[i], ++count[static_cast<int>(region(spots[i].at))];
    const auto share = [&](Region p) { return sum[static_cast<int>(p)] / std::max(count[static_cast<int>(p)], 1.0f); };
    return {share(Region::Face), share(Region::Scalp), share(Region::Neck), share(Region::Chin)};
}

int main()
{
    const vec3 fair(0.55f, 0.36f, 0.26f), dark(0.11f, 0.065f, 0.045f);
    const Head heads[] = {{"brown hair", fair, {0.05f, 0.03f, 0.015f}, 0.03f, false, true}, {"blond hair", fair, {0.55f, 0.40f, 0.20f}, 0.03f, false, true},
                          {"a grey beard", fair, {0.35f, 0.33f, 0.30f}, 0.03f, true, false}, {"dark skin", dark, {0.015f, 0.012f, 0.009f}, 0.12f, false, false}};
    for (const Head& head : heads) {
        const Found f = look(head);
        char text[200];
        std::snprintf(text, sizeof text, "%s: found on %.0f %% of the scalp, %.0f of the chin, %.0f of the face, %.0f of a neck in the shade", head.name, 100.0 * f.scalp, 100.0 * f.chin, 100.0 * f.face, 100.0 * f.neck);
        expect(f.scalp > 0.85f && f.face < 0.08f && f.neck < 0.08f && (head.beard ? f.chin > 0.6f : f.chin < 0.15f), text);
    }
    expect(look(heads[0], kBreakShadowsAreHair).neck > 0.3f, "627: a shadow is taken for hair");
    expect(look(heads[3], kBreakSameGrain).neck > 0.3f, "628: grainy dark skin is taken for hair");
    // No face in the picture: no hair.
    const std::vector<Spot> nothing(64);
    expect(hair_in({8, 8, std::vector<uint8_t>(256)}, nothing, kEyes, false) == std::vector<float>(64, 0.0f), "a picture of nobody");
    std::printf("%d failures\n", g_failures);
    return g_failures ? 1 : 0;
}
