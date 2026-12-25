// Checks the showcase scene (tools/make_showcase.cpp) without a GPU:
//   check_showcase <showcase_leaves.gltf> --leaves [--catch aside]     the leaves that fall in it
//   check_showcase <showcase.gltf> <poses.txt> [--catch leak|crack|inside_out|coplanar|texture|linen|mosaic|polished|rows|sunk|lids]
// It loads without a warning; sizes and materials are sensible; the building
// is closed except for its two openings; nothing is inside out; no two
// surfaces lie in the same place; the camera poses are in free space; the
// limewash shows no grid, the pool mirrors without steps, and the copper is
// hammered so that one sees it.
// --catch damages the loaded scene first and succeeds only if that is noticed.
#include "scene_checks.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <numeric>
#include <set>
#include <string>
#include <vector>

using glm::vec2, glm::vec3;

namespace {

// The building as the generator describes it.
constexpr float kLeft = -4.8f, kRight = 4.8f, kFront = 4.2f, kBack = -4.4f, kArcadeBack = -1.65f, kArcadeFront = -1.15f;
constexpr float kCourtCeiling = 4.40f, kGalleryCeiling = 3.32f;

// Whether a ray that left the building went through the roof's opening or the window.
bool through_an_opening(vec3 o, vec3 d)
{
    if (d.y > 0) {
        const vec3 p = o + d * ((4.60f - o.y) / d.y);
        if (p.x > -2.40f && p.x < 3.90f && p.z > -0.70f && p.z < 3.50f) return true;
    }
    if (d.x > 0) {
        const vec3 p = o + d * ((kRight + 0.20f - o.x) / d.x);
        if (p.z > 0.25f && p.z < 2.55f && p.y > 1.23f && p.y < 3.05f) return true;
    }
    return false;
}

void check_closed(const RayScene& scene)
{
    // Places in the air, away from furniture.
    const vec3 places[] = {{4.2f, 1.65f, 3.75f}, {-4.3f, 1.6f, -3.7f}, {0.3f, 1.5f, -0.9f}, {1.0f, 3.9f, 1.4f}, {-3.9f, 3.9f, 1.0f}, {4.4f, 3.7f, 3.4f},
                           {3.9f, 1.5f, -3.0f}, {0.6f, 2.9f, -3.0f}, {-3.8f, 0.6f, 0.6f}, {0.0f, 1.2f, 3.3f}, {4.3f, 4.1f, -0.9f}, {-4.4f, 3.0f, -2.0f}};
    RayCount count;
    Rng rng(3);
    for (const vec3& o : places) {
        for (int i = 0; i < 25000; ++i) {
            check_ray(scene, through_an_opening, o, random_direction(rng), count);
        }
    }
    // Cracks are thin, and they are where bodies meet: aim there.
    const float x[2] = {kLeft, kRight}, z[2] = {kFront, kBack};
    std::vector<std::pair<vec3, vec3>> seams;
    for (float sx : x) {
        seams.push_back({{sx, 0, kFront}, {sx, kCourtCeiling, kFront}});
        seams.push_back({{sx, 0, kBack}, {sx, kGalleryCeiling, kBack}});
        seams.push_back({{sx, 0, kArcadeFront}, {sx, kCourtCeiling, kArcadeFront}});
        seams.push_back({{sx, 0, kArcadeBack}, {sx, kGalleryCeiling, kArcadeBack}});
        seams.push_back({{sx, 0, kArcadeFront}, {sx, 0, kFront}});
        seams.push_back({{sx, kCourtCeiling, kArcadeFront}, {sx, kCourtCeiling, kFront}});
        seams.push_back({{sx, 0, kBack}, {sx, 0, kArcadeBack}});
        seams.push_back({{sx, kGalleryCeiling, kBack}, {sx, kGalleryCeiling, kArcadeBack}});
    }
    for (float sz : z) seams.push_back({{kLeft, 0, sz}, {kRight, 0, sz}});
    seams.push_back({{kLeft, kCourtCeiling, kFront}, {kRight, kCourtCeiling, kFront}});
    seams.push_back({{kLeft, kGalleryCeiling, kBack}, {kRight, kGalleryCeiling, kBack}});
    for (float sz : {kArcadeFront, kArcadeBack}) seams.push_back({{kLeft, sz == kArcadeFront ? kCourtCeiling : kGalleryCeiling, sz}, {kRight, sz == kArcadeFront ? kCourtCeiling : kGalleryCeiling, sz}});
    for (const auto& [a, b] : seams) {
        for (const vec3& o : places) {
            for (int i = 0; i < 400; ++i) {
                const vec3 jitter(rng.in(-0.05f, 0.05f), rng.in(-0.05f, 0.05f), rng.in(-0.05f, 0.05f));
                const vec3 to = glm::mix(a, b, rng.unit()) + jitter - o;
                if (glm::length(to) > 0.2f) check_ray(scene, through_an_opening, o, glm::normalize(to), count);
            }
        }
    }
    log_info("{} rays from inside: {} leaks, {} backs", count.rays, count.leaks, count.backs);
}

// The material of the walls comes first in the file; the dye in the vat, still water with ripples that a picture holds, is the smoothest that has a normal map.
constexpr size_t kLimewash = 0;
int water_of(const ModelData& model)
{
    int found = -1;
    for (size_t i = 0; i < model.materials.size(); ++i) {
        const MaterialData& m = model.materials[i];
        if (m.tex_normal >= 0 && m.metallic == 0 && (found < 0 || m.roughness < model.materials[found].roughness)) found = static_cast<int>(i);
    }
    return found;
}

// How much of a picture lies on lines at even distances: the strongest of all regular beats, 0 to 1. For every row
// it is asked how much the row differs from its surroundings; where noise shows the grid it was made on, that goes up and
// down with the grid. Columns likewise.
// book-begin: grid
float evenly_lined(const TextureData& t, bool columns)
{
    const int rows = static_cast<int>(columns ? t.width : t.height), length = static_cast<int>(columns ? t.height : t.width);
    const auto light = [&](int row, int i) {
        const size_t at = columns ? static_cast<size_t>(i) * t.width + row : static_cast<size_t>(row) * t.width + i;
        const uint8_t* c = &t.rgba[at * 4];
        return 0.2126f * c[0] + 0.7152f * c[1] + 0.0722f * c[2];
    };
    const int reach = rows / 60;        // the surroundings: so many rows to both sides
    std::vector<float> differs(static_cast<size_t>(rows) * length);
    double all = 0;
    for (int i = 0; i < length; ++i) {
        float sum = 0;
        for (int k = -reach; k <= reach; ++k) sum += light((k + rows) % rows, i);
        for (int row = 0; row < rows; ++row) {
            const float d = light(row, i) - sum / static_cast<float>(2 * reach + 1);
            differs[static_cast<size_t>(row) * length + i] = d * d;
            all += d * d;
            sum += light((row + reach + 1) % rows, i) - light((row - reach + rows) % rows, i);
        }
    }
    const float limit = static_cast<float>(9 * all / static_cast<double>(differs.size()));      // a single deep crack is no line
    std::vector<double> of_row(rows);
    for (int row = 0; row < rows; ++row) {
        for (int i = 0; i < length; ++i) of_row[row] += std::min(differs[static_cast<size_t>(row) * length + i], limit);
    }
    const double total = std::accumulate(of_row.begin(), of_row.end(), 0.0);
    double strongest = 0;
    for (int lines = rows / 50; lines < rows / 6; ++lines) {
        double x = 0, y = 0;
        for (int row = 0; row < rows; ++row) {
            const double turn = 2 * 3.14159265358979 * lines * row / rows;
            x += of_row[row] * std::cos(turn);
            y += of_row[row] * std::sin(turn);
        }
        strongest = std::max(strongest, std::hypot(x, y) / std::max(total, 1e-9));
    }
    return static_cast<float>(strongest);
}
// book-end: grid

void check_limewash(const ModelData& model)
{
    const TextureData& t = model.textures[model.materials[kLimewash].tex_base_color];
    const float across = evenly_lined(t, false), down = evenly_lined(t, true);
    log_info("limewash: {:.3f} and {:.3f} of what one sees of it lies on even lines", across, down);
    if (std::max(across, down) > 0.06f) problem("the limewash looks woven: {:.3f} and {:.3f} of it lies on lines at even distances", across, down);
}

// How far a normal map leans, along one of its axes, as a typical slope.
float slope_of(const TextureData& t)
{
    double sum = 0;
    for (size_t i = 0; i < t.rgba.size(); i += 4) {
        const float x = t.rgba[i] / 127.5f - 1, y = t.rgba[i + 1] / 127.5f - 1;
        sum += (x * x + y * y) / std::max(1 - x * x - y * y, 1e-4f);
    }
    return static_cast<float>(std::sqrt(sum / (2.0 * static_cast<double>(t.rgba.size() / 4))));
}

// Between two neighbouring values of the normal map the mirrored ray jumps. Where the
// ripples are hardly higher than one such step, the water is a mosaic of level plates.
void check_water(const ModelData& model)
{
    if (water_of(model) < 0) return problem("there is no water with a normal map");
    const MaterialData& m = model.materials[water_of(model)];
    const TextureData& t = model.textures[m.tex_normal];
    std::set<uint8_t> values[2];
    for (size_t i = 0; i < t.rgba.size(); ++i) {
        if (i % 4 < 2) values[i % 4].insert(t.rgba[i]);
    }
    const float slope = slope_of(t) * m.normal_scale;
    const float jump = glm::degrees(2 * m.normal_scale / 127.5f);
    log_info("water: slope {:.4f}, {} and {} values, the mirrored ray jumps by {:.3f} degrees", slope, values[0].size(), values[1].size(), jump);
    if (std::min(values[0].size(), values[1].size()) <= 100) problem("the water has only {} and {} different slopes", values[0].size(), values[1].size());
    if (jump > 0.05f) problem("the water mirrors in steps of {:.2f} degrees", jump);
    if (slope < 0.002f || slope > 0.004f) problem("the ripples of the water have a slope of {:.4f}, not 0.002 to 0.004", slope);
}

// The vat: the only metal with a normal map. Ray Reconstruction takes marks that lean by a degree for noise.
int copper_of(const ModelData& model)
{
    for (size_t i = 0; i < model.materials.size(); ++i) {
        if (model.materials[i].tex_normal >= 0 && model.materials[i].metallic == 1) return static_cast<int>(i);
    }
    return -1;
}
void check_copper(const ModelData& model)
{
    if (copper_of(model) < 0) return problem("there is no metal with a normal map");
    const MaterialData& m = model.materials[copper_of(model)];
    const TextureData& t = model.textures[m.tex_normal];
    const float lean = glm::degrees(std::atan(slope_of(t) * m.normal_scale)), across = evenly_lined(t, false), down = evenly_lined(t, true);
    log_info("copper: hammer marks lean by {:.1f} degrees, {:.3f} and {:.3f} of them lie in rows", lean, across, down);
    if (lean < 2.0f) problem("the hammer marks lean by {:.1f} degrees only: the copper looks polished", lean);
    if (std::max(across, down) > 0.10f) problem("the hammer marks lie in rows: {:.3f} and {:.3f}", across, down);
}

bool is_glass(const ModelData& m, const Instance& i)
{
    const MaterialData& material = m.materials[m.primitives[i.primitive].material];
    return material.clear > 0 && material.name.starts_with("glass");
}
// A glass stands on something, and not in it: where stone reaches into its bottom there is no air between them, and one sees a dull patch with
// straight edges, those of the stone's triangles, in glass that shines everywhere else.
void check_glasses(const RayScene& scene)
{
    const ModelData& m = *scene.model;
    uint32_t glasses = 0;
    float most = 0;
    for (const Instance& i : m.instances) {
        if (!is_glass(m, i)) continue;
        const Primitive& p = m.primitives[i.primitive];
        std::vector<vec3> corners;
        for (uint32_t k = p.first_index; k < p.first_index + p.index_count; ++k) corners.push_back(vec3(i.world * glm::vec4(m.vertices[p.first_vertex + m.indices[k]].position, 1)));
        const float bottom = std::ranges::min(corners, {}, &vec3::y).y;
        const vec3 middle = vec3(i.world[3]);
        float into = -1;           // how far the highest place below it reaches above its bottom
        for (const vec3& c : corners) {
            if (c.y > bottom + 0.004f) continue;
            for (float share : {1.0f, 0.75f, 0.5f, 0.25f}) {
                std::vector<RayHit> hits;
                ray_all(scene, vec3(glm::mix(middle.x, c.x, share), bottom + 0.03f, glm::mix(middle.z, c.z, share)), {0, -1, 0}, 0, 0.06f, hits);
                for (const RayHit& h : hits) {
                    if (!is_glass(m, m.instances[scene.triangles[h.triangle].instance])) into = std::max(into, 0.03f - h.t);
                }
            }
        }
        ++glasses;
        most = std::max(most, std::abs(into));
        if (into > 0) problem("something reaches {:.2f} mm into the glass at {:.2f} {:.2f} {:.2f}", into * 1000, middle.x, middle.y, middle.z);
        else if (into < -0.0005f) problem("the glass at {:.2f} {:.2f} {:.2f} stands on nothing: {:.2f} mm of air", middle.x, middle.y, middle.z, into * -1000);
    }
    if (glasses == 0) problem("there are no glasses");
    log_info("{} glasses, at most {:.2f} mm from what they stand on", glasses, most * 1000);
}

// Damage for --catch.
bool damage(ModelData& m, const std::string& what)
{
    if (what == "leak") {   // the largest flat body: a wall or the ground is gone
        const auto size = [&](const Instance& i) { return glm::length(m.primitives[i.primitive].max - m.primitives[i.primitive].min); };
        take_away(m, *std::max_element(m.instances.begin(), m.instances.end(), [&](const Instance& a, const Instance& b) { return size(a) < size(b); }));
    } else if (what == "crack") {   // the back wall 35 cm further back, a slit of 5 cm at its ends
        for (Instance& i : m.instances) {
            const Primitive& p = m.primitives[i.primitive];
            if ((vec3(i.world * glm::vec4((p.min + p.max) * 0.5f, 1))).z < -4.5f) i.world[3].z -= 0.35f;
        }
    } else if (what == "inside_out") {
        Primitive& p = m.primitives[m.instances[0].primitive];
        for (uint32_t i = p.first_index; i < p.first_index + p.index_count; i += 3) std::swap(m.indices[i + 1], m.indices[i + 2]);
    } else if (what == "lids") {     // what hangs to dry lets no light through
        cloth_lets_through(m, {"hung ", "cloth tied"}, 0);
    } else if (what == "sunk") {     // one glass a millimetre too low
        std::ranges::find_if(m.instances, [&](const Instance& i) { return is_glass(m, i); })->world[3].y -= 0.001f;
    } else if (what == "coplanar") {
        m.instances.push_back(m.instances[0]);
    } else if (what == "texture") {
        m.textures[0].width -= 1;
    } else if (what == "linen") {   // every 28 mm a line across, hardly darker than the rest
        TextureData& t = m.textures[m.materials[kLimewash].tex_base_color];
        for (size_t i = 0; i < t.rgba.size(); ++i) {
            const float turn = static_cast<float>(i / 4 / t.width) / static_cast<float>(t.height) * 90;
            if (i % 4 != 3 && turn - std::floor(turn) < 0.3f) t.rgba[i] = static_cast<uint8_t>(t.rgba[i] * 0.98f);
        }
    } else if (what == "mosaic") {   // as it was: the slopes stored as they are
        MaterialData& water = m.materials[water_of(m)];
        for (uint8_t& c : m.textures[water.tex_normal].rgba) c = static_cast<uint8_t>(std::lround(127.5f + (c - 127.5f) * water.normal_scale / 0.6f));
        water.normal_scale = 0.6f;
    } else if (what == "polished") {
        m.materials[copper_of(m)].normal_scale = 0.24f;
    } else if (what == "rows") {   // a slope across every 45 mm, as from blows that fall one below the other
        TextureData& t = m.textures[m.materials[copper_of(m)].tex_normal];
        for (size_t i = 1; i < t.rgba.size(); i += 4) {
            const float turn = static_cast<float>(i / 4 / t.width) / static_cast<float>(t.height) * 22;
            t.rgba[i] = static_cast<uint8_t>(std::clamp(t.rgba[i] + (turn - std::floor(turn) < 0.15f ? 25 : 0), 0, 255));
        }
    } else {
        return false;
    }
    return true;
}

// Leaves that fall: never more than five at a time, in no hurry, through nothing solid; and
// where one lies there is something below it.
void check_leaves(ModelData& model)
{
    // What leaves its place are the leaves. The petals on the pool only drift.
    const uint32_t leaves = model.travelling_instances, still = static_cast<uint32_t>(model.instances.size()) - leaves;
    const RayScene solid = ray_scene_build(model, 0, static_cast<uint32_t>(model.instances.size()) - model.moving_instances);
    const auto place = [&](uint32_t i) {
        const Primitive& p = model.primitives[model.instances[still + i].primitive];
        return vec3(model.instances[still + i].world * glm::vec4((p.min + p.max) * 0.5f, 1));
    };
    constexpr float kStep = 1.0f / 60;
    std::vector<vec3> before(leaves);
    std::vector<int> through(leaves), astray(leaves);
    size_t most = 0, flying = 0, steps = 0, jumps = 0;
    for (float time = 0; time < 96; time += kStep, ++steps) {
        pose_model(model, time);
        size_t now = 0;
        for (uint32_t i = 0; i < leaves; ++i) {
            const vec3 at = place(i), way = at - before[i];
            const float metres = glm::length(way);
            before[i] = at;
            if (time == 0) continue;
            if (metres > 1) {           // back into the vine
                ++jumps;
                continue;
            }
            if (metres > 3.0f * kStep) problem("leaf {} moves at {:.1f} m/s after {:.2f} s", i, metres / kStep, time);
            if (metres > 1e-4f) {
                ++now;
                // Between the other leaves of the vine, which hang down to 2.8 m, it may do as it likes.
                if (at.y < 2.8f && ray_is_blocked(solid, at - way, way / metres, 0, metres) && ++through[i] == 1) {
                    problem("leaf {} falls through something at {:.2f} {:.2f} {:.2f}", i, at.x, at.y, at.z);
                }
            } else if (at.y < 4.0f && !ray_is_blocked(solid, at + vec3(0, 0.03f, 0), {0, -1, 0}, 0, 0.09f) && ++astray[i] == 1) {
                problem("leaf {} lies on nothing at {:.2f} {:.2f} {:.2f}", i, at.x, at.y, at.z);
            }
        }
        most = std::max(most, now);
        flying += now;
    }
    if (leaves == 0) problem("no leaf falls");
    if (most > 5) problem("{} leaves are in the air at the same time", most);
    if (jumps < 2 * leaves || jumps > 2 * leaves + 2) problem("{} leaves come back in two rounds of {}", jumps, leaves);
    log_info("{} leaves, {:.1f} in the air on average, {} at most", leaves, static_cast<double>(flying) / static_cast<double>(steps), most);
}

}   // namespace

int main(int argc, char** argv)
{
    if (argc >= 3 && std::string(argv[2]) == "--leaves") {
        const bool aside = argc == 5 && std::string(argv[4]) == "aside";
        ModelData model;
        if (!load_quietly(argv[1], aside ? "leaves_check_aside.log" : "leaves_check.log", model)) return 1;
        for (const AnimationClip& clip : model.animation.clips) {       // all of it 2.5 m further to the right
            for (const AnimationChannel& c : clip.channels) {
                for (uint32_t k = 0; aside && c.target == KeyTarget::Translation && k < c.key_count; ++k) model.animation.values[c.first_value + 3 * k + 1].x += 2.5f;
            }
        }
        check_leaves(model);
        log_info("{} problems", problems());
        return (problems() > 0) != aside;
    }
    const std::string catch_what = argc == 5 && std::string(argv[3]) == "--catch" ? argv[4] : "";
    if (argc != 3 && catch_what.empty()) {
        log_error("usage: check_showcase <showcase.gltf> <poses.txt> [--catch leak|crack|inside_out|coplanar|texture|linen|mosaic|polished|rows|sunk|lids]");
        return 2;
    }
    const std::filesystem::path log_file = "show_check" + (catch_what.empty() ? "" : "_" + catch_what) + ".log";
    ModelData model;
    if (!load_quietly(argv[1], log_file, model)) return 1;
    if (!catch_what.empty() && !damage(model, catch_what)) return 2;

    const RayScene scene = ray_scene_build(model);
    const SceneLimits limits = {{kLeft, 0.1f, kBack}, {kRight, kCourtCeiling, kFront}, 600'000, 12.0f, 20'000};
    check_size(scene, limits);
    check_materials(model, limits.glow);
    check_cloth(model, {"hung ", "cloth tied"}, {"cloth saffron", "cloth red", "cloth plain"});       // yarn and what lies folded are thick
    if (catch_what != "texture") {      // that picture's size is a lie
        check_limewash(model);
        check_water(model);
        check_copper(model);
    }
    check_closed(scene);
    check_overlaps(scene);
    check_glasses(scene);
    check_poses(scene, argv[2], limits);

    if (!catch_what.empty()) {
        log_info("{}: {}", catch_what, problems() ? "noticed" : "NOT NOTICED");
        return problems() ? 0 : 1;
    }
    log_info("{} problems", problems());
    return problems() ? 1 : 0;
}
