// The player and everybody around Kestrel: what they think of him, what they tell him, what they do when he looks into their holds or shoots at them.
#include "check.h"
#include "game/chatter.h"
#include "game/journey.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace {

Tuning g_tuning;
System g_system;

void standing()
{
    Standing s;
    CHECK(feels(s[Owner::Guild]) == Feels::Neutral && feels(-50) == Feels::Hostile && feels(-20) == Feels::Dislikes && feels(30) == Feels::Likes && feels(80) == Feels::Friend, "words");
    standing_moves(s, Owner::Guild, 10);
    CHECK(s[Owner::Guild] == 10 && std::abs(s[Owner::Port] - 4) < 1e-9 && std::abs(s[Owner::Watch] - 9) < 1e-9 && s[Owner::Private] == 0, "his friends hear of it");
    standing_moves(s, Owner::Private, -35);
    CHECK(s[Owner::Private] == -35 && s[Owner::Guild] == 10 && std::abs(s[Owner::Watch] + 8.5) < 1e-9, "a yacht has no friends but the law");
    for (int i = 0; i < 40; ++i) standing_moves(s, Owner::Miners, -20);
    CHECK(s[Owner::Miners] == -100 && s[Owner::Watch] == -100, "there is an end to it");
    standing_heals(s, 3600);
    CHECK(std::abs(s[Owner::Miners] + 40) < 1e-6, "time heals, slowly");
    standing_heals(s, 36000);
    CHECK(s[Owner::Miners] == -10 && s[Owner::Guild] >= -10, "and not all of it");
}

// A journey beside somebody of a kind, who is under way and stays before the player's nose.
struct Meeting {
    Journey j;
    uint32_t craft = 0;
    std::vector<Event> events;
    bool armed = false, stares = false;         // his weapons are out; his nose is on it

    const Craft* who() const { return craft_find(*j.traffic.life, craft); }
    uint32_t ship() const { const auto n = j.traffic.near.find(craft); return n == j.traffic.near.end() ? 0 : n->second; }
    // He flies along, 400 metres beside it.
    void step(int many = 1)
    {
        for (int i = 0; i < many; ++i) {
            if (Ship* me = world_find(j.fight.world, j.fight.player); me && who()) {
                const Flown f = craft_at(*j.traffic.life, *who(), static_cast<double>(j.fight.world.step) * kStep);
                me->place = j.system.places[0].place + f.at + glm::dvec3(0, 400, 0), me->speed = f.speed, me->hull = 1, me->shield = 1;
                if (stares) me->facing = glm::quatLookAt(glm::dvec3(0, -1, 0), glm::dvec3(1, 0, 0)), me->spin = {};
            }
            events.clear();
            j.hand.target = ship();
            ShipInput in;
            in.armed = armed;
            (void)journey_step(j, in, false, events);
        }
    }
};
std::optional<Meeting> meets(uint64_t seed, const std::function<bool(const Craft&)>& right)
{
    Meeting m{.j = journey_begin(seed, g_system, g_tuning, false, 0)};
    journey_at(m.j, 0, place_things(g_system, 0, seed));
    m.j.raid.next = 1e9, m.j.wingman = 0, m.j.fight.pilots.clear();
    std::erase_if(m.j.fight.world.ships, [&](const Ship& s) { return s.id != m.j.fight.player; });
    for (int tries = 0; tries < 200; ++tries) {
        const Life& life = *m.j.traffic.life;
        const double now = static_cast<double>(m.j.fight.world.step) * kStep;
        for (const Craft& c : life.craft) {
            const Flown f = craft_at(life, c, now);
            if (!right(c) || f.docked || f.carried || c.course.fast_to > 0 || (c.beat < 0 && (now < c.leaves + 12 || c.arrives < now + 40))) continue;
            m.craft = c.id;
            m.step(3);
            if (m.ship()) return m;
        }
        m.step(240);
    }
    return {};
}
bool trades(const Craft& c) { return c.owner != Owner::Watch && c.owner != Owner::Private && c.beat < 0; }

void holds()
{
    // An honest one: after three seconds one knows, and he grumbles.
    auto m = meets(1, [](const Craft& c) { return trades(c) && c.hides == Craft::Hides::Nothing && c.order == Craft::Order::Carries; });
    CHECK(m.has_value(), "somebody honest");
    if (!m) return;
    m->j.hand.scans = true;
    m->step(120 * 2);
    CHECK(m->j.contact.scanned > 1.5 && m->j.contact.seen.empty(), "not before three seconds");
    m->step(130);
    const auto seen = m->j.contact.seen.find(m->craft);
    CHECK(seen != m->j.contact.seen.end() && !seen->second.caught && seen->second.hold == hold_of(*m->who()) && seen->second.hold.find(kWareNames[static_cast<size_t>(m->who()->ware)]) != std::string::npos, "%s", seen == m->j.contact.seen.end() ? "?" : seen->second.hold.c_str());
    CHECK(m->j.contact.reply && m->j.contact.standing[m->who()->owner] == 0, "he says something, and that is all");
    std::printf("  %s: %s\n", m->j.contact.reply->who.c_str(), m->j.contact.reply->words.c_str());
    m->j.hand.scans = false, m->step(10);
    CHECK(m->j.contact.scans == 0, "let go");

    // The Watch: once is a mistake.
    auto w = meets(2, [](const Craft& c) { return c.owner == Owner::Watch; });
    CHECK(w.has_value(), "a patrol");
    if (!w) return;
    for (int i = 0; i < 2; ++i) {
        const double before = w->j.contact.standing[Owner::Watch];
        w->j.contact.seen.clear(), w->j.contact.reply.reset(), w->j.hand.scans = true;
        w->step(120 * 3 + 20);
        CHECK(w->j.contact.reply && (w->j.contact.standing[Owner::Watch] < before - 5) == (i == 1), "the Watch, time %d: %.1f", i + 1, w->j.contact.standing[Owner::Watch]);
        w->j.hand.scans = false, w->step(3);
    }
}

void smugglers()
{
    int fled = 0, fought = 0, away = 0;
    for (uint64_t seed = 1; seed <= 14; ++seed) {
        auto m = meets(seed, [](const Craft& c) { return c.hides != Craft::Hides::Nothing && c.beat < 0; });
        if (!m) continue;
        const std::string name = m->who()->name;
        m->j.hand.scans = true;
        int step = 0;
        for (; step < 120 * 6 && !m->j.contact.seen.contains(m->craft); ++step) m->step();
        CHECK(m->j.contact.seen.contains(m->craft) && m->j.contact.seen[m->craft].caught && m->j.contact.seen[m->craft].hold.find("no paper") != std::string::npos, "it is found");
        m->j.hand.scans = false;
        if (m->j.contact.reply && seed < 6) std::printf("  %s: %s\n", name.c_str(), m->j.contact.reply->words.c_str());
        fought += fight_enemies(m->j.fight) == 2;
        CHECK(fight_enemies(m->j.fight) == 0 || fight_enemies(m->j.fight) == 2, "two friends or none");
        if (!m->who() || m->who()->order != Craft::Order::Runs) continue;
        ++fled;
        std::erase_if(m->j.fight.world.ships, [](const Ship& s) { return s.side == kTheirs; });
        // He goes faster and faster, without a jump, and is gone through the lane.
        double fastest = 0, jump = 0;
        glm::dvec3 before = craft_at(*m->j.traffic.life, *m->who(), m->j.traffic.life->now).at;
        double then = m->j.traffic.life->now;
        for (int i = 0; i < 120 * 200 && m->who() && m->who()->order == Craft::Order::Runs; ++i) {
            m->step();
            if (!m->who() || m->who()->order != Craft::Order::Runs) break;
            const double now = m->j.traffic.life->now;
            const Flown f = craft_at(*m->j.traffic.life, *m->who(), now);
            const double went = glm::distance(f.at, before) / std::max(now - then, 1e-6);
            fastest = std::max(fastest, went), jump = std::max(jump, went - glm::length(f.speed)), before = f.at, then = now;
        }
        CHECK(fastest > 180 && fastest < 420 && jump < 25, "%s runs with up to %.0f m/s, and jumps by %.1f", name.c_str(), fastest, jump);
        for (int i = 0; i < 120 * 10 && m->who(); ++i) m->step();
        CHECK(!m->who(), "gone");
        away += !m->who();
    }
    std::printf("smugglers: %d ran, %d had friends, %d got away\n", fled, fought, away);
    CHECK(fled >= 6 && fought >= 1, "some run and some fight");
}

// By weapons that he really fires.
void shot_at()
{
    auto m = meets(4, [](const Craft& c) { return trades(c) && c.trade == Trade::Hauler; });
    if (!m) m = meets(5, [](const Craft& c) { return trades(c) && c.hides == Craft::Hides::Nothing; });
    CHECK(m.has_value(), "somebody to be shot at");
    if (!m) return;
    std::ranges::find(m->j.traffic.life->craft, m->craft, &Craft::id)->hides = Craft::Hides::Nothing;
    const Owner owner = m->who()->owner;
    const auto hit = [&](float strength) {
        std::vector<Event> events = {{.what = Event::What::HitShield, .ship = m->ship(), .other = m->j.fight.player, .strength = strength}};
        contact_step(m->j, m->j.hand, events);
    };
    hit(0.1f);
    CHECK(m->j.contact.standing[owner] == 0 && m->j.contact.reply, "once is a mistake: %s", m->j.contact.reply ? m->j.contact.reply->words.c_str() : "");
    m->step(120 * 6);
    hit(0.1f);
    CHECK(m->j.contact.standing[owner] < -5 && m->j.contact.standing[Owner::Watch] < 5, "twice is none");
    std::vector<Event> events = {{.what = Event::What::ShipGone, .ship = m->ship(), .other = m->j.fight.player, .strength = 90}};
    contact_step(m->j, m->j.hand, events);
    CHECK(m->j.contact.standing[owner] < -40 && m->j.contact.standing[Owner::Watch] < -12, "and that is a crime: %.0f, %.0f", m->j.contact.standing[owner], m->j.contact.standing[Owner::Watch]);
    CHECK(!m->j.contact.news.empty(), "he is told");

    // Too much of it, and the Watch comes. Not as raiders, and those who talk like raiders keep quiet.
    m->j.contact.standing[Owner::Watch] = -70;
    Chatter chatter;
    bool warned = false;
    for (int i = 0; i < 120 * 12 && m->j.contact.hunters.empty(); ++i) m->step(), warned |= m->j.contact.reply && m->j.contact.reply->words.find("Engines off") != std::string::npos;
    CHECK(warned && m->j.contact.hunters.size() == 3 && fight_enemies(m->j.fight) == 3, "%zu hunters", m->j.contact.hunters.size());
    CHECK(world_find(m->j.fight.world, m->j.contact.hunters[0])->kind == ShipKind::Fighter, "fighters");
    for (int i = 0; i < 120 * 5; ++i) {
        m->step();
        const auto said = chatter_hears(chatter, m->j, m->events, kStep);
        CHECK(!said || said->civil, "%s", said ? said->words.c_str() : "");
    }
    contact_forgives(m->j.contact);
    CHECK(m->j.contact.standing[Owner::Watch] == -20 && m->j.contact.hunters.empty(), "another round: he has paid");
}

// He flies about with his weapons out, and nobody has done anything to him.
void drawn()
{
    const auto said = [](const Meeting& m) { return m.j.contact.reply ? m.j.contact.reply->words : std::string(); };
    auto m = meets(6, [](const Craft& c) { return trades(c) && c.hides == Craft::Hides::Nothing && c.order == Craft::Order::Carries; });
    CHECK(m.has_value(), "somebody to be afraid");
    if (!m) return;
    Contact& c = m->j.contact;
    const Owner owner = m->who()->owner;
    m->j.contact.reply.reset(), m->stares = true;
    m->step(120 * 4);
    CHECK(said(*m).empty(), "nobody minds a nose: %s", said(*m).c_str());
    m->armed = true;
    m->step(120 * 4);
    CHECK(c.feared.contains(m->craft) && !said(*m).empty() && c.standing[owner] == 0, "he says so: %s", said(*m).c_str());
    std::printf("  a trader before the barrels: %s\n", said(*m).c_str());
    m->step(120 * 5);
    CHECK(c.standing[owner] <= -3 && m->who() && m->who()->order == Craft::Order::Runs, "then he runs: %.1f, %s", c.standing[owner], said(*m).c_str());

    // A patrol: an order, and thanks; or an order, and an entry.
    for (const bool obeys : {true, false}) {
        auto w = meets(obeys ? 3 : 5, [](const Craft& c) { return c.owner == Owner::Watch; });
        CHECK(w.has_value(), "a patrol");
        if (!w) return;
        w->j.contact.reply.reset(), w->armed = true;
        const double before = w->j.contact.standing[Owner::Watch];
        int steps = 0;
        for (; steps < 120 * 6 && w->j.contact.ordered_by.empty(); ++steps) w->step();
        CHECK(!w->j.contact.ordered_by.empty() && said(*w).find("away") != std::string::npos, "an order after %.1f s: %s", steps * kStep, said(*w).c_str());
        w->armed = !obeys;
        w->step(120 * 12);
        std::printf("  the Watch, to somebody who %s: %s\n", obeys ? "obeys" : "does not", said(*w).c_str());
        CHECK((w->j.contact.standing[Owner::Watch] < before) == !obeys, "%.1f before, %.1f now", before, w->j.contact.standing[Owner::Watch]);
    }

    // And no station takes him in.
    Journey j = journey_begin(3, g_system, g_tuning, false, 0);
    j.caught = 0, j.raid.next = 1e9;
    journey_at(j, 0, place_things(g_system, 0, 3));
    std::vector<Event> events;
    ShipInput in;
    const auto step = [&](int many) { for (int i = 0; i < many; ++i) events.clear(), (void)journey_step(j, in, false, events); };
    const Post& p = j.traffic.life->posts[0];
    Ship& me = *world_find(j.fight.world, j.fight.player);
    me.place = g_system.places[0].place + p.at + glm::dvec3(p.keeps_away + 1500, 400, 900), me.speed = {}, me.throttle = 0, j.carried = {.not_again = 1e9};
    in.armed = true, step(240);
    j.hand.post = 0, j.hand.hails = true, step(1);
    j.hand.answer = 1, step(1);
    CHECK(j.docking.state == Docking::State::None && j.contact.reply->words.find("weapons out") != std::string::npos, "%s", j.contact.reply->words.c_str());
    in.armed = false, step(240);
    if (j.contact.choices.empty()) j.hand.hails = true, step(1);
    j.hand.answer = 1, step(1);
    CHECK(j.docking.state == Docking::State::ByHand, "without them he gets it: %s", j.contact.reply->words.c_str());
    in.armed = true, step(120 * 2);
    CHECK(j.docking.state == Docking::State::ByHand && j.contact.reply->words.find("lose that berth") != std::string::npos, "%s", j.contact.reply->words.c_str());
    step(120 * 7);
    CHECK(j.docking.state == Docking::State::None, "and that is what happens");
}

void talks()
{
    auto m = meets(6, [](const Craft& c) { return trades(c) && c.hides == Craft::Hides::Nothing && c.order == Craft::Order::Carries; });
    CHECK(m.has_value(), "somebody to talk to");
    if (!m) return;
    const auto asks = [&](int what) {
        m->j.contact.reply.reset(), m->j.hand.answer = what;
        m->step();
        return m->j.contact.reply ? m->j.contact.reply->words : std::string();
    };
    m->j.hand.hails = true, m->step();
    CHECK(m->j.contact.choices.size() == 4 && m->j.contact.reply && !m->j.hand.hails, "he answers");
    const Craft c = *m->who();
    const std::string where = asks(1), what = asks(2), raiders = asks(3);
    std::printf("  %s, %s\n  - where: %s\n  - what: %s\n  - raiders: %s\n", c.name.c_str(), craft_says(*m->j.traffic.life, c).c_str(), where.c_str(), what.c_str(), raiders.c_str());
    CHECK(where.find(m->j.traffic.life->posts[c.to].name) != std::string::npos && what.find(kWareNames[static_cast<size_t>(c.ware)]) != std::string::npos && !raiders.empty(), "it is true");
    (void)asks(4);
    CHECK(m->j.contact.choices.empty(), "over");
    // Whoever does not like him says less.
    m->j.contact.standing[c.owner] = -30, m->j.hand.hails = true, m->step();
    CHECK(asks(2).find(kWareNames[static_cast<size_t>(c.ware)]) == std::string::npos, "none of his business");
    m->j.hand.hails = true, m->step();
    CHECK(m->j.contact.choices.empty(), "the same key ends it");
    // Every station says what it needs, and it is so.
    Life& life = *m->j.traffic.life;
    for (size_t i = 0; i < life.posts.size(); ++i) {
        const Post& p = life.posts[i];
        if (p.keeps_away <= 0) continue;
        m->craft = 0;
        Ship& me = *world_find(m->j.fight.world, m->j.fight.player);
        me.place = m->j.system.places[0].place + p.at + glm::dvec3(0, p.keeps_away + 900, 0), me.speed = {};
        m->j.hand.post = static_cast<int>(i), m->j.hand.hails = true, m->step();
        const std::string needs = asks(2), sells = asks(3);
        if (i < 3) std::printf("  %s: needs %s sells %s\n", p.name.c_str(), needs.c_str(), sells.c_str());
        bool one = false;
        for (size_t w = 0; w < kWares; ++w) one |= p.makes[w] < 0 && needs.find(std::string(kWareNames[w]).substr(1)) != std::string::npos;
        CHECK(one && !sells.empty(), "%s: %s", p.name.c_str(), needs.c_str());
        (void)asks(4);
    }
}

}   // namespace

// He asks for a berth at every station and is flown in; at the port, and at another one, he does it himself as well.
void lands()
{
    Journey j = journey_begin(3, g_system, g_tuning, false, 0);
    j.caught = 0;
    journey_at(j, 0, place_things(g_system, 0, 3));
    const glm::dvec3 middle = g_system.places[0].place;
    std::vector<Event> events;
    const auto step = [&](ShipInput in = {}) { events.clear(), (void)journey_step(j, in, false, events); return world_find(j.fight.world, j.fight.player); };
    const auto answers = [&](int what) { j.hand.answer = what, (void)step(); };
    double worst = 0;
    for (size_t i = 0; i < j.traffic.life->posts.size(); ++i) {
        const Post& p = j.traffic.life->posts[i];
        if (p.keeps_away <= 0) continue;
        for (const bool hand : {false, true}) {
            if (hand && p.kind != Post::Kind::Port && p.kind != Post::Kind::Habitat) continue;
            Ship* me = world_find(j.fight.world, j.fight.player);
            me->place = middle + p.at + glm::dvec3(p.keeps_away + 1500, 400, 900), me->speed = {}, me->hull = 0.5f, me->missiles = 1, j.carried = {.not_again = 1e9};
            j.hand.post = static_cast<int>(i), j.hand.hails = true, (void)step();
            answers(1);
            CHECK(j.docking.state == Docking::State::ByHand && j.contact.reply && j.contact.reply->words.find("Granted") == 0, "%s: %s", p.name.c_str(), j.contact.reply ? j.contact.reply->words.c_str() : "nothing");
            if (!hand) answers(1);
            CHECK(hand || j.docking.state == Docking::State::Automatic, "it takes him in");
            double seconds = 0, jump = 0, room = 1e9;
            glm::dvec3 before = world_find(j.fight.world, j.fight.player)->place;
            for (; seconds < 240 && j.docking.state != Docking::State::Docked; seconds += kStep) {
                ShipInput in;
                if (hand && j.docking.state == Docking::State::ByHand) {
                    // A careful pilot: towards the next corner of the line, as fast as is asked for.
                    me = world_find(j.fight.world, j.fight.player);
                    static size_t next;
                    if (seconds == 0) next = 0;
                    const auto& way = j.docking.way;
                    while (next + 2 < way.size() && glm::distance(me->place - middle, way[next]) < 45) ++next;
                    const glm::dvec3 to = glm::inverse(me->facing) * glm::normalize(middle + way[next] - me->place);
                    in.turn = {static_cast<float>(std::clamp(to.y * 3, -0.8, 0.8)), static_cast<float>(std::clamp(-to.x * 3, -0.8, 0.8)), 0};
                    if (to.z > 0) in.turn.y = to.x > 0 ? -0.8f : 0.8f;
                    in.thrust.z = glm::length(me->speed) < 0.8 * static_cast<double>(j.docking.limit) ? 1.0f : -1.0f;
                }
                me = step(in);
                CHECK(me != nullptr, "he lives");
                if (!me) return;
                jump = std::max(jump, glm::distance(me->place, before) / kStep), before = me->place;
                if (j.docking.state != Docking::State::Settles && j.docking.state != Docking::State::Docked)
                    for (const Station& s : j.fight.grid.others) room = std::min(room, station_distance(s, me->place));
            }
            std::printf("  %s, %s: %.0f s, %.0f m from every wall, at most %.0f m/s, score %.2f: %s\n", p.name.c_str(), hand ? "by hand" : "taken in", seconds, room, jump, docking_score(j.docking), j.contact.reply ? j.contact.reply->words.c_str() : "");
            worst = std::max(worst, seconds);
            const auto full = static_cast<uint32_t>(j.fight.tuning.ships[static_cast<size_t>(ShipKind::Sparrow)].missiles);
            CHECK(j.docking.state == Docking::State::Docked && jump < (hand ? 420 : 150) && room > 3, "%s: he is in", p.name.c_str());
            CHECK(world_find(j.fight.world, j.fight.player)->missiles == full, "racks");
            for (int k = 0; k < 120 * 10; ++k) (void)step();
            me = world_find(j.fight.world, j.fight.player);
            CHECK(me->hull > 0.9f && me->missiles == full && glm::length(me->speed) == 0 && desk_seen(j).cards.size() == 5, "mended, and the station shows what it has: hull %.2f", me->hull);
            CHECK(glm::dot(nose_of(*me), j.docking.out) > 0.99, "he looks out");
            j.desk_hand = {.page = static_cast<int>(Desk::Page::Leave), .does = 1}, (void)step();
            CHECK(j.docking.state == Docking::State::None && glm::length(world_find(j.fight.world, j.fight.player)->speed) > 15, "he leaves");
            for (int k = 0; k < 120 * 3; ++k) (void)step();
        }
    }
    std::printf("the longest took %.0f s\n", worst);
}

int main()
{
    if (const std::string problem = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    if (const std::string problem = system_load(VKPLAY_SOURCE_ASSETS "/game/system.txt", g_system); !problem.empty()) return std::printf("%s\n", problem.c_str()), 1;
    standing(), holds(), talks(), shot_at(), drawn(), smugglers(), lands();
    return all_checked("contact");
}
