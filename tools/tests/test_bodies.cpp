// Children who move like grown-ups, and thick soles (people/bodies.h), with two people of seven joints that are made here.
#include "../people/bodies.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

using glm::mat4, glm::vec3;

static int g_failures = 0;
static uint32_t g_break = 0;
static void expect(bool right, const std::string& what)
{
    std::printf("%s %s\n", right ? "  ok" : "FAIL", what.c_str());
    g_failures += !right;
}

// Hips, thigh, shin, foot, toes; a head and an eye. `size`: 1 for a grown-up. A child's head is not as much smaller as its legs.
static Person made(float size, float head)
{
    Person p;
    const auto joint = [&](const char* name, int above, vec3 at) { p.joints.push_back({name, above, glm::translate(mat4(1), at)}); };
    joint("Hips", -1, {0, 0.9f * size, 0});
    joint("L Thigh", 0, {-0.1f * size, 0.9f * size, 0});
    joint("L Calf", 1, {-0.1f * size, 0.5f * size, 0.02f});
    joint("L Foot", 2, {-0.1f * size, 0.1f * size, 0.03f});
    joint("L Toe0", 3, {-0.1f * size, 0.02f * size, -0.12f * size});
    joint("Head", 0, {0, 1.6f * size, 0});
    joint("LEye", 5, {-0.03f * head, 1.6f * size + 0.09f * head, -0.08f * head});
    return p;
}
static JointPlaces posed(const Person& p, float thigh, float shin, float toes, float eye, vec3 hips)
{
    JointPlaces at;
    const float turns[] = {0, thigh, shin, 0, toes, 10, eye};
    for (size_t j = 0; j < p.joints.size(); ++j) {
        const int above = p.joints[j].above;
        const mat4 local = above < 0 ? glm::translate(p.joints[0].bind, hips) : glm::inverse(p.joints[static_cast<size_t>(above)].bind) * p.joints[j].bind;
        at.push_back((above < 0 ? mat4(1) : at[static_cast<size_t>(above)]) * local * glm::rotate(mat4(1), glm::radians(turns[j]), vec3(1, 0, 0)));
    }
    return at;
}

static void check_child()
{
    const Person adult = made(1, 1), child = made(0.75f, 0.95f);
    const JointPlaces pose = posed(adult, 30, -50, 12, 7, {0.1f, -0.04f, -2}), small = on_child(adult, child, pose, g_break);
    float turned = 0, longer = 0;
    for (size_t j = 0; j < pose.size(); ++j) {
        for (int k = 0; k < 3; ++k) turned = std::max(turned, glm::distance(vec3(pose[j][k]), vec3(small[j][k])));
        const int above = child.joints[j].above;
        if (above < 0) continue;
        const auto bone = [&](const auto& at) { return glm::distance(vec3(at(j)[3]), vec3(at(static_cast<size_t>(above))[3])); };
        longer = std::max(longer, std::abs(bone([&](size_t i) { return small[i]; }) - bone([&](size_t i) { return child.joints[i].bind; })));
    }
    expect(turned < 1e-5f, "every joint is turned as the grown-up's");
    expect(longer < 1e-5f, "bones are as long as a child's bones, but for " + std::to_string(1000 * longer) + " mm");
    expect(glm::distance(vec3(small[0][3]), 0.75f * vec3(pose[0][3])) < 1e-6f, "the hips go three quarters of the way");
}

static void check_soles()
{
    const Person p = made(1, 1);
    PersonPart shoe{"x_body", {}, {}};
    const auto corner = [&](vec3 at, int joint) { shoe.mesh.vertices.push_back({at, {0, -1, 0}, {}}), shoe.holds.push_back({{joint, 0, 0, 0}, {1, 0, 0, 0}}); };
    for (int i = 0; i <= 20; ++i) corner({-0.1f, 0, 0.08f - 0.02f * static_cast<float>(i)}, i < 10 ? 3 : 4);     // a sole from the heel to a tip that is far before the toes' joint
    corner({-0.1f, 0.2f, 0}, 2);                                                                               // a trouser leg
    const PersonPart was = shoe;
    // The foot rolls: toes bend down by 0 to 12 degrees against the ground, with their joint where it was.
    std::vector<JointPlaces> steps;
    for (int k = 0; k <= 12; ++k) {
        JointPlaces step;
        for (const PersonJoint& j : p.joints) step.push_back(j.bind);
        step[4] = step[4] * glm::rotate(mat4(1), glm::radians(-static_cast<float>(k)), vec3(1, 0, 0));
        steps.push_back(step);
    }
    const float up = bend_soles(p, shoe, steps, 0.008f, g_break);
    float deepest = 0;
    int moved = 0;
    for (size_t v = 0; v < shoe.mesh.vertices.size(); ++v) {
        for (const JointPlaces& step : steps) deepest = std::min(deepest, bent(p, step, shoe.holds[v], shoe.mesh.vertices[v].position).y);
        moved += shoe.mesh.vertices[v].position != was.mesh.vertices[v].position;
    }
    expect(deepest > -0.0085f, "a sole gets " + std::to_string(-1000 * deepest) + " mm into the ground, deeper than allowed if more than 8");
    expect(up > 0.005f && up < 0.05f && moved > 2 && moved < 10, std::to_string(moved) + " corners at the tip are bent up, by at most " + std::to_string(1000 * up) + " mm, and all others are where they were");
}

int main(int argc, char** argv)
{
    if (argc > 1) g_break = static_cast<uint32_t>(std::atoi(argv[1]));
    check_child();
    check_soles();
    std::printf("%d failed\n", g_failures);
    return g_failures != 0;
}
