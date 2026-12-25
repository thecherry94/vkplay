// Cloth (tools/cloth.h) and joints for it (tools/cloth_joints.h), against what can be calculated by hand.
#include "../cloth.h"
#include "../cloth_joints.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>
#include <string>

using glm::mat4, glm::vec3;

namespace {

int g_failures = 0;
void expect(bool right, const std::string& what)
{
    std::printf("%s %s\n", right ? "  ok" : "FAIL", what.c_str());
    g_failures += !right;
}

// A level sheet from (0, 0, 0), `wide` along x and `long_` along z; the diagonals change sides from square to square.
ClothCut sheet(int nx, int nz, float cell, vec3 corner = vec3(0))
{
    ClothCut cut;
    for (int z = 0; z <= nz; ++z) for (int x = 0; x <= nx; ++x) cut.points.push_back(corner + cell * vec3(x, 0, z));
    for (int z = 0; z < nz; ++z) {
        for (int x = 0; x < nx; ++x) {
            const uint32_t a = static_cast<uint32_t>(z * (nx + 1) + x), b = a + 1, c = a + static_cast<uint32_t>(nx) + 1, d = c + 1;
            if ((x + z) % 2) cut.triangles.push_back({a, c, b}), cut.triangles.push_back({b, c, d});
            else cut.triangles.push_back({a, c, d}), cut.triangles.push_back({a, d, b});
        }
    }
    return cut;
}
vec3 mean(const std::vector<vec3>& points)
{
    vec3 sum(0);
    for (const vec3& p : points) sum += p;
    return sum / static_cast<float>(points.size());
}
const std::vector<Rod> kNothing;
constexpr float kFrame = 1.0f / 30;

// How far the free end of a strip hangs down that is held level at its other end.
float droop(float stiffness, uint32_t mistake = 0, float layers = 0)
{
    constexpr int kHeld = 2, kLong = 10;
    constexpr float kCell = 0.01f;
    ClothCut cut = sheet(kHeld + kLong, 4, kCell);
    if (layers > 0) cut.layers.assign(cut.points.size(), layers);
    Cloth cloth(cut, {.stiffness = stiffness, .steps = 200, .mistake = mistake});
    const std::vector<Rod> nail = {{vec3(0, 10, 0), vec3(0, 10, 0), 0.001f, 0.001f}};
    for (uint32_t i = 0; i < cut.points.size(); ++i) if (cut.points[i].x < (kHeld + 0.5f) * kCell) cloth.pin(i, 0);
    float low = 0;
    for (int f = 0; f < 90; ++f) {
        cloth.go_on(nail, nail, kFrame);
        if (f >= 60) low += cloth.points()[(kHeld + kLong + 1) * 2 + kHeld + kLong].y / 30;   // it still swings a little: the mean of a second
    }
    return -low;
}

// The speed that a sheet lying on level ground takes on when the ground moves under it at 1 m/s.
float taken_along(float grip, uint32_t mistake = 0)
{
    Cloth cloth(sheet(8, 8, 0.02f, {0, 0.004f, 0}), {.grip = grip, .air = 0, .mistake = mistake});
    const auto ground = [](float x) { return std::vector<Rod>{{vec3(x, -50, 0), vec3(x, -50, 0), 50, 50}}; };   // a ball so large that it is flat here
    for (int f = 0; f < 45; ++f) cloth.go_on(ground(static_cast<float>(f) * kFrame), ground(static_cast<float>(f + 1) * kFrame), kFrame);
    const float before = mean(cloth.points()).x;
    cloth.go_on(ground(45 * kFrame), ground(46 * kFrame), kFrame);
    return (mean(cloth.points()).x - before) / kFrame;
}

// Two sheets fall onto a ball, one on the other: the least distance between them, and from the ball.
struct Layers {
    float apart = 1e9f, from_ball = 1e9f;
};
Layers layers(uint32_t mistake = 0)
{
    ClothCut both = sheet(16, 16, 0.015f, {-0.12f, 0.12f, -0.12f}), upper = sheet(16, 16, 0.015f, {-0.115f, 0.16f, -0.117f});
    const uint32_t first = static_cast<uint32_t>(both.points.size());
    both.points.insert(both.points.end(), upper.points.begin(), upper.points.end());
    for (const glm::uvec3 t : upper.triangles) both.triangles.push_back(t + first);
    ClothStuff stuff{.grip = 0.6f, .mistake = mistake};
    Cloth cloth(both, stuff);
    const std::vector<Rod> ball = {{vec3(0), vec3(0), 0.1f, 0.1f}};
    for (int f = 0; f < 25; ++f) cloth.go_on(ball, ball, kFrame);
    Layers l;
    for (uint32_t i = 0; i < first; ++i) for (uint32_t j = first; j < cloth.points().size(); ++j) l.apart = std::min(l.apart, glm::distance(cloth.points()[i], cloth.points()[j]));
    for (const vec3& p : cloth.points()) l.from_ball = std::min(l.from_ball, glm::length(p) - 0.1f);
    return l;
}

// A sheet on a ball that jumps up by `jump` within one frame: how far above the ball the lowest cloth flies afterwards. And how
// much the sheet still trembles two seconds later, in metres a second.
struct Kicked {
    float flies = 0, trembles = 0;
};
Kicked kicked(uint32_t mistake = 0)
{
    Cloth cloth(sheet(16, 16, 0.015f, {-0.12f, 0.106f, -0.12f}), {.grip = 0.6f, .mistake = mistake});
    const auto ball = [](float y) { return std::vector<Rod>{{vec3(0, y, 0), vec3(0, y, 0), 0.1f, 0.1f}}; };
    for (int f = 0; f < 30; ++f) cloth.go_on(ball(0), ball(0), kFrame);
    cloth.go_on(ball(0.03f), ball(0.03f), kFrame);     // it stands 3 cm higher at once: the cloth begins inside
    Kicked k;
    for (int f = 0; f < 240; ++f) {
        cloth.go_on(ball(0.03f), ball(0.03f), kFrame);
        float least = 1e9f;
        for (const vec3& p : cloth.points()) least = std::min(least, glm::length(p - vec3(0, 0.03f, 0)) - 0.1f);
        k.flies = std::max(k.flies, least);
    }
    const std::vector<vec3> before = cloth.points();
    cloth.go_on(ball(0.03f), ball(0.03f), kFrame);
    for (size_t i = 0; i < before.size(); ++i) k.trembles = std::max(k.trembles, glm::distance(before[i], cloth.points()[i]) / kFrame);
    return k;
}

// A sheet falls a metre onto a thin rod and hangs over it: how deep it gets into the rod, at worst.
float into_a_rod()
{
    Cloth cloth(sheet(30, 6, 0.015f, {-0.225f, 1.05f, -0.045f}), {.weight = 1.5f, .grip = 0.8f});
    const std::vector<Rod> rod = {{vec3(0, 0, -0.3f), vec3(0, 0, 0.3f), 0.04f, 0.04f}};
    float deepest = 0;
    for (int f = 0; f < 45; ++f) {
        cloth.go_on(rod, rod, kFrame);
        for (const vec3& p : cloth.points()) deepest = std::max(deepest, 0.04f - std::hypot(p.x, p.y));
    }
    float highest = -1e9f;
    for (const vec3& p : cloth.points()) highest = std::max(highest, p.y);
    return highest > 0.03f ? deepest : 1.0f;            // 1: it is not on the rod any more
}

// A strip hangs over a thin rod for a second and a half. Then the rod is gone, and in free fall nothing pulls at it any more. The angle between its
// halves after fifteen seconds, in degrees: 180 is flat.
float opens_again(float yields, uint32_t mistake = 0)
{
    const int nx = 24;
    Cloth cloth(sheet(nx, 3, 0.01f, {-0.12f, 0.02f, -0.015f}), {.weight = 0.6f, .stiffness = 4e-4f, .grip = 0.8f, .air = 0, .calm = 1, .yields = yields, .mistake = mistake});
    const std::vector<Rod> rod = {{vec3(0, 0, -0.3f), vec3(0, 0, 0.3f), 0.01f, 0.01f}};
    for (int f = 0; f < 45; ++f) cloth.go_on(rod, rod, kFrame);
    for (int f = 0; f < 450; ++f) cloth.go_on(kNothing, kNothing, kFrame);
    const vec3 middle = cloth.points()[nx / 2], a = cloth.points()[nx / 2 - 6] - middle, b = cloth.points()[nx / 2 + 6] - middle;
    return glm::degrees(std::acos(glm::dot(a, b) / (glm::length(a) * glm::length(b))));
}

// How wide a level sheet of 12 cm is that was cut a fifth too large in that direction, once it had time to become so.
float grows(float loose, uint32_t mistake = 0)
{
    ClothCut cut = sheet(12, 4, 0.01f);
    cut.looser.assign(cut.points.size(), glm::mat3(1.2f, 0, 0, 0, 1, 0, 0, 0, 1));
    Cloth cloth(cut, {.air = 0, .mistake = mistake});
    cloth.loosen(loose);
    for (int f = 0; f < 30; ++f) cloth.go_on(kNothing, kNothing, kFrame);
    return glm::distance(cloth.points()[2 * 13], cloth.points()[2 * 13 + 12]);
}

// How far a corner on a leash of 5 cm gets away from a nail, while the sheet falls.
float gets_away(uint32_t mistake = 0)
{
    Cloth cloth(sheet(6, 6, 0.02f), {.mistake = mistake});
    const std::vector<Rod> nail = {{vec3(0), vec3(0), 0.001f, 0.001f}};
    cloth.leash(0, 0, 0.05f);
    float most = 0;
    for (int f = 0; f < 30; ++f) cloth.go_on(nail, nail, kFrame), most = std::max(most, glm::length(cloth.points()[0]));
    return most;
}

// A sheet is sewn to a level rod at one corner, and the rod turns by a quarter within a second: how far that corner is then from where it belongs.
float turns_along(uint32_t mistake = 0)
{
    Cloth cloth(sheet(6, 6, 0.02f), {.mistake = mistake});
    const auto rod = [](float turn) { return std::vector<Rod>{{vec3(0, 0.1f, 0), vec3(0, 0.1f, 0) + 0.03f * vec3(std::sin(turn), 0, std::cos(turn)), 0.001f, 0.001f}}; };
    cloth.pin(6, 0);                   // at (0.12, 0, 0)
    for (int f = 0; f < 30; ++f) cloth.go_on(rod(1.5708f * static_cast<float>(f) / 30), rod(1.5708f * static_cast<float>(f + 1) / 30), kFrame);
    return glm::distance(cloth.points()[6], vec3(0, 0, -0.12f));
}

// A mesh that four known joints have moved: the fit has to find a movement that puts every point where it was.
float found_again(uint32_t mistake = 0)
{
    const std::vector<vec3> rest = sheet(24, 6, 0.02f).points;
    Moments moments;
    for (int k = 0; k < 12; ++k) {
        const float t = static_cast<float>(k) / 12 * 6.2832f;
        std::vector<mat4> joints;
        for (int j = 0; j < 4; ++j) {
            const vec3 at(0.06f + 0.12f * static_cast<float>(j), 0, 0.06f);
            joints.push_back(glm::translate(mat4(1), at + 0.05f * vec3(std::sin(t), std::cos(t + static_cast<float>(j)), std::sin(2 * t))) * glm::mat4_cast(glm::angleAxis(0.7f * std::sin(t + 1.3f * static_cast<float>(j)), glm::normalize(vec3(0.3f, 0.2f, 1)))) * glm::translate(mat4(1), -at));
        }
        std::vector<vec3>& points = moments.emplace_back();
        for (const vec3& p : rest) {
            const float along = std::clamp((p.x - 0.06f) / 0.12f, 0.0f, 2.999f), part = along - std::floor(along);
            Hold h{glm::ivec4(static_cast<int>(along), static_cast<int>(along) + 1, 0, 0), glm::vec4(1 - part, part, 0, 0)};
            points.push_back(held(h, joints, p));
        }
    }
    const JointFit fit = fit_joints(rest, moments, 8, 25, mistake);
    // Told which joints, it finds the same weights again.
    Moments again(moments.size());
    std::vector<std::vector<int>> from;
    for (const Hold& h : fit.holds) { std::vector<int>& some = from.emplace_back(); for (int k = 0; k < 4; ++k) if (h.weights[k] > 0) some.push_back(h.joints[k]); }
    for (size_t k = 0; k < moments.size(); ++k) for (size_t i = 0; i < rest.size(); ++i) again[k].push_back(held(fit.holds[i], fit.joints[k], rest[i]));
    const std::vector<Hold> same = hold_to(rest, again, fit.joints, from);
    for (size_t k = 0; k < moments.size(); ++k) for (size_t i = 0; i < rest.size(); ++i) if (glm::distance(held(same[i], fit.joints[k], rest[i]), again[k][i]) > 1e-4f) return 1e9f;
    for (const Hold& h : fit.holds) if (std::abs(h.weights.x + h.weights.y + h.weights.z + h.weights.w - 1) > 1e-5f || std::min({h.weights.x, h.weights.y, h.weights.z, h.weights.w}) < 0) return 1e9f;
    return fit.off;
}

}   // namespace

int main()
{
    {
        Cloth cloth(sheet(6, 6, 0.02f), {.air = 0});
        for (int f = 0; f < 15; ++f) cloth.go_on(kNothing, kNothing, kFrame);
        const float fallen = -mean(cloth.points()).y, right = 0.5f * 9.81f * 0.25f;
        expect(std::abs(fallen - right) < 0.003f, std::format("half a second of free fall: {:.4f} m, calculated {:.4f}", fallen, right));
    }
    {
        // Level cloth falls until the air carries it: weight * g = air / 2 * v^2.
        Cloth cloth(sheet(6, 6, 0.02f), {});
        for (int f = 0; f < 60; ++f) cloth.go_on(kNothing, kNothing, kFrame);
        const float before = mean(cloth.points()).y;
        cloth.go_on(kNothing, kNothing, kFrame);
        const float speed = (before - mean(cloth.points()).y) / kFrame, right = std::sqrt(2 * 0.35f * 9.81f / 1.2f);
        expect(std::abs(speed / right - 1) < 0.03f, std::format("in the air it falls at {:.3f} m/s, calculated {:.3f}", speed, right));
    }
    {
        // A strip 10 cm long, bent little: weight * g * length^4 / (8 * stiffness).
        const float right = 0.35f * 9.81f * 1e-4f / (8 * 8e-3f), hangs = droop(8e-3f), wrong = droop(8e-3f, 321);
        expect(std::abs(hangs / right - 1) < 0.15f, std::format("a strip hangs down by {:.2f} mm, calculated {:.2f}", 1000 * hangs, 1000 * right));
        expect(std::abs(wrong / right - 1) > 0.3f, std::format("stiffness counted twice (321): {:.2f} mm", 1000 * wrong));
        const float layered = droop(4e-3f, 0, 2);
        expect(std::abs(layered - hangs) < 1e-5f, std::format("half as stiff, but double: {:.2f} mm", 1000 * layered));
        expect(droop(1e-4f) > 0.05f, "a raincoat's cloth bends far down");
    }
    {
        const float along = taken_along(0.35f), slippery = taken_along(0), wrong = taken_along(0.35f, 322);
        // Without friction it slides back: after 1.5 m it lies on the slope of the ball. The mean slope pulls for 1.5 s.
        const float slides = -9.81f * 1.5f * 1.5f / (2 * 50);
        expect(std::abs(along - 1) < 0.02f && std::abs(slippery - slides) < 0.03f, std::format("ground that moves at 1 m/s takes cloth along at {:.3f}; without friction {:.3f}, calculated {:.3f}", along, slippery, slides));
        expect(std::abs(wrong) < 0.5f, std::format("a body whose movement is forgotten (322): {:.3f}", wrong));
    }
    {
        const Layers l = layers(), wrong = layers(323);
        expect(l.apart > 0.007f && l.from_ball > 0.003f, std::format("two layers on a ball: {:.1f} mm apart, {:.1f} mm off the ball", 1000 * l.apart, 1000 * l.from_ball));
        expect(wrong.apart < 0.005f, std::format("layers that do not feel each other (323): {:.1f} mm apart", 1000 * wrong.apart));
    }
    {
        const Kicked k = kicked(), wrong = kicked(327);
        expect(k.flies < 0.010f && k.trembles < 0.012f, std::format("pushed out of a ball it stays on it ({:.1f} mm above) and comes to rest ({:.1f} mm/s)", 1000 * k.flies, 1000 * k.trembles));
        expect(wrong.flies > 0.03f, std::format("a push that becomes speed (327): it flies {:.0f} mm high", 1000 * wrong.flies));
    }
    {
        const float deep = into_a_rod();
        expect(deep < 0.003f, std::format("heavy cloth that falls onto a thin rod gets {:.1f} mm into it", 1000 * deep));
    }
    {
        const float flat = opens_again(0), creased = opens_again(25), wrong = opens_again(25, 631);
        expect(flat > 165, std::format("cloth that hung over a rod is flat again in free fall: {:.0f} degrees", flat));
        expect(creased < flat - 25, std::format("oilskin keeps its crease: {:.0f} degrees", creased));
        expect(wrong > 165, std::format("oilskin that forgets (631): {:.0f} degrees", wrong));
    }
    {
        const float full = grows(1), half = grows(0.5f), not_yet = grows(0), wrong = grows(1, 632);
        expect(std::abs(full - 0.144f) < 0.001f && std::abs(half - 0.132f) < 0.001f && std::abs(not_yet - 0.120f) < 0.001f, std::format("a sheet of 12 cm, cut a fifth too large: {:.1f} cm, on the way {:.1f} and {:.1f}", 100 * full, 100 * half, 100 * not_yet));
        expect(std::abs(wrong - 0.120f) < 0.001f, std::format("cut too large and not told (632): {:.1f} cm", 100 * wrong));
    }
    {
        const float most = gets_away(), wrong = gets_away(633);
        expect(most > 0.049f && most < 0.0501f, std::format("a corner on a leash of 5 cm gets {:.2f} cm away", 100 * most));
        expect(wrong > 1, std::format("without it (633): {:.1f} m", wrong));
    }
    {
        const float off = turns_along(), wrong = turns_along(635);
        expect(off < 0.001f, std::format("a point that is sewn on turns with what it is sewn to: {:.2f} mm off", 1000 * off));
        expect(wrong > 0.15f, std::format("without that (635): {:.0f} mm", 1000 * wrong));
    }
    {
        const float off = found_again(), wrong = found_again(324);
        expect(off < 0.0006f, std::format("a mesh that joints have moved: found again to {:.2f} mm", 1000 * off));
        expect(wrong > 2 * off, std::format("joints that never turn (324): {:.2f} mm", 1000 * wrong));
    }
    std::printf("cloth %s\n", g_failures ? "WRONG" : "ok");
    return g_failures ? 1 : 0;
}
