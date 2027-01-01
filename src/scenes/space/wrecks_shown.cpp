// What one sees of ships that end (game/sim/wrecks.h): dark ships that tumble, parts that hang together, and the two halves of whatever a great beam has cut.
#include "game/sim/wrecks.h"
#include "scenes/space/fight_shown.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>

using glm::dvec3;
using glm::vec3;

glm::mat4 wreck_matrix(const FightView& v, const Wreck& w)
{
    const auto old = std::ranges::find(v.before.wrecks, w.id, &Wreck::id);
    const bool had = old != v.before.wrecks.end();
    const glm::dquat facing = had ? glm::normalize(glm::slerp(old->facing, w.facing, v.part)) : w.facing;
    const dvec3 at = had ? glm::mix(wreck_at(*old), wreck_at(w), v.part) : wreck_at(w) - w.speed * kStep * (1 - v.part);
    const float size = std::clamp(w.left, 0.01f, 1.0f);         // at the end of its time a piece gets smaller until it is gone
    return glm::scale(glm::translate(glm::mat4(1), vec3(at - v.origin)) * glm::mat4_cast(glm::quat(facing)), vec3(size));
}

// book-begin: dark-ships
void FightShown::wrecks_show(Stage& stage, const FightView& v, std::vector<FreeLamp>& wanted)
{
    Effects& fx = stage.effects();
    const vec3 eye = vec3(v.eye - v.origin);
    std::set<uint32_t> there;
    for (const Wreck& w : v.now.wrecks) {
        if (!(w.fuse > 0) || !w.leads) continue;
        there.insert(w.id);
        Ending& e = endings_[w.id];
        e.since += v.dt;
        const glm::mat4 at = wreck_matrix(v, w);
        const auto to = [&](const vec3& p) { return vec3(at * glm::vec4(p, 1)); };
        const vec3 speed = vec3(w.speed);
        const float away = glm::distance(eye, to({})), large = capital(w.kind) ? 2.6f : std::max(w.size / 18, 0.6f);
        if (w.whole) {
            // The ship as it was, but nothing in it shines any more.
            const bool watch = w.kind == ShipKind::Fighter && w.side != kOurs, harrier = w.kind == ShipKind::Harrier, bow = w.kind == ShipKind::Shrike, falcon = w.kind == ShipKind::Gyrfalcon, tank = w.kind == ShipKind::Buzzard, lancer = w.kind == ShipKind::Lancer, gnat = w.kind == ShipKind::Gnat;
            const uint32_t run = watch ? kWatchRun : harrier ? kHarrierRun : bow ? kShrikeRun : falcon ? kGyrfalconRun : tank ? kBuzzardRun : lancer ? kLancerRun : gnat ? kGnatRun : kShipsRun;
            if (!e.ship) e.run = run, e.ship = stage.spawn(run, stage.mesh(watch ? "cutter" : harrier ? "harrier" : bow ? "shrike" : falcon ? "gyrfalcon" : tank ? "buzzard" : lancer ? "lancer" : ship_mesh(w.kind, w.side)), at, true);
            else stage.move(e.run, e.ship, at);
            const char* const sits = seat_of(w.kind).cabin;          // somebody is still in there
            if (sits && !e.sits) e.sits = stage.spawn(kCabinRun, stage.mesh(sits), at, true);
            else if (sits) stage.move(kCabinRun, e.sits, at);
            const char* const more = w.kind == ShipKind::Bulwark ? "bulwark_more" : nullptr;
            if (more && !e.more) e.more = stage.spawn(kMounts6Run, stage.mesh(more), at, true);
            else if (more) stage.move(kMounts6Run, e.more, at);
            // For a moment its engines cough, and then they are out.
            const Engines engines = engines_of(w.kind);
            const float coughs = e.since < 0.75f && glm::fract(std::sin(91.7f * std::floor(e.since * 21) + static_cast<float>(w.id)) * 4375.5f) > 0.35f + 0.6f * e.since ? 0.7f - 0.7f * e.since : 0.0f;
            if (coughs > 0) for (int i = 0; i < engines.count; ++i) engine_burns(fx, to(engines.at[i]), glm::quat_cast(at), engines.wide, coughs, engine_light(w.side), eye, v.right, false, 0.3f);
        }
        if (away > 5000) continue;
        // It burns in one place, wherever it was hit, and draws smoke and sparks behind it.
        const vec3 burns = to(capital(w.kind) ? vec3(0, 0, w.edge) - vec3(w.arm) : 0.22f * w.size * e.place), any = any_way();
        if (e.place == vec3(0)) e.place = vec3(any.x, 0.4f * any.y, any.z);
        const float flickers = 0.7f + 0.3f * std::sin(37 * e.since + static_cast<float>(w.id));
        wanted.push_back({.place = burns + 1.2f * large * glm::normalize(eye - burns), .radius = 0.5f * large, .light = flickers * large * large * vec3(1, 0.45f, 0.14f) * 420.0f});
        if (capital(w.kind) && e.since < 2.5f) continue;            // first one is to see the cut
        shorts(stage, v, w, e, at, wanted);
        if ((e.wait -= v.dt) <= 0) {
            e.wait = 0.040f;
            effect_add(fx, {.look = Look::Smoke, .place = burns + 0.6f * large * any, .speed = 0.45f * speed + 5.0f * any_way(), .light = {0.105f, 0.095f, 0.088f}, .size = 0.6f * large, .grows = 3.2f * large, .life = 1.6f, .hides = 0.45f});
            if (any.x > -0.2f) effect_add(fx, {.look = Look::Fire, .place = burns + 0.4f * large * any, .speed = 0.85f * speed + 6.0f * any, .light = vec3(7.5f, 6.0f, 4.6f), .size = 0.45f * large, .grows = 1.6f * large, .life = 0.40f});
            if (any.y > 0.25f) sparks(stage, dvec3(burns) + v.origin, w.speed, {24, 13, 5}, 3, 26, v);
        }
    }
    std::erase_if(endings_, [&](const auto& e) {
        if (there.contains(e.first)) return false;
        if (e.second.ship) stage.remove(e.second.run, e.second.ship, true);
        if (e.second.more) stage.remove(kMounts6Run, e.second.more, true);
        if (e.second.sits) stage.remove(kCabinRun, e.second.sits, true);
        return true;
    });
}
// book-end: dark-ships

// What tells of the end before it comes. Philipp, 2026-12-31: "They could emite some more lighting from the impending destruction. Maybe some electric sparks or something. When they die in front of the dark background of space
// you barely see it anymore." Currents that jump over the hull, and a glow out of its middle that flickers and grows until all of it bursts. Both light the ship itself: that is what one sees against black.
void FightShown::shorts(Stage& stage, const FightView& v, const Wreck& w, Ending& e, const glm::mat4& at, std::vector<FreeLamp>& wanted)
{
    Effects& fx = stage.effects();
    const vec3 eye = vec3(v.eye - v.origin), middle = vec3(at * glm::vec4(-vec3(w.arm), 1)), to_eye = eye - middle;
    const float away = std::max(glm::length(to_eye), 1.0f), size = capital(w.kind) ? 46.0f : w.size, large = size / 18, ends = 1 - std::clamp(w.fuse / 1.3f, 0.0f, 1.0f);
    const auto hashed = [&](float x) { return glm::fract(std::sin(x * 12.9898f + static_cast<float>(w.id) * 78.233f) * 43758.547f); };
    // A place on its skin: from outside inwards along any way, or on one of the pieces that still hang together.
    const HullShape* const shape = w.whole ? v.hulls.of[static_cast<size_t>(w.kind)].get() : nullptr;
    const auto on_skin = [&](const vec3& any) {
        if (!shape) {
            size_t many = 0;
            for (const Wreck& p : v.now.wrecks) many += p.group == w.group;
            size_t which = static_cast<size_t>(hashed(any.x * 7) * static_cast<float>(many));
            for (const Wreck& p : v.now.wrecks) if (p.group == w.group && which-- == 0) return vec3(p.arm) + 0.11f * size * any;
            return vec3(0);
        }
        const dvec3 way = glm::normalize(dvec3(any) + dvec3(1e-4, 0, 0));
        double r = 0.75 * static_cast<double>(size);
        for (int i = 0; i < 24 && r > 0.3; ++i) { const double far = hull_distance(*shape, way * r); if (far < 0.12) break; r -= std::max(0.85 * far, 0.05); }
        return vec3(way * r);
    };
    // Currents: each lives for a tenth of a second or two, and takes another way over the skin fifteen times in it.
    for (Ending::Short& s : e.shorts) {
        if ((s.left -= v.dt) <= 0) {
            if ((s.waits -= v.dt) > 0) continue;
            const vec3 a = glm::normalize(any_way() + vec3(1e-3f, 0, 0)), b = glm::normalize(a + 0.75f * any_way());
            s = {.from = on_skin(a), .to = on_skin(b), .left = 0.07f + 0.13f * std::abs(a.x), .waits = (0.05f + 0.35f * std::abs(b.y)) * (1.15f - ends)};
        }
        const vec3 along = s.to - s.from, out = glm::normalize(0.5f * (s.from + s.to) + vec3(0, 1e-3f, 0));
        const float beat = std::floor(e.since * 45), thick = std::max(0.055f * large, 0.00042f * away);
        vec3 last = vec3(at * glm::vec4(s.from - vec3(w.arm), 1));
        constexpr int kJoints = 6;
        for (int i = 1; i <= kJoints; ++i) {
            const float x = static_cast<float>(i) / kJoints, bow = 4 * x * (1 - x);
            const vec3 off = 0.13f * glm::length(along) * bow * (vec3(hashed(beat + 3.1f * x), hashed(beat + 5.7f * x), hashed(beat + 9.3f * x)) * 2.0f - 1.0f);
            const vec3 next = vec3(at * glm::vec4(s.from + x * along + 0.10f * size * bow * out + off - vec3(w.arm), 1));
            effect_show(fx, {.look = Look::Beam, .place = last, .other = next, .light = vec3(14, 23, 44), .size = 1.15f * thick});
            effect_show(fx, {.look = Look::Beam, .place = last, .other = next, .light = vec3(0.5f, 1.1f, 3.0f), .size = 6 * thick});
            last = next;
        }
        const vec3 top = vec3(at * glm::vec4(s.from + 0.5f * along + (0.10f * size + 1.6f * large) * out - vec3(w.arm), 1));
        effect_show(fx, {.look = Look::Flash, .place = last, .light = vec3(5, 9, 18), .size = std::max(0.5f * large, 0.0018f * away)});
        wanted.push_back({.place = top, .radius = 0.35f * large, .light = (0.6f + 0.4f * hashed(beat)) * large * large * vec3(0.40f, 0.75f, 1.6f) * 2600.0f});
        if (chance_share(chance_) < static_cast<double>(v.dt) * 16) sparks(stage, dvec3(last) + v.origin, w.speed, {10, 16, 30}, 3, 20, v);
    }
    // The glow: it comes through every joint, so it is drawn before the hull as well, and lamps around it light what lies next to it.
    const float beats = 0.55f + 0.45f * hashed(std::floor(e.since * (14 + 16 * ends))), glows = (0.12f + 0.88f * ends * ends) * beats;
    const vec3 warm = glm::mix(vec3(1, 0.34f, 0.08f), vec3(1, 0.72f, 0.42f), ends), near_ = middle + to_eye / away * (0.22f * size);
    effect_show(fx, {.look = Look::Flash, .place = near_, .light = 3.4f * glows * warm, .size = (0.16f + 0.22f * ends) * size});
    if (ends > 0.6f) effect_show(fx, {.look = Look::Glare, .place = near_, .other = {0.1f * size, 0, 0}, .light = 1.2f * (ends - 0.6f) * beats * warm, .size = 0.05f + 0.10f * ends});
    const vec3 up = glm::normalize(vec3(at[1])), side = glm::normalize(vec3(at[0]));
    for (const float s : {-1.0f, 1.0f}) wanted.push_back({.place = middle + s * (0.34f * size) * glm::normalize(up + 0.5f * side), .radius = 0.5f * large, .light = glows * large * large * warm * 2100.0f});
    // And the weak light that every ship close by has: it must not go out with the ship.
    if (away < 1400) wanted.push_back({.place = middle + large * (24.0f * to_eye / away + vec3(0, 16, 0)), .radius = 4, .light = std::clamp(2.5f - away / 560, 0.0f, 1.0f) * std::clamp((away - 40) / 80, 0.0f, 1.0f) * large * large * vec3(1100, 1100, 1200)});
}

namespace {

// The outline of a hull at one place of its length, found by its measured distances, from outside inwards.
std::vector<vec3> outline_at(const HullShape& shape, double z)
{
    std::vector<vec3> rim;
    for (int i = 0; i < 48; ++i) {
        const double a = 6.283185307179586 * i / 48;
        double r = 60;
        for (int steps = 0; steps < 60 && r > 0.5; ++steps) {
            const double far = hull_distance(shape, {r * std::cos(a), r * std::sin(a), z});
            if (far < 0.15) break;
            r -= std::max(0.8 * far, 0.1);
        }
        rim.push_back({static_cast<float>(r * std::cos(a)), static_cast<float>(r * std::sin(a)), 0});
    }
    return rim;
}

}   // namespace

// Along the line where a great beam goes through: metal that is white at first, then yellow, red and dark. It grows round the hull while the beam burns, from the side that it comes from, and stays on both halves.
void FightShown::cuts_show(Stage& stage, const FightView& v, std::vector<FreeLamp>& wanted)
{
    Effects& fx = stage.effects();
    const vec3 eye = vec3(v.eye - v.origin);
    std::set<uint32_t> there;
    // at: takes the plane z = 0 to where the cut is. from: where the line began, in radians; share: how much of it there is; inwards: which way the half lies.
    const auto line = [&](const std::vector<vec3>& rim, const glm::mat4& at, const vec3& glow, float heat, float from, float share, const dvec3& speed, float inwards) {
        const float away = glm::distance(eye, vec3(at[3])), thick = std::max(0.38f, 0.00055f * away);
        const auto many = static_cast<int>(rim.size());
        const int first = static_cast<int>(std::lround(from / 6.2831853f * static_cast<float>(many)));
        for (int k = -many / 2; k < many / 2; ++k) {
            if (std::abs(static_cast<float>(k) + 0.5f) > 0.5f * share * static_cast<float>(many)) continue;
            const auto i = static_cast<size_t>(((first + k) % many + many) % many);
            const vec3 a = vec3(at * glm::vec4(rim[i], 1)), b = vec3(at * glm::vec4(rim[(i + 1) % rim.size()], 1));
            const float uneven = 0.70f + 0.30f * std::sin(2.9f * static_cast<float>(i)), end = share < 1 && std::abs(static_cast<float>(k) + 0.5f) > 0.5f * share * static_cast<float>(many) - 1.5f ? 2.5f : 1.0f;
            effect_show(fx, {.look = Look::Beam, .place = a, .other = b, .light = end * uneven * glow, .size = thick * (0.8f + 0.5f * heat)});
            effect_show(fx, {.look = Look::Beam, .place = a, .other = b, .light = 0.09f * end * uneven * glow, .size = 6 * thick});
            if (chance_share(chance_) < static_cast<double>(v.dt * heat) * (share < 1 ? 9 : 4)) sparks(stage, dvec3(a) + v.origin, speed, 1.6f * glow + vec3(6, 2, 0.5f), 2, 16, v);        // drops of it
        }
        const vec3 middle = vec3(at[3]), axis = glm::normalize(vec3(at[2]));
        for (const float q : {-1.0f, 1.0f}) wanted.push_back({.place = middle + inwards * -4.0f * axis + 9.0f * q * glm::normalize(vec3(at[0])), .radius = 4, .light = share * heat * vec3(1, 0.32f, 0.08f) * 14000.0f});
    };
    for (const Wreck& w : v.now.wrecks) {
        if (!(w.cut > 0) || !w.leads || !(w.fuse > 0)) continue;
        there.insert(w.group);
        std::vector<vec3>& rim = rims_[w.group];
        if (const HullShape* const shape = v.hulls.of[static_cast<size_t>(w.kind)].get(); rim.empty() && shape) rim = outline_at(*shape, static_cast<double>(w.edge) + big_piece(static_cast<int>(w.shape), w.kind).z - w.arm.z);
        if (rim.empty()) continue;
        const float heat = std::exp(-w.cut / 3.6f), young = std::exp(-w.cut / 0.8f);
        const vec3 glow = heat * heat * vec3(18, 4.2f, 0.7f) + young * vec3(20, 13, 8) + heat * vec3(1.8f, 0.12f, 0.02f);
        line(rim, wreck_matrix(v, w) * glm::translate(glm::mat4(1), vec3(0, 0, w.edge) - vec3(w.arm)), glow, heat, 0, 1, w.speed, w.edge > 0 ? 1.0f : -1.0f);
    }
    // One that is being cut just now.
    if (v.night && v.night->on && v.night->beam.state == GreatBeam::State::Burns)
        if (const Ship* s = world_find(v.now, v.night->beam.whom); s && capital(s->kind) && !giant(s->kind) && s->hull < 1 && s->hull > 0) {
            there.insert(s->id);
            std::vector<vec3>& rim = rims_[s->id];
            if (const HullShape* const shape = v.hulls.of[static_cast<size_t>(s->kind)].get(); rim.empty() && shape) rim = outline_at(*shape, -0.5);
            const vec3 comes = glm::inverse(glm::quat(stands(*s))) * -vec3(v.night->beam.way);
            if (!rim.empty()) line(rim, glm::translate(glm::translate(glm::mat4(1), vec3(s->place - v.origin)) * glm::mat4_cast(glm::quat(stands(*s))), vec3(0, 0, -0.5f)), vec3(26, 12, 5), 1, std::atan2(comes.y, comes.x), std::min(1.0f, 1.08f * (1 - s->hull)), s->speed, 0);
        }
    std::erase_if(rims_, [&](const auto& r) { return !there.contains(r.first); });
}
