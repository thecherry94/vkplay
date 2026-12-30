// Raiders with a job each, and the purse that says how many of them may attack at the same time.
#include "game/journey.h"
#include "game/raiders.h"
#include "game/sim/weapons.h"
#include "game/tests/check.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace {

Tuning g_tuning;

// The player flies on by himself, straight or in a wide bend, and cannot be lost; raiders are put before him.
struct Meeting {
    Fight fight;
    std::vector<Event> events;
    ShipInput hand;
    std::vector<uint32_t> theirs;
    Meeting(uint64_t seed, std::initializer_list<ShipKind> kinds, float skill = 0.7f)
    {
        fight = fight_in_peace(seed, g_tuning, false, {0, 0, 0}, {1, 0, 0, 0});
        hand.thrust.z = 1;
        int i = 0;
        for (const ShipKind kind : kinds) {
            const glm::dvec3 at = {300.0 * (i % 3 - 1), 120.0 * (i / 3), -2600.0 - 90 * i};
            theirs.push_back(world_add(fight.world, g_tuning, kind, kTheirs, at, glm::angleAxis(3.14159265358979, glm::dvec3(0, 1, 0))).id);
            fight_joins(fight, theirs.back(), skill, 0);
            ++i;
        }
    }
    Ship& me() { return *world_find(fight.world, fight.player); }
    Ship* ship(uint32_t id) { return world_find(fight.world, id); }
    Pilot& pilot(uint32_t id) { return *std::ranges::find(fight.pilots, id, &Pilot::ship); }
    void step()
    {
        events.clear();
        me().shield = me().hull = 1;
        fight_step(fight, hand, events);
    }
};

void lancer(bool says)
{
    int passes = 0, early = 0, shot = 0;
    double sum = 0;
    for (uint64_t seed = 1; seed <= 12; ++seed) {
        Meeting m(seed, {ShipKind::Lancer});
        m.hand.turn.y = seed % 2 ? 0.12f : 0;
        const uint32_t he = m.theirs[0];
        bool attacking = false, fired = false;
        double closest = 1e9, lit = 0;
        for (int i = 0; i < 120 * 90; ++i) {
            m.step();
            const Ship& s = *m.ship(he);
            const double away = glm::distance(s.place, m.me().place);
            const Pilot& p = m.pilot(he);
            if (says && seed == 1 && i % 60 == 0) std::printf("  %5.1f s  %-9s %5.0f m, %4.0f m/s, %3.0f degrees off, lamp %.1f%s\n", i * kStep, attacks(p) ? "attack" : p.aim == Pilot::Aim::BreakOff ? "off" : "waits", away, glm::length(s.speed), glm::degrees(std::acos(std::clamp(glm::dot(nose_of(s), glm::normalize(m.me().place - s.place)), -1.0, 1.0))), static_cast<double>(s.glow), fired ? ", has fired" : "");
            const bool fires = std::ranges::any_of(m.events, [&](const Event& e) { return e.ship == he && (e.what == Event::What::Laser || e.what == Event::What::GunShot); });
            if (attacks(p) && !attacking) attacking = true, fired = false, closest = 1e9;
            lit = s.glow > 0 ? lit + kStep : 0;
            if (fires && !fired) early += lit < kLancerShows - 0.05, fired = true;
            if (attacking) closest = std::min(closest, away);
            if (attacking && !attacks(p)) attacking = false, ++passes, shot += fired, sum += closest;
        }
    }
    std::printf("a lancer: %d passes in 18 minutes, %d with shots, no closer than %.0f m on average when he breaks off\n", passes, shot, sum / std::max(passes, 1));
    CHECK(passes >= 30 && shot >= 0.7 * passes && early == 0, "%d passes, %d with shots, %d without a warning", passes, shot, early);
}

// Of all points that attacks may cost, never more are spent; somebody always may; at most one of them is where the player does not look when he begins. And each attack ends with a straight flight.
void purse()
{
    int most = 0, alone = 0, straight = 0, ended = 0;
    double fire = 0, all = 0;
    for (uint64_t seed = 1; seed <= 8; ++seed) {
        Meeting m(seed, {ShipKind::Light, ShipKind::Light, ShipKind::Heavy, ShipKind::Light, ShipKind::Light, ShipKind::Light});
        m.hand.turn.y = 0.15f;
        std::map<uint32_t, bool> was;
        std::map<uint32_t, std::pair<double, glm::dvec3>> after;
        for (int i = 0; i < 120 * 90; ++i) {
            m.step();
            float spent = 0;
            int who = 0;
            for (const uint32_t id : m.theirs) {
                const Pilot& p = m.pilot(id);
                const bool now = attacks(p) && p.whom == m.fight.player;
                if (now) spent += raider_costs(m.ship(id)->kind), ++who;
                if (was[id] && p.aim == Pilot::Aim::BreakOff) after[id] = {0, glm::normalize(m.ship(id)->speed)}, ++ended;
                else if (p.aim != Pilot::Aim::BreakOff) after.erase(id);
                if (auto a = after.find(id); a != after.end() && (a->second.first += kStep) > 1.4) straight += glm::dot(glm::normalize(m.ship(id)->speed), a->second.second) > 0.94, after.erase(a);
                was[id] = now;
            }
            CHECK(who <= 1 || spent <= g_tuning.fight.purse + 0.01f, "%.0f points by %d", static_cast<double>(spent), who);
            most = std::max(most, who), alone += i > 1200 && who == 0, fire += who, all += 1;
        }
    }
    std::printf("of six: %d at once at most, %.1f on average; nobody for %.1f %% of the time; %d of %d attacks end with a straight flight\n", most, fire / all, 100.0 * alone / all, straight, ended);
    CHECK(most >= 3 && most <= 4 && alone < 0.12 * all && straight >= 0.75 * ended, "%d, %d, %d of %d", most, alone, straight, ended);
    // Too dear for the purse, but alone: he may.
    Meeting m(3, {ShipKind::Bulwark});
    m.fight.purse = 2;
    bool did = false;
    for (int i = 0; i < 120 * 30; ++i) m.step(), did |= attacks(m.pilot(m.theirs[0]));
    CHECK(did, "somebody always may");
    // The time during which he cannot see somebody who attacks is short.
    CHECK(in_view(m.me(), m.me().place + nose_of(m.me()) * 100.0) && !in_view(m.me(), m.me().place - nose_of(m.me()) * 100.0), "ahead and behind");
}

void gnats()
{
    // All at once, close, and back at once.
    Meeting m(5, {ShipKind::Gnat, ShipKind::Gnat, ShipKind::Gnat, ShipKind::Gnat, ShipKind::Gnat});
    double near = 0, all = 0, busy = 0;
    int hits = 0;
    for (int i = 0; i < 120 * 60; ++i) {
        m.step();
        for (const uint32_t id : m.theirs) busy += attacks(m.pilot(id)), near += glm::distance(m.ship(id)->place, m.me().place) < 700, all += 1;
        for (const Event& e : m.events) hits += (e.what == Event::What::HitShield || e.what == Event::What::HitHull) && e.ship == m.fight.player;
    }
    std::printf("gnats: each attacks for %.0f %% of the time, and is within 700 m for %.0f %%; %d hits in a minute\n", 100 * busy / all, 100 * near / all, hits);
    CHECK(busy / all > 0.5 && near / all > 0.6 && hits > 100, "%.2f %.2f %d", busy / all, near / all, hits);
}

void bulwark()
{
    // Whoever goes straight on before it has its bow before him, and whoever goes round it fast has not.
    const auto shows = [](double aside) {
        Meeting m(7, {ShipKind::Bulwark});
        double bow = 0, all = 0;
        for (int i = 0; i < 120 * 60; ++i) {
            const Ship& he = *m.ship(m.theirs[0]);
            Ship& me = m.me();
            if (aside > 0 && i > 120 * 10) {                 // in a circle of so many metres, at 180 m/s
                const double a = i * kStep * 180 / aside;
                me.place = he.place + he.speed * kStep + glm::dvec3(std::cos(a), 0, std::sin(a)) * aside, me.speed = {};
            }
            m.step();
            if (i < 120 * 14) continue;
            const Ship& now = *m.ship(m.theirs[0]);
            bow += glm::dot(nose_of(now), glm::normalize(m.me().place - now.place)) > std::cos(glm::radians(static_cast<double>(g_tuning.bow.wide))), all += 1;
        }
        return bow / all;
    };
    const double far = shows(900), close = shows(160);
    std::printf("a bulwark's bow looks at somebody 900 m away for %.0f %% of the time, at somebody 160 m away for %.0f %%\n", 100 * far, 100 * close);
    CHECK(far > 0.8 && close < 0.35, "%.2f %.2f", far, close);
}

void gangs()
{
    uint64_t chance = 4;
    int kinds_most = 0, alone = 0;
    for (int trial = 0; trial < 2000; ++trial) {
        uint8_t met = 0;
        for (int meeting = 0; meeting < 25; ++meeting) {
            const Rank rank = static_cast<Rank>(meeting % 3);
            const uint8_t before = met;
            const std::vector<ShipKind> gang = gang_of(rank, 3 + meeting % 2, met, chance);
            std::vector<ShipKind> kinds = gang;
            std::ranges::sort(kinds);
            kinds.erase(std::unique(kinds.begin(), kinds.end()), kinds.end());
            kinds_most = std::max(kinds_most, static_cast<int>(kinds.size()));
            for (const ShipKind k : kinds) if (met_bit(k) && !(before & met_bit(k))) { ++alone; CHECK(kinds.size() == 1 && (met & met_bit(k)), "a new kind comes alone"); }
            CHECK(!gang.empty() && gang.size() <= 10 && !(rank == Rank::Novices && std::ranges::count(gang, ShipKind::Bulwark)), "%zu of them", gang.size());
        }
        CHECK(met == kMetAll, "after 25 meetings one has seen them all: %d", met);
    }
    CHECK(kinds_most == 2 && alone == 3 * 2000, "%d kinds, %d new ones", kinds_most, alone);
    int of[3][3] = {};
    for (int danger = 0; danger < 3; ++danger) for (int i = 0; i < 1000; ++i) ++of[danger][static_cast<int>(rank_by(danger, i / 1000.0))];
    CHECK(of[0][0] > 700 && of[0][2] < 50 && of[2][2] > 400 && of[1][1] == 500, "worse where one is told so");
}

}   // namespace

int main(int argc, char**)
{
    if (const std::string wrong = tuning_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "game/tuning.txt", g_tuning); !wrong.empty()) return std::printf("FAIL %s\n", wrong.c_str()), 1;
    if (const std::string wrong = hulls_load(std::filesystem::path(VKPLAY_SOURCE_ASSETS) / "game/hulls", g_tuning.hulls); !wrong.empty()) return std::printf("FAIL %s\n", wrong.c_str()), 1;
    lancer(argc > 1), purse(), gnats(), bulwark(), gangs();
    return all_checked("raiders");
}
