// Test tool: judge a picture of the sun's shadows in assets/models/shadow_scene.gltf.
//   check_shadows <visibility.png> <x,y,z,yaw,pitch> [--mode hard|room|speckle|soft]
//                 [--max-skipped <percent>] [--sun-size <degrees>]
//   check_shadows --simulate <N> --out <file.png> <pose> [--mode soft --sun-size <degrees>] [--size <W>x<H>]
//   check_shadows --catch <N> <name>=<mode>:<pose>...     would the poses catch breakage N? 0: do all pass?
//   check_shadows --scene <shadow_scene.gltf> <pose>...   does this file describe the same scene as the model?
//
// The picture is the renderer's view "sun visibility", without tone mapping.
// Stored 8-bit values:
//   255  the sun reaches the surface
//     0  it does not: something is in between, or the surface is turned away.
//        "Turned away" goes by the triangle's own plane, not by the shading normal.
//   128  sky. The STORED value: linear 0.2159 through an sRGB image.
// With a sun that has a size (mode soft) the linear value is the visible
// share of the sun's disc, so one half is stored as 188.
//
// What is where is known here by arithmetic: every shape is written down a
// second time (see tools/make_shadow_scene.cpp), and shapes, camera and rays
// are computed in double precision without any code from the renderer. No
// wrong pixel is allowed. Left out are pixels with an edge, visible or of a
// shadow, in their 3x3 neighbourhood; how many is reported and limited.
//
// Exit codes: 0 right, 1 wrong or unreadable, 2 bad command line. A wrong
// picture gets a second one next to it, <name>_diff.png: red lit but should
// be dark, green dark but should be lit, yellow another value, blue left out.
#include "base/camera.h"   // only for check_scene, which compares it with the maths here
#include "base/image_io.h"
#include "base/model_data.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <mutex>
#include <numbers>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kNever = 1e30;

struct Vec {
    double x = 0, y = 0, z = 0;
};
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double length(Vec a) { return std::sqrt(dot(a, a)); }
Vec unit(Vec a) { return a * (1.0 / length(a)); }
Vec from_glm(glm::vec3 v) { return {v.x, v.y, v.z}; }

// Calls body(row) for every row, on all processor cores.
void for_rows(int rows, const std::function<void(int)>& body)
{
    std::atomic<int> next = 0;
    const auto work = [&] {
        for (int row = next++; row < rows; row = next++) body(row);
    };
    std::vector<std::thread> threads;
    for (unsigned i = 1; i < std::clamp(std::thread::hardware_concurrency(), 1u, 16u); ++i) threads.emplace_back(work);
    work();
    for (std::thread& thread : threads) thread.join();
}

// ---- The scene, written down a second time ----------------------------------

enum Object { kGround, kBox, kSphere, kHoles, kMirroredL, kPost, kShelf, kFacingAway, kFacingSun, kRoom, kTilted, kObjects, kSky = -1 };
constexpr const char* kNames[kObjects] = {"ground", "box",         "sphere",     "holes", "mirrored L",  "post",
                                          "shelf",  "facing away", "facing sun", "room",  "tilted plane"};
const char* name_of(int object) { return object < 0 ? "sky" : kNames[object]; }

// A flat convex piece of a surface with three or four corners, counter-
// clockwise seen from its front.
struct Facet {
    int object = 0;
    Vec normal;
    double plane = 0;            // dot(normal, p) = plane
    int corners = 0;
    Vec corner[4], inward[4];    // inward[i]: across the edge from corner i to the next one
    double edge[4] = {};         // inside: dot(inward[i], p) >= edge[i]
    bool two_sided = false;
};

struct Shape {
    std::vector<Facet> facets;
    Vec centre;                  // a ball around it
    double radius = 0;
};
using ShadowScene = std::array<Shape, kObjects>;

void add_facet(Shape& shape, int object, std::initializer_list<Vec> corners, bool two_sided = false)
{
    Facet f = {.object = object, .two_sided = two_sided};
    for (Vec c : corners) f.corner[f.corners++] = c;
    f.normal = unit(cross(f.corner[1] - f.corner[0], f.corner[2] - f.corner[0]));
    f.plane = dot(f.normal, f.corner[0]);
    for (int i = 0; i < f.corners; ++i) {
        f.inward[i] = unit(cross(f.normal, f.corner[(i + 1) % f.corners] - f.corner[i]));
        f.edge[i] = dot(f.inward[i], f.corner[i]);
    }
    shape.facets.push_back(f);
}

// A parallelogram around `c`, reaching `a` and `b` to each side; its front is where a x b points.
void add_sheet(Shape& shape, int object, Vec c, Vec a, Vec b, bool two_sided = false)
{
    add_facet(shape, object, {c - a - b, c + a - b, c + a + b, c - a + b}, two_sided);
}

// A box given by three half edges that form a right-handed system.
void add_box(Shape& shape, int object, Vec c, Vec a, Vec b, Vec d, bool inside_out = false)
{
    for (const auto& [n, s, t] : {std::array{a, b, d}, std::array{b, d, a}, std::array{d, a, b}}) {
        for (double side : {1.0, -1.0}) {
            const bool swap = (side < 0) != inside_out;
            add_sheet(shape, object, c + n * side, swap ? t : s, swap ? s : t);
        }
    }
}

// '1' is a hole. Rows from -Z to +Z, columns from -X to +X, 0.2 m each.
constexpr const char* kHoleCells[8] = {"00000000", "01111000", "01000000", "01110010",
                                       "01000000", "01000110", "00000110", "00000000"};
constexpr Vec kHolesCentre = {4.5, 1.6, -2.0};

bool in_hole(Vec p)
{
    const int column = static_cast<int>(std::floor((p.x - (kHolesCentre.x - 0.8)) / 0.2));
    const int row = static_cast<int>(std::floor((p.z - (kHolesCentre.z - 0.8)) / 0.2));
    return kHoleCells[std::clamp(row, 0, 7)][std::clamp(column, 0, 7)] == '1';
}

// mirror_l = false: what the L would be if its scale of -1 were lost.
ShadowScene make_scene(bool mirror_l = true)
{
    ShadowScene scene;
    const Vec x = {1, 0, 0}, y = {0, 1, 0}, z = {0, 0, 1};
    // Where x and z point after a turn about +Y: x towards -z, z towards x.
    const auto turned_x = [](double degrees) { return Vec{std::cos(degrees * kPi / 180), 0, -std::sin(degrees * kPi / 180)}; };
    const auto turned_z = [](double degrees) { return Vec{std::sin(degrees * kPi / 180), 0, std::cos(degrees * kPi / 180)}; };

    add_sheet(scene[kGround], kGround, {}, z * 20, x * 20);

    const Vec bx = turned_x(30), bz = turned_z(30);
    add_box(scene[kBox], kBox, Vec{2, 0.45, 1} + bx * 0.5, bx * 0.5, y * 0.5, bz * 0.5);

    // 24 facets around, 12 from pole to pole. The corners of each lie in one
    // plane, so which diagonal cuts it into triangles does not matter.
    const auto on_sphere = [](int ring, int segment) {
        const double down = ring * kPi / 12, around = segment * 2 * kPi / 24;
        return Vec{0.2, 0.6, 2.2} + Vec{std::sin(down) * std::cos(around), std::cos(down), std::sin(down) * std::sin(around)} * 0.5;
    };
    for (int s = 0; s < 24; ++s) {
        add_facet(scene[kSphere], kSphere, {on_sphere(0, 0), on_sphere(1, s + 1), on_sphere(1, s)});
        for (int r = 1; r < 11; ++r) {
            add_facet(scene[kSphere], kSphere, {on_sphere(r, s), on_sphere(r, s + 1), on_sphere(r + 1, s + 1), on_sphere(r + 1, s)});
        }
        add_facet(scene[kSphere], kSphere, {on_sphere(11, s), on_sphere(11, s + 1), on_sphere(12, 0)});
    }

    add_sheet(scene[kHoles], kHoles, kHolesCentre, z * 0.8, x * 0.8, true);

    // The L as two rectangles. Arms run along lx (mirrored) and lz.
    const Vec corner = {-3, 1.2, 3}, lx = turned_x(20) * (mirror_l ? -1.0 : 1.0), lz = turned_z(20);
    const auto l_part = [&](double x0, double x1, double z0, double z1) {
        const Vec a = lx * ((x1 - x0) / 2), b = lz * ((z1 - z0) / 2);
        const Vec c = corner + lx * ((x0 + x1) / 2) + lz * ((z0 + z1) / 2);
        if (mirror_l) add_sheet(scene[kMirroredL], kMirroredL, c, a, b);
        else add_sheet(scene[kMirroredL], kMirroredL, c, b, a);
    };
    l_part(0, 1.2, 0, 0.3);
    l_part(0, 0.3, 0.3, 0.8);

    add_box(scene[kPost], kPost, {-1.5, 0.725, 1.5}, x * 0.01, y * 0.775, z * 0.01);
    add_box(scene[kShelf], kShelf, {-1.5, 0.022, -0.8}, x * 0.3, y * 0.002, z * 0.2);
    add_sheet(scene[kFacingAway], kFacingAway, {0.6, 0.9, -1.6}, x * 0.4, z * 0.4);
    add_sheet(scene[kFacingSun], kFacingSun, {1.4, 0.7, -3.2}, z * 0.4, x * 0.4);
    add_box(scene[kRoom], kRoom, {5.5, 1.15, 6}, x * 1.5, y * 1.1, z * 1.5);
    add_box(scene[kRoom], kRoom, {5.5, 1.15, 6}, x * 1.498, y * 1.098, z * 1.498, true);

    // Turned by 20 degrees about k = (-0.6, 0, 0.8) (Rodrigues' formula).
    const auto tilt = [](Vec v) {
        const Vec k = {-0.6, 0, 0.8};
        const double c = std::cos(kPi / 9), s = std::sin(kPi / 9);
        return v * c + cross(k, v) * s + k * (dot(k, v) * (1 - c));
    };
    add_sheet(scene[kTilted], kTilted, {-130, 5, -100}, tilt(z) * 50, tilt(x) * 50);

    for (Shape& shape : scene) {
        Vec sum;
        int count = 0;
        for (const Facet& f : shape.facets) {
            for (int i = 0; i < f.corners; ++i, ++count) sum = sum + f.corner[i];
        }
        shape.centre = sum * (1.0 / count);
        for (const Facet& f : shape.facets) {
            for (int i = 0; i < f.corners; ++i) shape.radius = std::max(shape.radius, length(f.corner[i] - shape.centre) + 1e-6);
        }
    }
    return scene;
}

// ---- Rays -------------------------------------------------------------------

struct Rules {
    bool holes_are_solid = false;
    bool backs_pass = false, fronts_pass = false;   // surfaces met from behind / from the front let rays through
    int missing = kSky;                             // an object that is not there
};

struct Found {
    const Facet* facet = nullptr;
    double t = kNever;
};

double hit_facet(const Facet& f, Vec origin, Vec direction, double t_min, double t_max)
{
    const double slope = dot(f.normal, direction);
    if (slope == 0) return kNever;
    const double t = (f.plane - dot(f.normal, origin)) / slope;
    if (!(t > t_min && t < t_max)) return kNever;
    const Vec p = origin + direction * t;
    // A nanometre of tolerance, so that no ray slips between two facets.
    for (int i = 0; i < f.corners; ++i) {
        if (dot(f.inward[i], p) < f.edge[i] - 1e-9) return kNever;
    }
    return t;
}

// The nearest facet, or any one if `any`. `skip` is never hit.
Found trace(const ShadowScene& scene, Vec origin, Vec direction, double t_min, const Rules& rules, bool any, const Facet* skip)
{
    Found found;
    const double dd = dot(direction, direction);
    for (int object = 0; object < kObjects; ++object) {
        if (object == rules.missing) continue;
        const Shape& shape = scene[object];
        const Vec to = shape.centre - origin;
        const double along = dot(to, direction);
        if (dot(to, to) - along * along / dd > shape.radius * shape.radius) continue;   // passes the ball around it
        for (const Facet& f : shape.facets) {
            if (&f == skip) continue;
            const bool back = dot(f.normal, direction) > 0;
            if (back ? rules.backs_pass : rules.fronts_pass) continue;
            const double t = hit_facet(f, origin, direction, t_min, found.t);
            if (t == kNever) continue;
            if (object == kHoles && !rules.holes_are_solid && in_hole(origin + direction * t)) continue;
            found = {&f, t};
            if (any) return found;
        }
    }
    return found;
}

// ---- Camera and sun ---------------------------------------------------------

struct Pose {
    double x = 0, y = 0, z = 0, yaw = 0, pitch = 0;
};

bool parse_pose(const std::string& text, Pose& p)
{
    char rest = 0;
    return std::sscanf(text.c_str(), "%lf,%lf,%lf,%lf,%lf%c", &p.x, &p.y, &p.z, &p.yaw, &p.pitch, &rest) == 5;
}

// 60 degrees from bottom to top. Rays have length 1 along the view axis, so
// a ray's t is the depth of what it hits.
struct Camera {
    Vec eye, forward, right, down;   // right and down reach the edges of the image
    int width, height;

    Camera(const Pose& pose, int w, int h) : eye{pose.x, pose.y, pose.z}, width(w), height(h)
    {
        const double yaw = pose.yaw * kPi / 180, pitch = pose.pitch * kPi / 180, reach = std::tan(kPi / 6);
        forward = {-std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
        right = Vec{std::cos(yaw), 0, -std::sin(yaw)} * (reach * w / h);
        down = Vec{-std::sin(yaw) * std::sin(pitch), -std::cos(pitch), -std::cos(yaw) * std::sin(pitch)} * reach;
    }
    // In pixels; the centre of the first pixel is (0.5, 0.5).
    Vec ray(double x, double y) const { return forward + right * (2 * x / width - 1) + down * (2 * y / height - 1); }
};
constexpr double kNearPlane = 0.1;

// The default sun of model_settings.h, `off` degrees further round.
Vec to_sun(double off = 0)
{
    const double azimuth = (47.49 + off) * kPi / 180, elevation = 36.39 * kPi / 180;
    return {std::sin(azimuth) * std::cos(elevation), std::sin(elevation), std::cos(azimuth) * std::cos(elevation)};
}

// ---- What the picture must show ---------------------------------------------

constexpr uint8_t kLit = 255, kDark = 0, kSkyValue = 128;

struct Pixel {
    const Facet* facet = nullptr;
    Vec position;
    uint8_t value = kSkyValue;
    bool unsure = false;   // the sun skims along the surface: rounding decides
    int object() const { return facet ? facet->object : kSky; }
    bool same(const Pixel& other) const { return object() == other.object() && value == other.value; }
};

// book-begin: expected
// One pixel, by arithmetic: what does the camera see there, does it face the
// sun, and is anything between the two? No offsets and no smallest distance:
// the only facet that can be hit by mistake is the one the ray starts on, and
// a flat facet cannot shade itself, so it is left out by name.
Pixel expected_at(const ShadowScene& scene, const Camera& camera, double x, double y)
{
    const Vec sun = to_sun(), ray = camera.ray(x, y);
    Found found = trace(scene, camera.eye, ray, kNearPlane, {}, false, nullptr);
    // One-sided surfaces cannot be seen from behind: look on past them.
    while (found.facet && !found.facet->two_sided && dot(found.facet->normal, ray) > 0) {
        found = trace(scene, camera.eye, ray, found.t + 1e-9, {}, false, found.facet);
    }
    if (!found.facet) return {};

    Pixel pixel = {.facet = found.facet, .position = camera.eye + ray * found.t};
    const Facet& f = *found.facet;
    const Vec normal = dot(f.normal, ray) > 0 ? f.normal * -1 : f.normal;   // of the side we see
    const double facing = dot(normal, sun);
    pixel.unsure = std::abs(facing) < 0.001;
    const bool lit = facing > 0 && !trace(scene, pixel.position, sun, 1e-9, {}, true, found.facet).facet;
    pixel.value = lit ? kLit : kDark;
    return pixel;
}
// book-end: expected

// One pixel more on every side, so that border pixels have neighbours too.
struct Expected {
    int width = 0, height = 0;
    std::vector<Pixel> pixels;
    const Pixel& at(int x, int y) const { return pixels[static_cast<size_t>(y + 1) * (width + 2) + x + 1]; }
};

Expected expect_picture(const ShadowScene& scene, const Camera& camera)
{
    Expected e = {camera.width, camera.height, {}};
    e.pixels.resize(static_cast<size_t>(e.width + 2) * (e.height + 2));
    for_rows(e.height + 2, [&](int row) {
        for (int i = 0; i < e.width + 2; ++i) {
            e.pixels[static_cast<size_t>(row) * (e.width + 2) + i] = expected_at(scene, camera, i - 0.5, row - 0.5);
        }
    });
    return e;
}

// ---- The judge --------------------------------------------------------------

struct Picture {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;
    const uint8_t* at(int x, int y) const { return &rgba[(static_cast<size_t>(y) * width + x) * 4]; }
};

struct Verdict {
    bool ok = false;
    size_t wrong = 0, skipped = 0;
};

enum class Mode { Hard, Room, Speckle, Soft };

struct Job {
    Mode mode = Mode::Hard;
    double max_skipped = 2.5;               // percent; the test poses need 0 to 1.9
    double sun_size = 0;                    // degrees across
    bool quiet = false;
    std::filesystem::path difference;       // where to write the difference picture; empty: nowhere
};

// book-begin: judge
Verdict judge_hard(const ShadowScene& scene, const Camera& camera, const Expected& expected, const Picture& picture, const Job& job)
{
    const int w = picture.width, h = picture.height;
    const size_t total = static_cast<size_t>(w) * h;
    enum : uint8_t { Right, Skipped, Unresolved, Wrong };
    std::vector<uint8_t> state(total, Right);
    for_rows(h, [&](int y) {
        for (int x = 0; x < w; ++x) {
            const Pixel& want = expected.at(x, y);
            const uint8_t* got = picture.at(x, y);
            const int tolerance = want.facet ? 0 : 1;   // 128 passes through a 16-bit float on its way
            bool wrong = false;
            for (int c = 0; c < 3; ++c) wrong = wrong || std::abs(got[c] - want.value) > tolerance;

            // In the closed room every pixel is dark, edges included.
            bool edge = false;
            if (job.mode != Mode::Room) {
                edge = want.unsure;
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) edge = edge || !want.same(expected.at(x + dx, y + dy));
                }
            }
            uint8_t& s = state[static_cast<size_t>(y) * w + x];
            if (edge) {
                s = Skipped;
            } else if (wrong) {
                s = Wrong;
                // Something thinner than a pixel can pass between all nine
                // centres. Look for it before accusing the renderer.
                for (int i = 0; i < 8 && job.mode != Mode::Room; ++i) {
                    const double a = i * kPi / 4;
                    const Pixel beside = expected_at(scene, camera, x + 0.5 + 0.2 * std::cos(a), y + 0.5 + 0.2 * std::sin(a));
                    if (!beside.same(want)) s = Unresolved;
                }
            }
        }
    });
    // book-end: judge

    Verdict v;
    size_t unresolved = 0, plane = 0, isolated = 0, inside = 0;
    size_t wrong_by_object[kObjects + 1] = {};
    std::vector<size_t> examples;
    for (size_t i = 0; i < total; ++i) {
        const int x = static_cast<int>(i % w), y = static_cast<int>(i / w);
        const int object = expected.at(x, y).object();
        inside += object == kRoom && expected.at(x, y).value == kDark;
        plane += state[i] != Skipped && object == kTilted && expected.at(x, y).value == kLit;
        unresolved += state[i] == Unresolved;
        v.skipped += state[i] == Skipped || state[i] == Unresolved;
        if (state[i] != Wrong) continue;
        ++v.wrong;
        if (++wrong_by_object[object + 1] <= 5) examples.push_back(i);   // the first of each object
        if (object == kTilted && x > 0 && y > 0 && x + 1 < w && y + 1 < h) {
            isolated += state[i - 1] != Wrong && state[i + 1] != Wrong && state[i - w] != Wrong && state[i + w] != Wrong;
        }
    }
    const double share = 100.0 * static_cast<double>(v.skipped) / static_cast<double>(total);
    v.ok = v.wrong == 0 && share <= job.max_skipped;
    // A pose that does not look at what its mode is about proves nothing.
    const bool pose_fits = (job.mode != Mode::Room || inside == total) && (job.mode != Mode::Speckle || plane >= 1000);
    v.ok = v.ok && pose_fits;
    if (job.quiet) return v;

    std::printf("%zu of %zu pixels wrong; %.2f %% left out at edges (limit %.2f), %zu of them features thinner than a pixel\n",
                v.wrong, total, share, job.max_skipped, unresolved);
    if (job.mode == Mode::Speckle) std::printf("%zu lit pixels on the tilted plane, %zu wrong ones stand alone\n", plane, isolated);
    if (!pose_fits) std::printf("FAIL the pose does not fit the mode: it must be inside the room / show the lit tilted plane\n");
    if (share > job.max_skipped) std::printf("FAIL too much left out: choose a pose with fewer edges\n");
    if (v.wrong > 0) {
        std::printf("FAIL wrong pixels, by object:");
        for (int i = 0; i <= kObjects; ++i) {
            if (wrong_by_object[i] > 0) std::printf("  %s %zu", name_of(i - 1), wrong_by_object[i]);
        }
        std::printf("\n");
        for (size_t i : examples) {
            const int x = static_cast<int>(i % w), y = static_cast<int>(i / w);
            const Pixel& p = expected.at(x, y);
            const uint8_t* got = picture.at(x, y);
            std::printf("  (%4d,%4d) %-12s at (%.4f, %.4f, %.4f): expected %d, got %d %d %d\n", x, y, name_of(p.object()),
                        p.position.x, p.position.y, p.position.z, p.value, got[0], got[1], got[2]);
        }
    }
    if (!job.difference.empty()) {
        std::error_code ignored;
        std::filesystem::remove(job.difference, ignored);   // one from an earlier run would mislead
        if (!v.ok) {
            std::vector<uint8_t> out(total * 4, 255);
            for (size_t i = 0; i < total; ++i) {
                const uint8_t got = picture.rgba[i * 4];
                const uint8_t want = expected.at(static_cast<int>(i % w), static_cast<int>(i / w)).value;
                const uint8_t grey = static_cast<uint8_t>(60 + want / 4);
                std::array<uint8_t, 3> c = {grey, grey, grey};
                if (state[i] == Skipped || state[i] == Unresolved) c = {40, 60, 200};
                if (state[i] == Wrong) c = {255, 220, 0};
                if (state[i] == Wrong && want == kDark && got > 127) c = {255, 0, 0};
                if (state[i] == Wrong && want == kLit && got < 128) c = {0, 255, 0};
                std::copy(c.begin(), c.end(), &out[i * 4]);
            }
            if (write_png(job.difference, w, h, out.data())) std::printf("see %s\n", job.difference.string().c_str());
        }
    }
    return v;
}

// ---- Soft shadows: the box's edge -------------------------------------------

double linear(uint8_t stored)
{
    const double s = stored / 255.0;
    return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
}

// The share of a disc on one side of a straight line, `u` radii from its centre.
double disc_share(double u)
{
    u = std::clamp(u, -1.0, 1.0);
    return 0.5 + (std::asin(u) + u * std::sqrt(1 - u * u)) / kPi;
}

struct EdgeSample {
    bool usable = false;
    double u = 0;   // how far the sun's centre stands clear of the edge, in radii of the sun; negative: behind the box
};

// book-begin: penumbra
// Seen from a point on the ground, a straight edge of the box cuts the sun's
// disc along a line. Usable are points where that one edge is all that
// matters: the box hides exactly the part of the disc on its side of the
// line, tried at 16 directions around a slightly larger disc, and nothing
// else hides any of it.
EdgeSample box_edge_at(const ShadowScene& scene, const Pixel& pixel, double sun_size)
{
    if (pixel.object() != kGround) return {};
    const double radius = sun_size / 2 * kPi / 180;
    const Vec sun = to_sun(), side = unit(cross(sun, {0, 1, 0})), up = cross(side, sun);
    const Rules without_box = {.missing = kBox};

    // The shadow's straight outline on the ground comes from the top edges.
    for (const Facet& top : scene[kBox].facets) {
        if (top.normal.y < 0.5) continue;
        for (int i = 0; i < 4; ++i) {
            const Vec a = top.corner[i] - pixel.position, b = top.corner[(i + 1) % 4] - pixel.position;
            Vec normal = unit(cross(a, b));   // of the plane through the edge and this point
            if (dot(normal, scene[kBox].centre - pixel.position) > 0) normal = normal * -1;   // away from the box
            const double u = std::asin(dot(normal, sun)) / radius;
            if (std::abs(u) > 1.5) continue;
            bool alone = true;
            for (int k = 0; k < 16 && alone; ++k) {
                const double angle = k * kPi / 8;
                const Vec direction = sun + (side * std::cos(angle) + up * std::sin(angle)) * std::tan(radius * 1.1);
                const double clear = dot(normal, direction);
                const bool hidden = trace(scene, pixel.position, direction, 1e-9, {}, true, pixel.facet).facet != nullptr;
                alone = (std::abs(clear) < 1e-4 || hidden == (clear < 0)) &&
                        !trace(scene, pixel.position, direction, 1e-9, without_box, true, pixel.facet).facet;
            }
            if (alone) return {true, u};
        }
    }
    return {};
}
// book-end: penumbra

Verdict judge_soft(const ShadowScene& scene, const Expected& expected, const Picture& picture, const Job& job)
{
    // Brightness against u, averaged in 30 bins: single pixels are noisy.
    constexpr int kBins = 30;
    struct Bin {
        double got = 0, want = 0, u = 0;
        size_t count = 0;
    };
    std::vector<std::array<Bin, kBins>> rows(picture.height);
    for_rows(picture.height, [&](int y) {
        for (int x = 0; x < picture.width; ++x) {
            const EdgeSample sample = box_edge_at(scene, expected.at(x, y), job.sun_size);
            if (!sample.usable) continue;
            Bin& bin = rows[y][std::clamp(static_cast<int>((sample.u + 1.5) * 10), 0, kBins - 1)];
            bin.got += linear(picture.at(x, y)[0]);
            bin.want += disc_share(sample.u);
            bin.u += sample.u;
            ++bin.count;
        }
    });
    std::array<Bin, kBins> bins;
    for (const auto& row : rows) {
        for (int i = 0; i < kBins; ++i) {
            bins[i].got += row[i].got;
            bins[i].want += row[i].want;
            bins[i].u += row[i].u;
            bins[i].count += row[i].count;
        }
    }
    Verdict v = {.ok = true};
    size_t pixels = 0;
    for (Bin& bin : bins) {
        pixels += bin.count;
        if (bin.count < 50) {
            if (!job.quiet) std::printf("FAIL only %zu pixels in one part of the half-shadow: choose a closer pose\n", bin.count);
            v.ok = false;
            return v;
        }
        const double n = static_cast<double>(bin.count);
        bin.got /= n;
        bin.want /= n;
        bin.u /= n;
        if (std::abs(bin.got - bin.want) > 0.03) {
            v.wrong += bin.count;
            if (!job.quiet) std::printf("FAIL %.2f sun radii from the edge: brightness %.3f, expected %.3f\n", bin.u, bin.got, bin.want);
        }
    }
    // Where the averaged curve passes a level, in sun radii.
    const auto crossing = [&](double level, double Bin::*curve) {
        for (int i = 1; i < kBins; ++i) {
            const double a = bins[i - 1].*curve, b = bins[i].*curve;
            if (a <= level && b > level) return bins[i - 1].u + (bins[i].u - bins[i - 1].u) * (level - a) / (b - a);
        }
        return 9.0;
    };
    const double width = crossing(0.9, &Bin::got) - crossing(0.1, &Bin::got);
    const double want_width = crossing(0.9, &Bin::want) - crossing(0.1, &Bin::want);
    const double middle = crossing(0.5, &Bin::got);
    v.ok = v.wrong == 0 && std::abs(width / want_width - 1) < 0.08 && std::abs(middle) < 0.06;
    if (!job.quiet) {
        std::printf("%zu pixels in the half-shadow of the box's edge. From 10 to 90 %% brightness: %.3f sun radii, expected %.3f;\n"
                    "half brightness %.3f radii from the edge, expected 0 (limits: 8 %%, 0.06)%s\n",
                    pixels, width, want_width, middle, v.ok ? "" : "  FAIL");
    }
    return v;
}

// ---- Pictures that are wrong on purpose -------------------------------------

// The simulator is a small renderer with the errors a real one has: positions
// come from a 32-bit depth, rays start a little off the surface, and they can
// hit the surface they start on. Picture 0 must pass, all others must fail.
//
// What this cannot prove: it uses the checker's own scene, camera, sun
// and facet test. If one of those is wrong, picture 0 is wrong in the same
// way and still passes. That is what `--scene` is for: it compares scene and
// rays with the model file and the camera with the renderer's; the sun's
// direction is only repeated from model_settings.h and is proven right by the
// first real picture that passes. Nor does it show that the GPU's
// breakages look like these; `--set break=N` in the renderer does.
struct Breakage {
    const char* name;
    bool soft = false;
};
constexpr Breakage kBreakages[] = {
    {"nothing broken"},
    {"no shadow rays"},
    {"holes ignored"},
    {"mirroring ignored"},
    {"sun 0.3 degrees off"},
    {"sun 1 degree off"},
    {"ray offset 1 cm"},
    {"ray offset 2 mm"},
    {"minimum ray distance 5 cm"},
    {"minimum ray distance 1 cm"},
    {"back faces do not block"},
    {"box missing"},
    {"post missing"},
    {"shelf missing"},
    {"surfaces turned away are lit"},
    {"ray offset zero"},
    {"front faces do not block"},
    {"sun twice as large", true},
    {"sun without size", true},
    {"square sun", true},
    {"soft sun off centre", true},
};
constexpr int kBreakageCount = static_cast<int>(std::size(kBreakages));

double random01(uint64_t& state)   // splitmix64
{
    uint64_t z = (state += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return static_cast<double>((z ^ (z >> 31)) >> 11) * 0x1.0p-53;
}

Picture simulate(const ShadowScene& scene, const Camera& camera, const Expected& expected, int breakage, double sun_size)
{
    Rules rules;
    double offset = 1e-4, offset_growth = 1e-5, t_min = 0, sun_off = 0;
    switch (breakage) {
    case 2: rules.holes_are_solid = true; break;
    case 4: sun_off = 0.3; break;
    case 5: sun_off = 1; break;
    case 6: offset = 0.01; break;
    case 7: offset = 0.002; break;
    case 8: t_min = 0.05; break;
    case 9: t_min = 0.01; break;
    case 10: rules.backs_pass = true; break;
    case 11: rules.missing = kBox; break;
    case 12: rules.missing = kPost; break;
    case 13: rules.missing = kShelf; break;
    case 15: offset = offset_growth = 0; break;
    case 16: rules.fronts_pass = true; break;
    default: break;
    }
    const ShadowScene unmirrored = make_scene(false);
    const ShadowScene& traced = breakage == 3 ? unmirrored : scene;
    const Vec sun = to_sun(sun_off), side = unit(cross(sun, {0, 1, 0})), up = cross(side, sun);
    const double radius = std::tan(sun_size / 2 * kPi / 180) * (breakage == 17 ? 2 : breakage == 18 ? 0 : 1);
    const int rays = sun_size > 0 ? 32 : 1;

    Picture out = {camera.width, camera.height, std::vector<uint8_t>(static_cast<size_t>(camera.width) * camera.height * 4, 255)};
    for_rows(camera.height, [&](int y) {
        for (int x = 0; x < camera.width; ++x) {
            const Pixel& seen = expected.at(x, y);
            double visible = 0;
            uint8_t value = kSkyValue;
            if (seen.facet) {
                const Vec ray = camera.ray(x + 0.5, y + 0.5);
                const Vec n = dot(seen.facet->normal, ray) > 0 ? seen.facet->normal * -1 : seen.facet->normal;
                // Through a 32-bit depth buffer and back, in 32-bit arithmetic.
                const double exact = dot(seen.position - camera.eye, camera.forward);
                const float depth = 0.1f / static_cast<float>(exact);
                const float t = 0.1f / depth;
                const auto rebuilt = [t](double eye, double direction) {
                    return static_cast<double>(static_cast<float>(eye) + static_cast<float>(direction) * t);
                };
                const Vec position = {rebuilt(camera.eye.x, ray.x), rebuilt(camera.eye.y, ray.y), rebuilt(camera.eye.z, ray.z)};
                const Vec origin = position + n * (offset + offset_growth * exact);

                uint64_t random = (static_cast<uint64_t>(y) << 32) + static_cast<uint64_t>(x);
                // The many rays only where the judge looks.
                const bool soft = sun_size > 0 && box_edge_at(scene, seen, sun_size).usable;
                const int count = soft ? rays : 1;
                for (int i = 0; i < count; ++i) {
                    Vec direction = sun;
                    if (soft) {
                        double a = 2 * random01(random) - 1, b = 2 * random01(random) - 1;
                        while (breakage != 19 && a * a + b * b > 1) {
                            a = 2 * random01(random) - 1;
                            b = 2 * random01(random) - 1;
                        }
                        if (breakage == 20) b += 0.5;
                        direction = sun + (side * a + up * b) * radius;
                    }
                    if (dot(n, direction) <= 0) visible += breakage == 14 ? 1 : 0;
                    else if (breakage == 1) visible += 1;
                    else visible += trace(traced, origin, direction, t_min, rules, true, nullptr).facet ? 0 : 1;
                }
                visible /= count;
                const double stored = visible <= 0.0031308 ? visible * 12.92 : 1.055 * std::pow(visible, 1 / 2.4) - 0.055;
                value = static_cast<uint8_t>(std::lround(stored * 255));
            }
            std::fill_n(&out.rgba[(static_cast<size_t>(y) * camera.width + x) * 4], 3, value);
        }
    });
    return out;
}

Verdict judge(const ShadowScene& scene, const Camera& camera, const Expected& expected, const Picture& picture, const Job& job)
{
    return job.mode == Mode::Soft ? judge_soft(scene, expected, picture, job) : judge_hard(scene, camera, expected, picture, job);
}

// ---- The same scene as in the model file? -----------------------------------

// Everything above against the file as the renderer's loader reads it: any
// ray, by brute force over all triangles.
struct Triangle {
    int object;
    Vec a, e1, e2;
    float u[3], v[3];
    const MaterialData* material;
};

// Barycentric (Moeller and Trumbore), unlike hit_facet. `front` as the
// rasterizer sees it: the winding after the transform, turned round for
// mirrored objects.
double hit_triangle(const Triangle& tri, Vec o, Vec d, double& b, double& c)
{
    const Vec p = cross(d, tri.e2);
    const double det = dot(tri.e1, p);
    if (det == 0) return kNever;
    const Vec s = o - tri.a, q = cross(s, tri.e1);
    b = dot(s, p) / det;
    c = dot(d, q) / det;
    return b < -1e-9 || c < -1e-9 || b + c > 1 + 1e-9 ? kNever : dot(tri.e2, q) / det;
}

int check_scene(const char* file, const std::vector<Pose>& poses)
{
    ModelData model;
    if (!model_load(file, model)) return 1;
    std::mutex lock;
    int failures = 0;
    const auto fail = [&](const std::string& what) {
        const std::lock_guard guard(lock);
        if (++failures <= 20) std::printf("FAIL %s\n", what.c_str());
    };
    if (model.instances.size() != kObjects) {
        std::printf("FAIL the file has %zu objects, expected %d\n", model.instances.size(), int(kObjects));
        return 1;
    }
    std::vector<Triangle> triangles;
    for (int object = 0; object < kObjects; ++object) {
        const Instance& instance = model.instances[object];
        const Primitive& part = model.primitives[instance.primitive];
        const glm::dmat4 world(instance.world);
        const bool mirrored = glm::determinant(glm::dmat3(world)) < 0;
        for (uint32_t i = 0; i < part.index_count; i += 3) {
            Triangle tri = {.object = object, .material = &model.materials[part.material]};
            Vec p[3];
            for (int k = 0; k < 3; ++k) {
                const ModelVertex& v = model.vertices[part.first_vertex + model.indices[part.first_index + i + k]];
                const glm::dvec3 q = glm::dvec3(world * glm::dvec4(v.position, 1.0));
                p[k] = {q.x, q.y, q.z};
                tri.u[k] = v.u;
                tri.v[k] = v.v;
            }
            if (mirrored) {
                std::swap(p[1], p[2]);
                std::swap(tri.u[1], tri.u[2]);
                std::swap(tri.v[1], tri.v[2]);
            }
            tri.a = p[0];
            tri.e1 = p[1] - p[0];
            tri.e2 = p[2] - p[0];
            if (length(cross(tri.e1, tri.e2)) > 1e-12) triangles.push_back(tri);   // not the sphere's empty ones at the poles
        }
    }
    struct Nearest {
        const Triangle* triangle = nullptr;
        double t = kNever;
    };
    const auto nearest = [&](Vec o, Vec d, double t_min, bool seen_by_camera, const Triangle* skip) {
        Nearest n;
        for (const Triangle& tri : triangles) {
            if (&tri == skip) continue;
            if (seen_by_camera && !tri.material->double_sided && dot(cross(tri.e1, tri.e2), d) > 0) continue;
            double b = 0, c = 0;
            const double t = hit_triangle(tri, o, d, b, c);
            if (t <= t_min || t >= n.t) continue;
            if (tri.material->alpha_mask) {
                const TextureData& texture = model.textures[tri.material->tex_base_color];
                const double u = tri.u[0] * (1 - b - c) + tri.u[1] * b + tri.u[2] * c;
                const double v = tri.v[0] * (1 - b - c) + tri.v[1] * b + tri.v[2] * c;
                const size_t x = static_cast<size_t>(std::clamp(u * texture.width, 0.0, texture.width - 1.0));
                const size_t y = static_cast<size_t>(std::clamp(v * texture.height, 0.0, texture.height - 1.0));
                if (texture.rgba[(y * texture.width + x) * 4 + 3] / 255.0f < tri.material->alpha_cutoff) continue;
            }
            n = {&tri, t};
        }
        return n;
    };

    // 1. Rays aimed at random points in and just beside the pieces of every
    // object, from three sides, whichever side they meet.
    const ShadowScene scene = make_scene();
    constexpr int kRays = 1200;
    int hits_of[kObjects] = {};
    for_rows(kObjects, [&](int object) {
        uint64_t random = static_cast<uint64_t>(object);
        for (Vec from : {to_sun(), unit({-0.31, 0.83, -0.47}), unit({0.59, -0.64, 0.23})}) {
            for (int i = 0; i < kRays; ++i) {
                const std::vector<Facet>& facets = scene[object].facets;
                const Facet& f = facets[static_cast<size_t>(i) % facets.size()];
                const double a = random01(random) * 1.2 - 0.1, b = random01(random) * 1.2 - 0.1;
                const Vec aim = f.corner[0] + (f.corner[1] - f.corner[0]) * a + (f.corner[f.corners - 1] - f.corner[0]) * b;
                const Vec o = aim + from * (2 * scene[object].radius), d = from * -1;
                const Found mine = trace(scene, o, d, 0, {}, false, nullptr);
                const Nearest theirs = nearest(o, d, 0, false, nullptr);
                const int my_object = mine.facet ? mine.facet->object : kSky, their_object = theirs.triangle ? theirs.triangle->object : kSky;
                if (my_object == object) ++hits_of[object];
                if (my_object != their_object || (mine.facet && std::abs(mine.t - theirs.t) > 2e-5)) {
                    fail(std::string("a ray at ") + kNames[object] + " meets " + name_of(my_object) + " here and " +
                         name_of(their_object) + " in the file, distance " + std::to_string(mine.t) + " and " + std::to_string(theirs.t));
                } else if (mine.facet) {
                    const Vec n = unit(cross(theirs.triangle->e1, theirs.triangle->e2));
                    if (dot(n, mine.facet->normal) < 0.999999) fail(std::string(kNames[my_object]) + " faces another way in the file");
                    if (mine.facet->two_sided != theirs.triangle->material->double_sided) fail(std::string(kNames[my_object]) + ": one side or two?");
                }
            }
        }
    });
    for (int object = 0; object < kObjects; ++object) {
        if (hits_of[object] < 500) fail(std::string("too few rays met ") + kNames[object]);
    }

    // 2. A coarse grid of each pose's pixels: seen object, place, shadow, and
    // the renderer's camera sends the place back to the same pixel.
    for (const Pose& pose : poses) {
        const Camera camera(pose, 1280, 720);
        const CameraPose theirs = {.position = {float(pose.x), float(pose.y), float(pose.z)}, .yaw = float(pose.yaw), .pitch = float(pose.pitch)};
        const glm::mat4 view_proj = camera_projection(theirs.fov_y, 1280.0f / 720.0f) * camera_view(theirs);
        for_rows(45, [&](int row) {
            const int y = row * 16 + 4;
            for (int x = 7; x < 1280; x += 16) {
                const Pixel mine = expected_at(scene, camera, x + 0.5, y + 0.5);
                const Vec ray = camera.ray(x + 0.5, y + 0.5);
                const Nearest seen = nearest(camera.eye, ray, kNearPlane, true, nullptr);
                const int object = seen.triangle ? seen.triangle->object : kSky;
                int value = kSkyValue;
                const std::string where = " at pixel " + std::to_string(x) + "," + std::to_string(y);
                if (seen.triangle) {
                    Vec n = unit(cross(seen.triangle->e1, seen.triangle->e2));
                    if (dot(n, ray) > 0) n = n * -1;
                    const Vec p = camera.eye + ray * seen.t;
                    if (length(p - mine.position) > 1e-4 * (1 + seen.t * 0.01)) fail("different places" + where);
                    value = dot(n, to_sun()) > 0 && !nearest(p + n * 1e-6, to_sun(), 0, false, seen.triangle).triangle ? kLit : kDark;

                    const glm::vec4 clip = view_proj * glm::vec4(float(p.x), float(p.y), float(p.z), 1.0f);
                    const double px = (clip.x / clip.w * 0.5 + 0.5) * 1280, py = (clip.y / clip.w * 0.5 + 0.5) * 720;
                    if (std::abs(px - x - 0.5) > 0.02 || std::abs(py - y - 0.5) > 0.02) {
                        fail("the renderer's camera puts the place into another pixel" + where);
                    }
                }
                if (object != mine.object() || value != mine.value) {
                    fail(std::string("here ") + name_of(mine.object()) + " " + std::to_string(mine.value) + ", in the file " + name_of(object) +
                         " " + std::to_string(value) + where);
                }
            }
        });
    }
    std::printf("%d rays and %zu pixels compared with %zu triangles: %d differences\n", kRays * 3 * kObjects, poses.size() * 45 * 80, triangles.size(), failures);
    return failures == 0 ? 0 : 1;
}

// ---- Would these poses notice? ----------------------------------------------

bool parse_mode(const std::string& text, Mode& mode)
{
    const char* names[] = {"hard", "room", "speckle", "soft"};
    for (int i = 0; i < 4; ++i) {
        if (text == names[i]) {
            mode = static_cast<Mode>(i);
            return true;
        }
    }
    return false;
}

constexpr double kSoftSun = 4;   // degrees, for --catch: large, so that few pixels are enough

int check_catch(int breakage, const std::vector<std::string>& poses)
{
    const ShadowScene scene = make_scene();
    size_t caught = 0, judged = 0;
    bool all_ok = true;
    for (const std::string& text : poses) {   // <name>=<mode>:<pose>
        const size_t equals = text.find('='), colon = text.find(':');
        Job job = {.sun_size = kSoftSun, .quiet = true};
        Pose pose;
        if (equals == std::string::npos || colon == std::string::npos || colon < equals ||
            !parse_mode(text.substr(equals + 1, colon - equals - 1), job.mode) || !parse_pose(text.substr(colon + 1), pose)) {
            std::printf("not a pose: %s\n", text.c_str());
            return 2;
        }
        if (breakage != 0 && kBreakages[breakage].soft != (job.mode == Mode::Soft)) continue;
        const Camera camera(pose, 1280, 720);
        const Expected expected = expect_picture(scene, camera);
        const Picture picture = simulate(scene, camera, expected, breakage, job.mode == Mode::Soft ? kSoftSun : 0);
        const Verdict v = judge(scene, camera, expected, picture, job);
        std::printf("  %-10s %-6s %7zu wrong, %5.2f %% left out\n", text.substr(0, equals).c_str(), v.ok ? "passes" : "fails", v.wrong,
                    100.0 * static_cast<double>(v.skipped) / (1280.0 * 720.0));
        ++judged;
        all_ok = all_ok && v.ok;
        // Enough that the next compiler or GPU does not round them away.
        if (v.wrong >= 50) ++caught;
    }
    const bool ok = judged > 0 && (breakage == 0 ? all_ok : caught > 0);
    std::printf("%s: %s: %zu of %zu poses notice\n", ok ? "ok" : "FAIL", kBreakages[breakage].name, caught, judged);
    return ok ? 0 : 1;
}

int usage()
{
    std::printf("usage: check_shadows <visibility.png> <x,y,z,yaw,pitch> [--mode hard|room|speckle|soft] [--max-skipped <percent>] [--sun-size <degrees>]\n"
                "       check_shadows --simulate <N> --out <file.png> <pose> [--mode soft --sun-size <degrees>] [--size <W>x<H>]\n"
                "       check_shadows --catch <N> <name>=<mode>:<pose>...\n"
                "       check_shadows --scene <shadow_scene.gltf> <pose>...\n"
                "N:\n");
    for (int i = 0; i < kBreakageCount; ++i) std::printf("  %2d %s\n", i, kBreakages[i].name);
    return 2;
}

}   // namespace

int main(int argc, char** argv)
{
    int simulated = -1, caught = -1, width = 1280, height = 720;
    std::string out, scene_file;
    std::vector<std::string> rest;
    Job job;
    for (int i = 1; i < argc; ++i) {
        const std::string option = argv[i];
        if (option.rfind("--", 0) != 0) {
            rest.push_back(option);
            continue;
        }
        if (++i == argc) return usage();
        const char* value = argv[i];
        char end = 0;
        bool ok = true;
        if (option == "--simulate") ok = std::sscanf(value, "%d%c", &simulated, &end) == 1 && simulated >= 0 && simulated < kBreakageCount;
        else if (option == "--catch") ok = std::sscanf(value, "%d%c", &caught, &end) == 1 && caught >= 0 && caught < kBreakageCount;
        else if (option == "--size") ok = std::sscanf(value, "%dx%d%c", &width, &height, &end) == 2 && width > 0 && height > 0 && width <= 8192 && height <= 8192;
        else if (option == "--max-skipped") ok = std::sscanf(value, "%lf%c", &job.max_skipped, &end) == 1;
        else if (option == "--sun-size") ok = std::sscanf(value, "%lf%c", &job.sun_size, &end) == 1 && job.sun_size > 0 && job.sun_size < 30;
        else if (option == "--mode") ok = parse_mode(value, job.mode);
        else if (option == "--out") out = value;
        else if (option == "--scene") scene_file = value;
        else ok = false;
        if (!ok) return usage();
    }
    if (caught >= 0) return rest.empty() ? usage() : check_catch(caught, rest);

    Pose pose;
    if (!scene_file.empty()) {
        std::vector<Pose> poses;
        for (const std::string& text : rest) {
            if (!parse_pose(text, pose)) return usage();
            poses.push_back(pose);
        }
        return check_scene(scene_file.c_str(), poses);
    }
    if ((job.mode == Mode::Soft) != (job.sun_size > 0)) return usage();   // one needs the other
    const ShadowScene scene = make_scene();
    if (simulated >= 0) {
        if (out.empty() || rest.size() != 1 || !parse_pose(rest[0], pose)) return usage();
        const Camera camera(pose, width, height);
        const Picture picture = simulate(scene, camera, expect_picture(scene, camera), simulated, job.sun_size);
        return write_png(out, picture.width, picture.height, picture.rgba.data()) ? 0 : 1;
    }

    if (rest.size() != 2 || !parse_pose(rest[1], pose)) return usage();
    uint32_t w = 0, h = 0;
    Picture picture;
    if (!read_image(rest[0], w, h, picture.rgba)) return 1;
    picture.width = static_cast<int>(w);
    picture.height = static_cast<int>(h);
    const std::filesystem::path file = rest[0];
    job.difference = file.parent_path() / (file.stem().string() + "_diff.png");
    const Camera camera(pose, picture.width, picture.height);
    const Verdict v = judge(scene, camera, expect_picture(scene, camera), picture, job);
    std::printf("%s\n", v.ok ? "shadows ok" : "shadows WRONG");
    return v.ok ? 0 : 1;
}
