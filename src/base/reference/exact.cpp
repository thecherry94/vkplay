#include "base/reference/exact.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace ref {

namespace {

struct Rule {
    std::vector<double> x, w;   // on [0, 1]
};

// Gauss and Legendre's points: exact for polynomials up to degree 2n - 1.
Rule gauss(int n)
{
    Rule rule;
    for (int i = 0; i < n; ++i) {
        double x = std::cos(kPi * (i + 0.75) / (n + 0.5)), slope = 0.0;
        for (int step = 0; step < 100; ++step) {
            double p = 1.0, before = 0.0;
            for (int k = 1; k <= n; ++k) {
                const double next = ((2.0 * k - 1.0) * x * p - (k - 1.0) * before) / k;
                before = p;
                p = next;
            }
            slope = n * (x * p - before) / (x * x - 1.0);
            const double change = p / slope;
            x -= change;
            if (std::abs(change) < 1e-15) break;
        }
        rule.x.push_back(0.5 * (1.0 - x));
        rule.w.push_back(1.0 / ((1.0 - x * x) * slope * slope));
    }
    return rule;
}

double schlick(double cosine)
{
    const double m = 1.0 - cosine;
    return m * m * m * m * m;
}

double squared_alpha(const Look& look)
{
    const double r = std::max(look.roughness, 0.045);
    return r * r * r * r;
}

// Share of light one scattering at a rough mirror loses, by the cosine it is
// seen under; and the average of that over all directions. Worked out once
// for each roughness, straight from its definition.
struct Loss {
    double a2 = 0.0, average = 0.0;
    std::vector<double> by_cosine;
    double at(double cosine) const
    {
        const double x = cosine * double(by_cosine.size() - 1);
        const size_t i = std::min(size_t(x), by_cosine.size() - 2);
        return glm::mix(by_cosine[i], by_cosine[i + 1], x - double(i));
    }
};
const Loss& loss_of(const Look& look);

}   // namespace

// book-begin: by-angles
dvec3 brdf_by_angles(const Look& look, double nv, double nl, double vl)
{
    if (look.lambert) return look.base / kPi;
    const double a2 = squared_alpha(look);
    const double vh = std::sqrt(std::max((1.0 + vl) / 2.0, 1e-300)), nh = std::min((nv + nl) / (2.0 * vh), 1.0);
    const double root = 1.0 + nh * nh * (a2 - 1.0);
    const double d_and_g = a2 / (kPi * root * root) * 0.5 /
                           (nl * std::sqrt(a2 + (1.0 - a2) * nv * nv) + nv * std::sqrt(a2 + (1.0 - a2) * nl * nl));
    const dvec3 f0 = 0.04 * (1.0 - look.metallic) + look.base * look.metallic;
    const dvec3 mirrored = (f0 + (1.0 - f0) * schlick(vh)) * d_and_g;
    // 0.96^2 (1 - rise in) (1 - rise out) * 21 / (20 * 0.96 pi)
    const dvec3 scattered = look.base * ((1.0 - look.metallic) * 1.008 * (1.0 - schlick(nl)) * (1.0 - schlick(nv)) / kPi);
    dvec3 again(0.0);
    if (look.kulla_conty && look.metallic > 0.0) {
        // Whatever is lost is sent out evenly, darker by the colour of the
        // reflections in between: f + f^2 (loss) + f^3 (loss)^2 + ... of what
        // gets out each time.
        const Loss& loss = loss_of(look);
        const dvec3 f = f0 * (20.0 / 21.0) + 1.0 / 21.0;   // Fresnel, averaged over all directions
        again = f * f * (1.0 - loss.average) / (1.0 - f * loss.average) *
                (look.metallic * loss.at(nv) * loss.at(nl) / (kPi * loss.average));
    }
    return mirrored + scattered + again;
}
// book-end: by-angles

namespace {

// What a small flat piece at y = 0 sends towards v, when nothing is in the
// way of sun and surroundings. n may lean (normal map); the plane does not.
// Adds up over heights (Gauss) and compass directions (evenly).
dvec3 lit_piece(const Look& look, dvec3 n, dvec3 v, const Settings& set, int heights, int turns)
{
    const double nv = glm::dot(n, v);
    dvec3 light(0.0);
    const dvec3 sun = to_sun(set);
    if (sun.y > 0.0 && glm::dot(n, sun) > 0.0) {
        light += brdf_by_angles(look, nv, glm::dot(n, sun), glm::dot(v, sun)) * set.sun_light * glm::dot(n, sun);
    }
    const Rule rule = gauss(heights);
    // The sky changes its formula at 0.02 above the horizon, and starts like
    // a square root: both are taken out of the rule's way.
    constexpr double kStep = 0.02;
    for (int part = 0; part < 2; ++part) {
        for (size_t i = 0; i < rule.x.size(); ++i) {
            const double s = rule.x[i];
            const double y = part == 0 ? kStep * s * s : kStep + (1.0 - kStep) * s;
            const double w = rule.w[i] * (part == 0 ? 2.0 * kStep * s : 1.0 - kStep);
            const double r = std::sqrt(1.0 - y * y);
            dvec3 ring(0.0);
            for (int k = 0; k < turns; ++k) {
                const double phi = 2.0 * kPi * (k + 0.5) / turns;
                const dvec3 l = {r * std::cos(phi), y, r * std::sin(phi)};
                const double nl = glm::dot(n, l);
                if (nl > 0.0) ring += brdf_by_angles(look, nv, nl, glm::dot(v, l)) * nl * surroundings_light(set.surroundings, l);
            }
            light += ring * (w * 2.0 * kPi / turns);
        }
    }
    return light;
}

// Adds up f(h) over microfacet normals h around +z, by the share of facets
// they stand for (which is what the pdf D (n.h) means). Finer towards the few
// that lean far: they see other things than the rest.
template <typename F>
dvec3 over_facets(double a2, int rings, int spokes, F f)
{
    dvec3 sum(0.0);
    for (int i = 0; i < rings; ++i) {
        const double q = (i + 0.5) / rings;
        const double u = 1.0 - q * q * q;
        const double z = std::sqrt((1.0 - u) / (1.0 + (a2 - 1.0) * u)), r = std::sqrt(a2 * u / (1.0 + (a2 - 1.0) * u));
        for (int k = 0; k < spokes; ++k) {
            const double phi = 2.0 * kPi * (k + 0.5) / spokes;
            sum += 3.0 * q * q * f(dvec3(r * std::cos(phi), r * std::sin(phi), z));
        }
    }
    return sum / double(rings * spokes);
}

// The mirrored part only, for any surroundings: light(l) with n = +z.
template <typename F>
dvec3 mirrored(const Look& look, dvec3 v, int rings, int spokes, F light)
{
    const double a2 = squared_alpha(look);
    const dvec3 f0 = 0.04 * (1.0 - look.metallic) + look.base * look.metallic;
    return over_facets(a2, rings, spokes, [&](dvec3 h) {
        const double vh = glm::dot(v, h);
        const dvec3 l = 2.0 * vh * h - v;
        if (vh <= 0.0 || l.z <= 0.0) return dvec3(0.0);
        // D F V (n.l) divided by the pdf D (n.h) / (4 (v.h))
        const double visible = 0.5 / (l.z * std::sqrt(a2 + (1.0 - a2) * v.z * v.z) + v.z * std::sqrt(a2 + (1.0 - a2) * l.z * l.z));
        return (f0 + (1.0 - f0) * schlick(vh)) * (visible * l.z * 4.0 * vh / h.z) * light(l);
    });
}

const Loss& loss_of(const Look& look)
{
    static std::vector<Loss> known;   // few; exact.cpp works in one thread
    const double a2 = squared_alpha(look);
    for (const Loss& l : known) {
        if (l.a2 == a2) return l;
    }
    Loss loss = {.a2 = a2};
    constexpr int kSteps = 400;
    const Look white = {dvec3(1.0), 1.0, look.roughness};
    for (int i = 0; i <= kSteps; ++i) {
        const double cosine = std::max(double(i) / kSteps, 1e-4);
        const dvec3 v = {std::sqrt(1.0 - cosine * cosine), 0.0, cosine};
        loss.by_cosine.push_back(1.0 - mirrored(white, v, 200, 64, [](dvec3) { return 1.0; }).x);
        loss.average += loss.by_cosine.back() * 2.0 * cosine / kSteps * (i == 0 || i == kSteps ? 0.5 : 1.0);
    }
    known.reserve(64);   // references to entries stay valid
    known.push_back(std::move(loss));
    return known.back();
}

}   // namespace

dvec3 uniform_albedo(const Look& look, double nv)
{
    if (look.lambert) return look.base;
    const dvec3 boundary = mirrored(look, {std::sqrt(1.0 - nv * nv), 0.0, nv}, 1024, 512, [](dvec3) { return 1.0; });
    return boundary + look.base * ((1.0 - look.metallic) * (0.96 * (1.0 - schlick(nv))));
}

// book-begin: squares
namespace {

struct Grid {
    std::vector<dvec2> at;     // -0.5 .. 0.5
    std::vector<double> w;
    explicit Grid(int n)
    {
        const Rule r = gauss(n);
        for (int i = 0; i < n; ++i) {
            for (int k = 0; k < n; ++k) {
                at.push_back({r.x[i] - 0.5, r.x[k] - 0.5});
                w.push_back(r.w[i] * r.w[k]);
            }
        }
    }
};

// Light leaving x on one square, seen under direction v (z: along the
// square's normal), when the other sends from(k) from each of its points.
template <typename F>
dvec3 gathered(const Look& look, dvec3 glow, const Grid& grid, dvec2 x, dvec3 v, F from)
{
    dvec3 light = glow;
    for (size_t k = 0; k < grid.at.size(); ++k) {
        const dvec3 to = {grid.at[k] - x, 1.0};
        const double r2 = glm::dot(to, to);
        const dvec3 l = to / std::sqrt(r2);
        // cosine here * cosine there / distance^2, both cosines are l.z
        light += brdf_by_angles(look, v.z, l.z, glm::dot(v, l)) * (grid.w[k] * l.z * l.z / r2) * from(k);
    }
    return light;
}

}   // namespace

// The unknowns are the light from every grid point of one square to every
// grid point of the other. Each round of the loop adds one more bounce.
std::vector<dvec3> lower_square_light(const FacingSquares& s, const std::vector<SquareSpot>& spots)
{
    const Grid grid(s.points);
    const size_t n = grid.at.size();
    std::vector<dvec3> up(n * n, s.lower_glow), down(n * n, s.upper_glow);   // up[i * n + k]: from i below to k above
    const auto between = [&](dvec2 from, dvec2 to) { return glm::normalize(dvec3(to - from, 1.0)); };
    double change = 1.0;
    while (change > 1e-12) {
        change = 0.0;
        const auto round = [&](const Look& look, dvec3 glow, std::vector<dvec3>& mine, const std::vector<dvec3>& other) {
            for (size_t i = 0; i < n; ++i) {
                for (size_t j = 0; j < n; ++j) {
                    const dvec3 light = gathered(look, glow, grid, grid.at[i], between(grid.at[i], grid.at[j]),
                                                 [&](size_t k) { return other[k * n + i]; });
                    const dvec3 step = glm::abs(light - mine[i * n + j]);
                    change = std::max({change, step.x, step.y, step.z});
                    mine[i * n + j] = light;
                }
            }
        };
        round(s.lower, s.lower_glow, up, down);
        round(s.upper, s.upper_glow, down, up);
    }
    // From the grid to the points asked for: one more gathering above, one below.
    std::vector<dvec3> result, to_point(n);
    for (const auto& [at, v] : spots) {
        for (size_t k = 0; k < n; ++k) {
            to_point[k] = gathered(s.upper, s.upper_glow, grid, grid.at[k], between(grid.at[k], at), [&](size_t i) { return up[i * n + k]; });
        }
        result.push_back(gathered(s.lower, s.lower_glow, grid, at, v, [&](size_t k) { return to_point[k]; }));
    }
    return result;
}
// book-end: squares

double facing_squares_form_factor(int points)
{
    const Grid grid(points);
    double sum = 0.0;
    for (size_t i = 0; i < grid.at.size(); ++i) {
        for (size_t k = 0; k < grid.at.size(); ++k) {
            const dvec2 d = grid.at[i] - grid.at[k];
            const double r2 = glm::dot(d, d) + 1.0;
            sum += grid.w[i] * grid.w[k] / (kPi * r2 * r2);
        }
    }
    return sum;
}

// book-begin: sphere
// A straight line through a sphere meets the wall under the same angle at
// both ends. So the light leaving under an angle depends on that angle alone,
// and it is what arrives, from everywhere, under theirs: one unknown function
// of one number.
dvec3 inside_sphere_light(const Look& look, dvec3 glow, double nv)
{
    if (look.lambert) return glow / (1.0 - look.base);   // 1 + rho + rho^2 + ...
    const Rule rule = gauss(64);
    constexpr int kTurns = 256;
    const size_t n = rule.x.size();
    // Share of the light from the ring at nl that is sent on towards nv.
    const auto share = [&](double out, size_t k) {
        const double in = rule.x[k];
        const double r = std::sqrt((1.0 - out * out) * (1.0 - in * in));
        dvec3 sum(0.0);
        for (int i = 0; i < kTurns; ++i) sum += brdf_by_angles(look, out, in, out * in + r * std::cos(2.0 * kPi * (i + 0.5) / kTurns));
        return sum * (2.0 * kPi / kTurns * rule.w[k] * in);
    };
    std::vector<dvec3> shares(n * n), light(n, glow);
    for (size_t i = 0; i < n; ++i) {
        for (size_t k = 0; k < n; ++k) shares[i * n + k] = share(rule.x[i], k);
    }
    const auto gather = [&](auto weight) {
        dvec3 sum = glow;
        for (size_t k = 0; k < n; ++k) sum += weight(k) * light[k];
        return sum;
    };
    for (int bounce = 0; bounce < 400; ++bounce) {
        std::vector<dvec3> next(n);
        for (size_t i = 0; i < n; ++i) next[i] = gather([&](size_t k) { return shares[i * n + k]; });
        light = next;
    }
    return gather([&](size_t k) { return share(nv, k); });
}
// book-end: sphere

// ---- The scenes and where to look at them -------------------------------------

namespace {

constexpr dvec3 kDark = dvec3(0.0);

struct Tile {
    Look look;
    dvec3 normal = {0, 1, 0};
};

double decoded(int stored)
{
    const double v = stored / 255.0;
    return std::pow((v + 0.055) / 1.055, 2.4);
}

// The tiles as they lie, first row at -Z.
std::vector<Tile> floor_tiles()
{
    const double side = 171 / 127.5 - 1.0, rest = 128 / 127.5 - 1.0, up = 247 / 127.5 - 1.0;
    // A normal map's x points along the texture's u, which is +X here, its y
    // up in the picture, which is -Z.
    const dvec3 leaning_u = glm::normalize(dvec3(side, up, -rest)), leaning_up = glm::normalize(dvec3(rest, up, -side));
    return {
        {{dvec3(0.5), 0.0, 1.0}},
        {{dvec3(0.9), 0.0, 0.5}},
        {{{0.8, 0.2, 0.1}, 0.0, 0.3}},
        {{dvec3(0.0), 0.0, 0.2}},
        {{dvec3(1.0), 1.0, 0.3}},
        {{{1.0, 0.77, 0.34}, 1.0, 0.2}},
        {{dvec3(0.9), 1.0, 0.6}},
        {{dvec3(0.9), 1.0, 1.0}},
        {{{0.3, 0.6, 0.9}, 0.5, 0.5}},
        {{dvec3(0.8), 0.0, 0.6}, leaning_u},
        {{dvec3(0.9), 1.0, 0.3}, leaning_up},
        {{{decoded(188), decoded(128), decoded(64)}, 0.2, 0.6}},
    };
}

// The normal a viewer at v sees on a flat piece at y = 0 whose normal map says
// n: what it mirrors to rises by at least h (1 - h) / 4, h being the height of
// v (the rule is explained at seen_normal in pbr.slang). Leaning by an angle a, a normal
// mirrors to the height r * cos(2a - turn), solved here for a.
dvec3 seen_from(dvec3 v, dvec3 n)
{
    n.y = std::abs(n.y);
    const double least = v.y * (1.0 - v.y) / 4.0;
    if (2.0 * glm::dot(n, v) * n.y - v.y >= least) return n;
    const dvec3 lean = glm::normalize(dvec3(n.x, 0.0, n.z));
    const double s = glm::dot(lean, v), r = std::hypot(v.y, s), turn = std::atan2(s, v.y);
    const double a = 0.5 * (turn + std::acos(least / r));
    return dvec3(0.0, std::cos(a), 0.0) + std::sin(a) * lean;
}

void add_floor_probes(ExactScene& scene)
{
    const std::vector<Tile> tiles = floor_tiles();
    // Steep, and flat with the sun's mirror image nearly in line.
    const dvec3 views[2] = {glm::normalize(dvec3(0.3, 1.0, 0.4)), glm::normalize(dvec3(-0.8, 0.5, -0.5))};
    for (int i = 0; i < 12; ++i) {
        const dvec3 at = {i % 4 - 1.4, 0.0, i / 4 - 1.1};
        for (int k = 0; k < 2; ++k) {
            if (glm::dot(tiles[i].normal, views[k]) <= 0.0) continue;
            Tile t = tiles[i];
            t.look.kulla_conty = scene.settings.material.multi_scatter == MultiScatter::KullaConty;
            scene.probes.push_back({std::format("tile {} view {}", i, k), at + 3.0 * views[k], -views[k],
                                    lit_piece(t.look, seen_from(views[k], t.normal), views[k], scene.settings, 300, 900)});
        }
    }
}

void add_furnace_probes(ExactScene& scene)
{
    const dvec3 eye = {0.2, 1.8, 3.0};
    const struct {
        const char* name;
        dvec3 at;
    } targets[] = {{"plastic box, side", {-1.2, 0.6, 0.0}}, {"plastic box, top", {-1.2, 1.0, 0.0}}, {"metal box, side", {-0.1, 0.5, -0.6}},
                   {"metal box, top", {-0.1, 0.9, -0.6}}, {"inside plastic, bottom", {1.1, 0.15, -0.1}}, {"inside plastic, wall", {1.0, 0.6, -0.35}},
                   {"inside metal, bottom", {0.1, -0.95, 0.3}}, {"inside metal, wall", {0.1, -0.7, 0.0}}};
    // The loss of one bounce, at the steepest angle in use, times a few bounces.
    for (const auto& t : targets) {
        scene.probes.push_back({t.name, eye, glm::normalize(t.at - eye), dvec3(1.0), 3e-4});
    }
}

void add_sphere_probes(ExactScene& scene, bool lambert)
{
    const Look look = {{0.5, 0.3, 0.7}, 0.0, 1.0, lambert};
    const dvec3 glow = {0.5, 0.7, 0.3};
    // From outside the middle, to meet the wall at many angles.
    const dvec3 eye = {0.6, 0.3, 0.2};
    const dvec3 ways[] = {{1, 0.3, 0.2}, {-1, 0.1, 0.3}, {0.1, 1, -0.4}, {-0.3, 0.2, 1}, {0.2, -1, 0.9}, {-0.4, 0.9, -0.1}};
    for (int i = 0; i < 6; ++i) {
        const dvec3 d = glm::normalize(ways[i]);
        const double b = glm::dot(eye, d), t = -b + std::sqrt(b * b - glm::dot(eye, eye) + 1.0);
        const double nv = glm::dot(eye + t * d, d);
        // The answer is that of a round sphere. Of 1280 facets it is up to
        // 0.22 % off (measured; 0.02 % with 5120). A material without angles
        // does not care about the shape.
        scene.probes.push_back({std::format("way {}, cosine {:.2f}", i, nv), eye, d, inside_sphere_light(look, glow, nv), lambert ? 0.0 : 3e-3});
    }
}

void add_square_probes(ExactScene& scene, bool lambert)
{
    const FacingSquares s = {.lower = {{0.8, 0.5, 0.3}, 0.0, 1.0, lambert}, .upper = {{0.6, 0.9, 0.8}, 0.0, 0.8, lambert},
                             .lower_glow = {0.1, 0.2, 0.4}, .upper_glow = {1.0, 0.5, 0.2}};
    // Points of the lower square, seen past the upper one's edge.
    const dvec3 eye = {0.7, 0.9, 1.6};
    std::vector<SquareSpot> spots;
    for (dvec2 at : {dvec2(0.0, 0.0), dvec2(0.4, 0.4), dvec2(-0.45, -0.3), dvec2(0.1, -0.45)}) {
        const dvec3 v = glm::normalize(eye - dvec3(at.x, 0.0, at.y));
        spots.push_back({at, {v.x, v.z, v.y}});   // the square's own axes: x, the scene's z, and up
    }
    const std::vector<dvec3> light = lower_square_light(s, spots);
    for (size_t i = 0; i < spots.size(); ++i) {
        const auto& [at, v] = spots[i];
        scene.probes.push_back({std::format("at {}, {}", at.x, at.y), eye, -dvec3(v.x, v.z, v.y), light[i]});
    }
}

void add_mirror_probes(ExactScene& scene)
{
    const Look metal = {{0.9, 0.6, 0.3}, 1.0, 0.0};
    const dvec3 colours[4] = {{1, 0.1, 0.1}, {0.1, 2, 0.1}, {0.1, 0.1, 3}, {1, 1, 0.1}};
    const dvec3 eye = {0.0, 1.2, 1.2};
    for (int i = 0; i < 4; ++i) {
        // The middle of a colour, mirrored below the ground: aim there.
        const dvec3 aim = {i % 2 - 0.5, -(0.7 + i / 2), -1.5};
        const dvec3 v = glm::normalize(eye - aim);
        const dvec3 at = eye - v * (eye.y / v.y);
        const dvec3 light = mirrored(metal, {v.x, v.z, v.y}, 4000, 512, [&](dvec3 l) {
            const dvec3 w = {l.x, l.z, l.y};
            if (w.z >= 0.0) return kDark;
            const dvec3 p = at + w * ((-1.5 - at.z) / w.z);
            if (std::abs(p.x) > 1.0 || p.y < 0.2 || p.y > 2.2) return kDark;
            return colours[(p.x >= 0.0 ? 1 : 0) + (p.y >= 1.2 ? 2 : 0)];
        });
        scene.probes.push_back({std::format("colour {} in the mirror", i), eye, -v, light, 2e-5});
    }
}

// A third way to say what glass does: by the angles outside and inside, and by
// adding up the bounces between the two faces one by one.
double pane_share(double cosine, double refraction)
{
    const double out = std::acos(std::min(std::abs(cosine), 1.0)), in = std::asin(std::sin(out) / refraction);
    double all = 0.0;
    for (const bool along : {true, false}) {
        double f = std::pow((refraction - 1.0) / (refraction + 1.0), 2.0);       // straight on
        if (out > 1e-6) f = std::pow(along ? std::sin(out - in) / std::sin(out + in) : std::tan(out - in) / std::tan(out + in), 2.0);
        double sum = f, inside = (1.0 - f) * f;
        for (int bounce = 0; bounce < 200; ++bounce) {
            sum += inside * (1.0 - f);
            inside *= f * f;
        }
        all += 0.5 * sum;
    }
    return all;
}

// book-begin: pane-probes
void add_pane_probes(ExactScene& scene, const std::string& which)
{
    const dvec3 tint = {0.9, 0.6, 0.3};
    const Look ground = {{0.5, 0.4, 0.3}, 0.0, 1.0};
    if (which == "sun") {
        // Direct light only: the sun, once through the pane; seen from below
        // it, and from above through the pane once more.
        scene.settings.sun_light = {3.0, 2.88, 2.7};
        scene.settings.bounces = 1;
        const dvec3 sun = to_sun(scene.settings);
        const dvec3 falls = tint * (1.0 - pane_share(sun.y, 1.5));
        for (const dvec3 eye : {dvec3(0.5, 0.6, 0.7), dvec3(-0.9, 0.3, 0.2), dvec3(0.4, 2.5, 1.0), dvec3(-2.0, 1.8, -0.5)}) {
            const dvec3 v = glm::normalize(eye);
            const dvec3 seen = eye.y > 1.0 ? tint * (1.0 - pane_share(v.y, 1.5)) : dvec3(1.0);
            const dvec3 light = brdf_by_angles(ground, v.y, sun.y, glm::dot(v, sun)) * scene.settings.sun_light * sun.y * falls * seen;
            scene.probes.push_back({std::format("from height {}", eye.y), eye, -v, light, 2e-5});
        }
    } else if (which == "wall") {
        // Between two panes light goes back and forth: (1 - a) (1 - b) (1 + a b + ...).
        const dvec3 glow = {2.0, 1.0, 0.5};
        for (const dvec3 d : {dvec3(0, 0, -1), dvec3(0.1, 0.3, -1), dvec3(0.0, -0.6, -1)}) {
            const dvec3 way = glm::normalize(d);
            const double a = pane_share(way.z, 1.5), b = pane_share(way.z, 1.8);
            for (const bool both : {false, true}) {
                const double passes = both ? (1.0 - a) * (1.0 - b) / (1.0 - a * b) : 1.0 - a;
                const dvec3 at = {both ? 99.0 : 101.0, 0.0, -1.5};
                // Black metal mirrors a little of what the panes throw back at it.
                scene.probes.push_back({std::format("{}, cosine {:.2f}", both ? "two panes" : "one pane", -way.z), at - way * 2.0, way, glow * passes, 5e-4});
            }
        }
    } else if (which == "white") {
        scene.settings.surroundings = {true, dvec3(1.0)};
        for (const dvec3 d : {dvec3(0, 0, -1), dvec3(0, 0.5, 1), dvec3(0, -2, -1), dvec3(0, 6, 1)}) {
            const dvec3 way = glm::normalize(d);
            const double mirrors = pane_share(way.z, 1.33);
            // Seen as flat as in the last one, a mirror this smooth still loses a little.
            scene.probes.push_back({std::format("alone, cosine {:.2f}", std::abs(way.z)), dvec3(200, 0, 0) - way * 3.0, way, mirrors + (1.0 - mirrors) * tint, 2e-4});
        }
    } else {
        // The lamp's square as seen from a point of the ground, piece by piece.
        scene.settings.bounces = 1;
        const Rule rule = gauss(24);
        for (const dvec3 at : {dvec3(300, 0, 0), dvec3(299.6, 0, 0.3)}) {
            const dvec3 eye = {300.3, 0.7, 0.9}, v = glm::normalize(eye - at);
            dvec3 light(0.0);
            for (size_t i = 0; i < rule.x.size(); ++i) {
                for (size_t k = 0; k < rule.x.size(); ++k) {
                    const dvec3 to = dvec3(299.5 + rule.x[i], 2.0, rule.x[k] - 0.5) - at, l = glm::normalize(to);
                    light += brdf_by_angles(ground, v.y, l.y, glm::dot(v, l)) * dvec3(8, 6, 4) * tint *
                             ((1.0 - pane_share(l.y, 1.5)) * l.y * l.y / glm::dot(to, to) * rule.w[i] * rule.w[k]);
                }
            }
            scene.probes.push_back({std::format("ground at {}", at.x), eye, -v, light, 2e-5});
        }
    }
}
// book-end: pane-probes

// book-begin: clear-probes
// The share that one face of a body throws back, from the halves of the light by Snell's law
// alone, as Fresnel found them. `inside`: the angle there, `refraction`: of the body.
double face_from_inside(double inside, double refraction)
{
    const double sine = refraction * std::sin(inside);
    if (sine >= 1.0) return 1.0;
    const double n = refraction, c = std::cos(inside), o = std::sqrt(1.0 - sine * sine);
    return 0.5 * (std::pow((n * c - o) / (n * c + o), 2.0) + std::pow((c - n * o) / (c + n * o), 2.0));
}

void add_clear_probes(ExactScene& scene, const std::string& which)
{
    // What a centimetre leaves; the metres along the way decide.
    const auto left = [](dvec3 clearness, double metres) { return glm::exp(glm::log(clearness) * 100.0 * metres); };
    if (which == "slab") {
        // A wall of two colours behind a slab 30 cm thick. The slab shifts what one sees: each ray
        // would meet the other colour if it went straight on. Light that goes back and forth
        // inside comes out further on, and that much is always on the other colour.
        const dvec3 clearness = {0.99, 0.97, 0.94}, close_by = {2, 1, 0.5}, remote = {0.5, 1, 3};
        for (const double degrees : {20.0, 45.0, 65.0}) {
            for (const double side : {1.0, -1.0}) {
                const double out = glm::radians(degrees), in = std::asin(std::sin(out) / 1.5), thick = 0.3;
                const dvec3 way = {side * std::sin(out), 0.0, -std::cos(out)};
                const double shift = thick * (std::tan(out) - std::tan(in));
                // From the wall backwards: half the shift beyond the line between the colours if nothing bent it.
                const dvec3 eye = dvec3(side * 0.5 * shift, 0.0, -2.0) - way * (3.0 / std::cos(out));
                const double f = face_from_inside(in, 1.5);
                const dvec3 through = left(clearness, thick / std::cos(in)), again = f * f * through * through;
                const dvec3 first = side > 0.0 ? close_by : remote, later = side > 0.0 ? remote : close_by;
                const dvec3 light = (1.0 - f) * (1.0 - f) * through * (first + later * again / (1.0 - again));
                scene.probes.push_back({std::format("at {} degrees, {}", degrees, side > 0.0 ? "to the right" : "to the left"), eye, way, light, 5e-4});
            }
        }
    } else if (which == "white") {
        // In light that is the same from everywhere glass without a tint cannot be seen: whatever
        // it bends or throws back, the same light comes from there. (Near the rim of the ball a few
        // paths never get out: it is made of triangles whose normals pretend to be round.)
        scene.settings.surroundings = {true, dvec3(1.0)};
        for (const dvec3 at : {dvec3(100, 0, 0), dvec3(103, 0, 0)}) {
            for (const dvec3 d : {dvec3(0.1, 0.05, -1), dvec3(0.35, -0.2, -0.9), dvec3(-0.4, 0.3, 0.8)}) {
                const dvec3 way = glm::normalize(d), aside = glm::normalize(glm::cross(way, dvec3(0, 1, 0)));
                for (const double off : {0.0, 0.15, 0.3}) {
                    scene.probes.push_back({std::format("{} cm beside the middle at {}", off * 100, at.x), at - way * 2.0 + aside * off, way, dvec3(1.0), 1e-6});
                }
            }
        }
    } else if (which == "glow") {
        // Something that glows in the water: what gets out is spread over more directions
        // than it had inside, so it is weaker by n * n, not only by what the surface keeps.
        const dvec3 clearness = {0.985, 0.995, 0.999}, glow = {3, 2, 1};
        for (const double degrees : {0.0, 40.0, 70.0}) {
            const double out = glm::radians(degrees), in = std::asin(std::sin(out) / 1.33);
            const dvec3 way = {std::sin(out), -std::cos(out), 0.0};
            scene.probes.push_back({std::format("seen at {} degrees", degrees), dvec3(500, 0, 0) - way * 1.5, way,
                                    glow * (1.0 - face_from_inside(in, 1.33)) * left(clearness, 0.4 / std::cos(in)) / (1.33 * 1.33), 1e-3});
        }
    } else {
        // The bottom of a wide pool, 40 cm deep. Light enters through every spot of the surface,
        // is squeezed into a cone, and what the bottom sends back upwards too flat never gets out.
        // All of it is a sum over the angle to the vertical, in the water.
        const double n = 1.33, deep = 0.4;
        const dvec3 clearness = {0.985, 0.995, 0.999}, bottom = {0.8, 0.6, 0.4};
        const Rule rule = gauss(400);
        const double critical = std::asin(1.0 / n);
        dvec3 returned(0.0), sky(0.0);
        for (size_t i = 0; i < rule.x.size(); ++i) {
            for (const auto& [from, to] : {std::pair{0.0, critical}, std::pair{critical, 0.5 * kPi}}) {
                const double a = from + (to - from) * rule.x[i], w = (to - from) * rule.w[i] * 2.0 * std::sin(a) * std::cos(a);
                const double f = face_from_inside(a, n);
                const dvec3 way = left(clearness, deep / std::cos(a));
                returned += w * f * way * way;
                sky += w * (1.0 - f) * n * n * way;
            }
        }
        dvec3 falls = sky;                                  // divided by pi
        double around = 1.0;
        if (which.starts_with("sun")) {
            // A sun 20 degrees across, piece by piece; each keeps its own angle.
            scene.settings.sun_light = {3.0, 2.88, 2.7};
            scene.settings.sun_size = 20.0;
            scene.settings.sun_elevation = 50.0;
            const dvec3 sun = to_sun(scene.settings), x = glm::normalize(glm::cross(sun, dvec3(0, 1, 0))), y = glm::cross(sun, x);
            falls = dvec3(0.0);
            constexpr int kRings = 60, kSpokes = 120;
            for (int i = 0; i < kRings; ++i) {
                for (int k = 0; k < kSpokes; ++k) {
                    const double r = std::sqrt((i + 0.5) / kRings) * std::tan(glm::radians(10.0)), phi = 2.0 * kPi * (k + 0.5) / kSpokes;
                    const dvec3 l = glm::normalize(sun + r * (std::cos(phi) * x + std::sin(phi) * y));
                    const double in = std::asin(std::sqrt(1.0 - l.y * l.y) / n);
                    falls += scene.settings.sun_light * l.y * (1.0 - face_from_inside(in, n)) * left(clearness, deep / std::cos(in)) / (kPi * kRings * kSpokes);
                }
            }
            around = 0.0;
        } else {
            scene.settings.surroundings = {true, dvec3(1.0)};
        }
        const dvec3 sends = bottom * falls / (1.0 - bottom * returned);
        for (const double degrees : {0.0, 30.0, 60.0, 80.0}) {
            const double out = glm::radians(degrees), in = std::asin(std::sin(out) / n), f = face_from_inside(in, n);
            const dvec3 way = {std::sin(out), -std::cos(out), 0.0};
            scene.probes.push_back({std::format("seen at {} degrees", degrees), dvec3(300, 0, 0) - way * 1.5, way,
                                    f * around + (1.0 - f) * left(clearness, deep / std::cos(in)) * sends / (n * n), 1e-3});
        }
    }
}
// book-end: clear-probes

// book-begin: round-probes
// A pillar with eight sides, shaded as if it were round, in the sun and nothing else. Nothing of it can throw a shadow on anything else, so its light is
// that of a round one: it follows the blended normal, down to nothing where that turns away from the sun. The sun stands 10 degrees behind the first
// side and 10 before the opposite one: there a ray that started from the flat side would find nothing, and here it must not find too much.
void add_round_probes(ExactScene& scene)
{
    scene.settings.sun_light = {3.0, 2.88, 2.7};
    scene.settings.bounces = 1;
    const dvec3 sun = to_sun(scene.settings);
    const Look look = {{0.5, 0.4, 0.3}, 0.0, 0.6, scene.settings.material.lambert};
    const auto facing = [](double degrees) { return dvec3(std::sin(glm::radians(degrees)), 0.0, std::cos(glm::radians(degrees))); };
    for (const double side : {100.0, -80.0}) {              // which way it looks, counted from the sun
        for (const double leans : {-21.0, -15.0, -11.0, -5.0, 4.0, 12.0, 20.0}) {
            const double u = 0.5 + 0.5 * std::tan(glm::radians(leans)) / std::tan(glm::radians(22.5));     // the normals are blended along a straight line
            const double from = scene.settings.sun_azimuth + side;
            const dvec3 at = dvec3(100.0, 0.9 + 0.013 * leans, 0.0) + glm::mix(facing(from - 22.5), facing(from + 22.5), u) * 0.5, n = facing(from + leans);
            const dvec3 v = glm::normalize(facing(from + 14.0) + dvec3(0.0, 0.2, 0.0));
            const double height = glm::dot(n, sun);
            const dvec3 light = height > 0.0 ? brdf_by_angles(look, glm::dot(n, v), height, glm::dot(v, sun)) * scene.settings.sun_light * height : dvec3(0.0);
            scene.probes.push_back({std::format("side at {}, normal at {}", side, side + leans), at + v * 2.0, -v, light, 5e-4});       // the file keeps 24 bits of each number, and near the edge that is so much
        }
    }
}
// book-end: round-probes

// book-begin: leaf-probes
// The skin of a leaf mirrors on its own side only, so light that has come through is the difference between a surface of that colour and a black one.
void add_leaf_probes(ExactScene& scene, const std::string& which)
{
    const dvec3 green = {0.25, 0.5, 0.1}, tint = {1.4, 1.2, 0.5}, soil = {0.3, 0.25, 0.2}, red = {0.8, 0.2, 0.1};
    const double leaf = 0.4;
    if (which == "white") {
        // Without a skin all light comes back, on one side or the other. A white leaf vanishes; a coloured one shows both its colours at once.
        scene.settings.surroundings = {true, dvec3(1.0)};
        for (const dvec3 d : {dvec3(0, -1, 0), dvec3(0.3, 0.5, 1), dvec3(0, -0.02, 1)}) {
            const dvec3 way = glm::normalize(d);
            scene.probes.push_back({std::format("white, cosine {:.2f}", std::abs(way.y)), dvec3(200, 0, 0) - way * 3.0, way, dvec3(1.0)});
            scene.probes.push_back({std::format("red, cosine {:.2f}", std::abs(way.y)), dvec3(300, 0, 0) - way * 3.0, way, red * ((1.0 - leaf) + leaf * tint)});
        }
        return;
    }
    scene.settings.sun_light = {3.0, 2.88, 2.7};
    scene.settings.bounces = 1;
    const dvec3 sun = to_sun(scene.settings), arrives = scene.settings.sun_light * sun.y;
    const bool lambert = scene.settings.material.lambert;
    const Look above = {green * (1.0 - leaf), 0.0, 0.5, lambert}, below = {green * tint * leaf, 0.0, 0.5, lambert}, black = {dvec3(0.0), 0.0, 0.5, lambert};
    for (const dvec3 eye : {dvec3(0.5, 0.6, 0.7), dvec3(-0.9, 0.2, 0.2), dvec3(0.4, -0.9, 0.3), dvec3(-2.0, -0.4, -0.5)}) {
        const dvec3 v = glm::normalize(eye);
        const double height = std::abs(v.y), between = glm::dot(dvec3(v.x, height, v.z), sun);
        const dvec3 light = v.y > 0.0 ? brdf_by_angles(above, height, sun.y, between) : brdf_by_angles(below, height, sun.y, between) - brdf_by_angles(black, height, sun.y, between);
        scene.probes.push_back({std::format("leaf from height {}", eye.y), eye, -v, light * arrives, 2e-5});
    }
    for (const double height : {1.0, 0.02}) {               // a floor without a skin is as bright from everywhere
        const dvec3 eye = {100.3, height, 0.9};
        scene.probes.push_back({std::format("soil from height {}", height), eye, glm::normalize(dvec3(100, 0, 0) - eye), soil / kPi * arrives, 2e-5});
    }
}
// book-end: leaf-probes

}   // namespace

const std::vector<std::string> kExactScenes = {"floor",          "floor_uniform", "floor_corrected", "furnace",         "sphere",
                                               "sphere_lambert", "squares",       "squares_lambert", "mirror",
                                               "panes_sun",      "panes_wall",    "panes_white",     "panes_lamp",
                                               "clear_slab",     "clear_white",   "clear_glow",      "clear_pool_lambert", "clear_sun_lambert",
                                               "leaves_sun",     "leaves_white",  "round",           "round_lambert"};

bool exact_scene(const std::string& name, ExactScene& out)
{
    if (std::find(kExactScenes.begin(), kExactScenes.end(), name) == kExactScenes.end()) return false;
    out = {};
    out.file = name.substr(0, name.find('_'));
    out.settings.material.lambert = name.ends_with("_lambert");
    if (out.file != "floor") {
        out.settings.sun_light = kDark;
        out.settings.surroundings = {true, out.file == "furnace" ? dvec3(1.0) : kDark};
    }
    if (name == "floor") {
        add_floor_probes(out);
    } else if (name == "floor_uniform") {
        out.settings.surroundings = {true, dvec3(0.7, 0.8, 1.0)};
        add_floor_probes(out);
    } else if (name == "floor_corrected") {
        out.settings.material.multi_scatter = MultiScatter::KullaConty;
        add_floor_probes(out);
    } else if (out.file == "furnace") {
        add_furnace_probes(out);
    } else if (out.file == "sphere") {
        add_sphere_probes(out, out.settings.material.lambert);
    } else if (out.file == "squares") {
        add_square_probes(out, out.settings.material.lambert);
    } else if (out.file == "panes") {
        add_pane_probes(out, name.substr(6));
    } else if (out.file == "leaves") {
        add_leaf_probes(out, name.substr(7));
    } else if (out.file == "round") {
        add_round_probes(out);
    } else if (out.file == "clear") {
        add_clear_probes(out, name.substr(6));
    } else {
        add_mirror_probes(out);
    }
    return true;
}

}   // namespace ref
