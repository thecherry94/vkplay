#include "base/reference/material.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ref {

namespace {

constexpr double kF0 = 0.04;             // non-metals seen straight on
constexpr double kMinRoughness = 0.045;

double fresnel_rise(double cosine)
{
    return std::pow(1.0 - std::clamp(cosine, 0.0, 1.0), 5.0);
}

// Smith's Lambda for GGX: how much masking a direction suffers.
double lambda(double cosine, double alpha)
{
    const double tan2 = std::max(0.0, 1.0 - cosine * cosine) / (cosine * cosine);
    return 0.5 * (std::sqrt(1.0 + alpha * alpha * tan2) - 1.0);
}


// MultiScatter::Renderer: the numbers of lost_share and mean_lost_share in pbr.slang.
double fitted_loss(double cosine, double r)
{
    constexpr double kFit[5][5] = {{-0.26, 2.443, -6.238, 9.497, -1.498},
                                   {-0.766, 15.567, -48.078, 45.915, -29.408},
                                   {5.226, -33.144, 60.0, 3.27, 32.103},
                                   {-13.21, 60.0, -57.079, -60.0, -50.188},
                                   {8.461, -36.724, 16.91, 37.86, 60.0}};
    const double t = cosine / (cosine + r * r);
    double sum = 0.0;
    for (int i = 0; i < 5; ++i) {
        for (int k = 0; k < 5; ++k) sum += kFit[i][k] * std::pow(t, i) * std::pow(r, k);
    }
    return std::max(t * (1.0 - t) * sum, 0.0);
}

double fitted_mean_loss(double r)
{
    return std::pow(r, 4) * (3.947 - 5.25 * r + 1.891 * r * r);
}

// Normals facing along h (GGX), with the sine from a cross product.
double ggx(dvec3 n, dvec3 h, double alpha)
{
    if (glm::dot(n, h) <= 0.0) return 0.0;
    const dvec3 x = glm::cross(n, h);
    const double nh = glm::dot(n, h);
    const double d = glm::dot(x, x) + alpha * alpha * nh * nh;
    return alpha * alpha / (kPi * d * d);
}

// single_scatter_albedo for all roughnesses, tabulated once: rows of equal
// alpha, columns of equal cosine.
constexpr int kAlphas = 128, kCosines = 128;
struct AlbedoTable {
    std::array<std::array<double, kCosines + 1>, kAlphas + 1> albedo;
    std::array<double, kAlphas + 1> average;
};

const AlbedoTable& albedo_table()
{
    static const AlbedoTable table = [] {
        AlbedoTable t;
        for (int a = 0; a <= kAlphas; ++a) {
            const double alpha = std::max(a / double(kAlphas), 0.002);
            double sum = 0.0, weight = 0.0;
            for (int c = 0; c <= kCosines; ++c) {
                const double nv = std::max(c / double(kCosines), 1e-3);
                const dvec3 v = {std::sqrt(1.0 - nv * nv), 0.0, nv};
                // Over microfacet normals h, spread by D(h) (n.h): what is
                // left to add up is G (v.h) / ((n.v) (n.h)).
                constexpr int kRings = 96, kSpokes = 32;
                double e = 0.0;
                for (int i = 0; i < kRings; ++i) {
                    // Finer towards the few that lean far: at grazing
                    // angles and small alpha they decide the result.
                    const double q = (i + 0.5) / kRings, u = 1.0 - q * q * q;
                    const double nh = std::sqrt((1.0 - u) / (1.0 + (alpha * alpha - 1.0) * u)), sh = std::sqrt(1.0 - nh * nh);
                    for (int k = 0; k < kSpokes; ++k) {
                        const double phi = 2.0 * kPi * (k + 0.5) / kSpokes;
                        const dvec3 h = {sh * std::cos(phi), sh * std::sin(phi), nh};
                        const double vh = glm::dot(v, h);
                        const double nl = 2.0 * vh * nh - nv;
                        if (vh > 0.0 && nl > 0.0) e += 3.0 * q * q * vh / (nv * nh * (1.0 + lambda(nv, alpha) + lambda(nl, alpha)));
                    }
                }
                t.albedo[a][c] = e / (kRings * kSpokes);
                // Trapezoid rule for 2 * integral of E(m) m dm.
                const double w = (c == 0 || c == kCosines ? 0.5 : 1.0) * 2.0 * nv;
                sum += w * t.albedo[a][c];
                weight += w;
            }
            t.average[a] = sum / weight;
        }
        return t;
    }();
    return table;
}

}   // namespace

double alpha_of(double roughness, const MaterialRules& rules)
{
    const double r = std::max(roughness, kMinRoughness);
    return rules.roughness_not_squared ? r : r * r;
}

double single_scatter_albedo(double nv, double alpha)
{
    const AlbedoTable& t = albedo_table();
    const double a = std::clamp(alpha, 0.0, 1.0) * kAlphas, c = std::clamp(nv, 0.0, 1.0) * kCosines;
    const int i = std::min(int(a), kAlphas - 1), k = std::min(int(c), kCosines - 1);
    return glm::mix(glm::mix(t.albedo[i][k], t.albedo[i][k + 1], c - k), glm::mix(t.albedo[i + 1][k], t.albedo[i + 1][k + 1], c - k), a - i);
}

double single_scatter_average(double alpha)
{
    const AlbedoTable& t = albedo_table();
    const double a = std::clamp(alpha, 0.0, 1.0) * kAlphas;
    const int i = std::min(int(a), kAlphas - 1);
    return glm::mix(t.average[i], t.average[i + 1], a - i);
}

// book-begin: brdf
dvec3 brdf(const Surface& s, dvec3 v, dvec3 l, const MaterialRules& rules)
{
    const double nv = glm::dot(s.n, v), nl = std::abs(glm::dot(s.n, l));
    const bool through = glm::dot(s.n, l) < 0.0;
    if (nv <= 0.0 || nl <= 0.0 || (through && !(s.leaf > 0.0))) return dvec3(0.0);
    const double leaf = rules.leaf_opaque ? 0.0 : s.leaf;
    const dvec3 base = through ? s.base * (rules.leaf_untinted ? dvec3(1.0) : s.leaf_tint) * leaf : s.base * (1.0 - leaf);
    if (rules.lambert) return base / kPi;
    if (s.bare) return base * ((1.0 - s.metallic) / kPi);

    // The boundary: D F G / (4 (n.l) (n.v)).
    const dvec3 h = glm::normalize(v + l);
    const double alpha = alpha_of(s.roughness, rules);
    const dvec3 f0 = glm::mix(dvec3(kF0), s.base, s.metallic);
    const dvec3 fresnel = f0 + (1.0 - f0) * fresnel_rise(glm::dot(v, h));
    const double g = 1.0 / (1.0 + lambda(nv, alpha) + lambda(nl, alpha));
    dvec3 boundary = fresnel * (ggx(s.n, h, alpha) * g / (4.0 * nl * nv));

    // What enters and comes out again, through the boundary twice.
    const double in = 1.0 - (kF0 + (1.0 - kF0) * fresnel_rise(nl));
    const double out = 1.0 - (kF0 + (1.0 - kF0) * fresnel_rise(nv));
    const dvec3 inside = base * ((1.0 - s.metallic) * in * out / (kPi * (1.0 - kF0) * (20.0 / 21.0)));
    if (through) return inside;         // the skin mirrors nothing to the other side

    if (rules.multi_scatter == MultiScatter::KullaConty && s.metallic > 0.0) {
        const double ev = single_scatter_albedo(nv, alpha), el = single_scatter_albedo(nl, alpha), avg = single_scatter_average(alpha);
        const dvec3 mean_fresnel = f0 + (1.0 - f0) / 21.0;
        const dvec3 again = mean_fresnel * mean_fresnel * avg / (1.0 - mean_fresnel * (1.0 - avg));
        boundary += again * (s.metallic * (1.0 - ev) * (1.0 - el) / (kPi * std::max(1.0 - avg, 1e-9)));
    } else if (rules.multi_scatter == MultiScatter::Renderer) {
        const double x = std::clamp((s.roughness - 0.15) / 0.2, 0.0, 1.0), strength = x * x * (3.0 - 2.0 * x);
        if (strength > 0.0) {
            const double lost = fitted_mean_loss(s.roughness);
            const dvec3 mean_fresnel = f0 + (1.0 - f0) / 21.0;
            const dvec3 again = mean_fresnel * mean_fresnel * (1.0 - lost) / (1.0 - mean_fresnel * lost);
            boundary += again * (strength * fitted_loss(nv, s.roughness) * fitted_loss(nl, s.roughness) / (kPi * lost));
        }
    } else if (rules.multi_scatter == MultiScatter::Turquin) {
        const double ev = single_scatter_albedo(nv, alpha);
        boundary *= 1.0 + f0 * (s.metallic * (1.0 - ev) / ev);
    }
    return boundary + inside;
}
// book-end: brdf

// book-begin: pane
double pane_mirrors(double cosine, double refraction, bool one_face)
{
    // The cosine inside, where the light is bent towards the normal.
    const double c = std::min(std::abs(cosine), 1.0), inside = std::sqrt(1.0 - (1.0 - c * c) / (refraction * refraction));
    const double along = (c - refraction * inside) / (c + refraction * inside), across = (refraction * c - inside) / (refraction * c + inside);
    double sum = 0.0;
    for (const double amplitude : {along, across}) {        // the two ways in which light can swing, half of it each
        const double f = amplitude * amplitude;
        sum += one_face ? f : 2.0 * f / (1.0 + f);
    }
    return 0.5 * sum;
}
// book-end: pane

// book-begin: face
FaceShares face_shares(double cosine, double from, double to)
{
    const double outside = std::acos(std::clamp(cosine, 0.0, 1.0)), sine = std::sin(outside) * from / to;
    if (sine >= 1.0) return {1.0, 0.0};
    const double inside = std::asin(sine);
    if (outside < 1e-6) return {std::pow((to - from) / (to + from), 2.0), 1.0};
    const double along = std::sin(outside - inside) / std::sin(outside + inside), across = std::tan(outside - inside) / std::tan(outside + inside);
    return {0.5 * (along * along + across * across), std::cos(inside)};
}
// book-end: face

void frame_of(dvec3 n, dvec3& x, dvec3& y)
{
    x = glm::normalize(glm::cross(std::abs(n.x) < 0.7 ? dvec3(1, 0, 0) : dvec3(0, 0, 1), n));
    y = glm::cross(n, x);
}

namespace {

// How often the boundary's way of choosing is taken.
double boundary_share(const Surface& s, const MaterialRules& rules)
{
    if (rules.lambert || s.bare) return 0.0;
    const bool second_lobe = rules.multi_scatter == MultiScatter::KullaConty ||
                             (rules.multi_scatter == MultiScatter::Renderer && s.roughness > 0.15);
    return s.metallic >= 1.0 && !second_lobe ? 1.0 : 0.5;
}

}   // namespace

// book-begin: sampling
bool sample_direction(const Surface& s, dvec3 v, dvec3 u, const MaterialRules& rules, dvec3& l)
{
    // A leaf: every second one goes on behind it, spread like the cosine.
    if (s.leaf > 0.0) {
        if (u.z < 0.5) return sample_direction({.n = -s.n, .bare = true}, v, u, rules, l);
        u.z = 2.0 * u.z - 1.0;
    }
    dvec3 x, y;
    frame_of(s.n, x, y);
    const double phi = 2.0 * kPi * u.x;
    if (u.z >= boundary_share(s, rules)) {   // like the cosine
        const double r = std::sqrt(u.y);
        l = x * (r * std::cos(phi)) + y * (r * std::sin(phi)) + s.n * std::sqrt(1.0 - u.y);
        return glm::dot(s.n, l) > 0.0;
    }
    // A microfacet among those v can see (Dupuy and Benyoub 2023): squeezed
    // so that the facets form a hemisphere, the visible ones mirror v to a
    // cap of the sphere that is evenly filled.
    const double alpha = alpha_of(s.roughness, rules);
    const dvec3 local = {glm::dot(x, v), glm::dot(y, v), glm::dot(s.n, v)};
    if (local.z <= 0.0) return false;
    const dvec3 w = glm::normalize(dvec3(alpha * local.x, alpha * local.y, local.z));
    const double z = (1.0 - u.y) * (1.0 + w.z) - w.z;
    const double r = std::sqrt(std::clamp(1.0 - z * z, 0.0, 1.0));
    const dvec3 m = dvec3(r * std::cos(phi), r * std::sin(phi), z) + w;
    const dvec3 facet = glm::normalize(dvec3(alpha * m.x, alpha * m.y, std::max(m.z, 0.0)));
    const dvec3 h = x * facet.x + y * facet.y + s.n * facet.z;
    l = glm::normalize(2.0 * glm::dot(v, h) * h - v);
    return glm::dot(s.n, l) > 0.0;
}

double sample_density(const Surface& s, dvec3 v, dvec3 l, const MaterialRules& rules)
{
    const double nv = glm::dot(s.n, v), nl = glm::dot(s.n, l), side = s.leaf > 0.0 ? 0.5 : 1.0;
    if (nv > 0.0 && nl < 0.0 && s.leaf > 0.0) return side * -nl / kPi;
    if (nv <= 0.0 || nl <= 0.0) return 0.0;
    const double share = boundary_share(s, rules);
    const double alpha = alpha_of(s.roughness, rules);
    const double g1 = rules.pdf_without_masking ? 1.0 : 1.0 / (1.0 + lambda(nv, alpha));
    // Facets turned to v: D G1 (v.h) / (n.v); mirroring spreads them by 4 (v.h).
    const double boundary = ggx(s.n, glm::normalize(v + l), alpha) * g1 / (4.0 * nv);
    return side * (share * boundary + (1.0 - share) * nl / kPi);
}
// book-end: sampling

}   // namespace ref
