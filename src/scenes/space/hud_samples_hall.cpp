// The screens of the workshop as the game fills them in, for previews and tests: a journey in which he has landed at Kestrel and has gone down into the hall, and the eye of the hall, which shows where the places of his ship are.
#include "scenes/space/hud_samples.h"

#include "base/camera.h"
#include "game/journey.h"
#include "scenes/space/ship_outline.h"
#include "scenes/space/workshop_shown.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>

using glm::vec3;

namespace {

struct Rules {
    Tuning tuning;
    System system;
    std::filesystem::path assets;
    bool there = false;
    Rules()
    {
        for (const char* folder : {"assets", VKPLAY_SOURCE_ASSETS}) {
            assets = folder;
            there = tuning_load(assets / "game/tuning.txt", tuning).empty() && hulls_load(assets / "game/hulls", tuning.hulls).empty() && system_load(assets / "game/system.txt", system).empty();
            if (there) return;
        }
    }
};
const Rules& rules() { static const Rules known; return known; }
struct Hall {
    Journey j;
    WorkshopEye eye;
    Hall() : j(journey_begin(3, rules().system, rules().tuning, false, 0))
    {
        if (!rules().there) return;
        journey_at(j, 0, place_things(rules().system, 0, 3)), j.raid.next = 1e9, j.caught = 0, j.wingman = 0, j.fight.pilots.clear();
        std::erase_if(j.fight.world.ships, [&](const Ship& s) { return s.id != j.fight.player; });
        run(0.05);
        const auto& posts = j.traffic.life->posts;
        (void)docking_asks(j, static_cast<uint32_t>(std::ranges::find(posts, "Kestrel", &Post::name) - posts.begin()));
        j.docking.state = Docking::State::Settles, j.docking.since = 10, j.docking.from = j.docking.way.back();
        run(6), hand({.opens = true}, kSinks + kComesDown + 0.1);
    }
    void run(double seconds) { std::vector<Event> events; for (int i = 0; i < static_cast<int>(std::lround(seconds / kStep)); ++i) events.clear(), (void)journey_step(j, {}, false, events); }
    void hand(WorkshopHand does, double then = 0.05) { j.workshop_hand = does, run(kStep + then); }
};
struct Visit {
    size_t ship = 1;                    // of kOwn: a Harrier
    double credits = 12480;
    Bay bay = Bay::Laser;
    int offer = -1;                     // -1: only the place, he has not gone into it
    bool by_hand = false, takes = false, corvette = false;
};
HudFacts hall(HudSample how, const Visit& v)
{
    static const Hall first;                                // he comes down once; each picture begins there
    HudFacts f;
    f.alive = true, f.under_way = true, f.since_begin = 60, f.hold = "4 / 16 t", f.pointer = {5, 5};
    if (!rules().there) return f;
    Hall h = first;
    Purse& p = h.j.purse;
    p.credits = how == HudSample::Long ? 1312480 : v.credits, p.parked[v.ship] = {.his = true, .arms = arms_built(kOwn[v.ship].kind)}, p.corvette = v.corvette;
    fighter_takes(p, v.ship), p.racks = 1, p.jets = 1, h.j.workshop.shown = p.arms;
    if (v.bay != Bay::kCount) h.hand({.bay = static_cast<int>(v.bay)}, 0.5);
    if (v.offer >= 0) h.hand({.offer = v.offer}, 2 * kFolds + kExchanges + 0.2);
    if (v.by_hand) h.hand({.turns = true});
    if (v.takes) h.hand({.takes = true});
    workshop_eye_step(h.eye, h.j.workshop, 0);
    const WorkshopLook looks = workshop_eye(h.eye);
    f.shop = shop_facts(h.j, camera_projection(looks.fov, 16.0f / 9) * glm::lookAt(looks.from, looks.to, vec3(0, 1, 0)));
    f.fov_y = looks.fov, f.purse = thousands(p.credits) + " credits";
    static std::map<ShipKind, ShipOutline> outlines;
    const auto kind = static_cast<size_t>(kOwn[v.ship].kind);
    if (const auto [it, is_new] = outlines.try_emplace(kOwn[v.ship].kind); is_new) it->second = outline_of(*rules().tuning.hulls.of[kind], stands_upright(rules().tuning.hulls.parts[kind]));
    f.own_ship.outline = &outlines[kOwn[v.ship].kind];
    if (how == HudSample::Empty) f.shop.seen.offers.clear(), f.shop.seen.bars.clear(), f.shop.seen.text.clear(), f.shop.seen.button.clear(), f.shop.seen.needs.clear(), f.shop.offer = 0;
    return f;
}
HudFacts rooms(HudSample how) { return hall(how, {.bay = Bay::kCount}); }
HudFacts weapons(HudSample how)
{
    HudFacts f = hall(how, {.offer = 2});
    if (how == HudSample::Long) f.shop.seen.button = "Swap, get 1,312,480", f.shop.says = "One after the other: the first has to be in before the second.", f.shop.good = false;
    return f;
}
HudFacts place(HudSample how) { return hall(how, {.bay = Bay::Gun}); }                                                     // before he goes into one: all of the ship
HudFacts own_part(HudSample how) { return hall(how, {.offer = 0}); }                                                        // what is his already
HudFacts by_hand(HudSample how) { return hall(how, {.credits = 900, .bay = Bay::Gun, .offer = 2, .by_hand = true}); }       // and cannot be paid
HudFacts missiles(HudSample how) { return hall(how, {.bay = Bay::Missiles, .offer = 1, .takes = true}); }                   // he has just bought them
HudFacts built_in_gun(HudSample how) { return hall(how, {.ship = 3, .bay = Bay::Gun, .offer = 0}); }
HudFacts upgrade(HudSample how) { return hall(how, {.bay = Bay::Engines, .offer = 1}); }
HudFacts step_two(HudSample how) { return hall(how, {.bay = Bay::Tank, .offer = 1, .takes = true}); }                        // before the first
HudFacts triggers(HudSample how) { return hall(how, {.bay = Bay::Triggers, .offer = 3}); }
HudFacts budgets(HudSample how)
{
    HudFacts f = weapons(how);
    f.shop.budgets = {{"Energy", 31, 34, 40, "", "3 more with the lance"}, {"Weight", 46, 47, 60, "t", "1 t more with the lance"}, {"Heat", 22, 29, 30, "", "close to the limit"}};
    return f;
}
HudFacts ships(HudSample how) { return hall(how, {.ship = 0, .credits = 24480, .bay = Bay::Ships, .offer = how == HudSample::Long ? 4 : 1}); }
HudFacts ship_too_dear(HudSample how) { return hall(how, {.ship = 1, .bay = Bay::Ships, .offer = 3}); }
HudFacts ship_he_flies(HudSample how) { return hall(how, {.ship = 1, .bay = Bay::Ships, .offer = 1}); }
HudFacts corvette(HudSample how) { return hall(how, {.ship = 1, .bay = Bay::Ships, .offer = 5}); }
HudFacts training(HudSample how) { return hall(how, {.bay = Bay::Practice, .offer = 4, .corvette = how == HudSample::Long}); }
HudFacts night(HudSample how) { return hall(how, {.bay = Bay::Practice, .offer = kTheNight}); }

constexpr HudSampleOf kSamples[] = {{"rooms", rooms}, {"weapons", weapons}, {"place", place}, {"own", own_part}, {"by_hand", by_hand}, {"missiles", missiles}, {"bow", built_in_gun}, {"upgrade", upgrade}, {"step_two", step_two}, {"triggers", triggers},
                                    {"budgets", budgets}, {"ships", ships}, {"dear", ship_too_dear}, {"flown", ship_he_flies}, {"corvette", corvette}, {"training", training}, {"night", night}};

}   // namespace

std::span<const HudSampleOf> hud_samples_hall() { return kSamples; }
HudFacts hud_sample_place(size_t ship, int bay, bool inside) { return hall(HudSample::Plain, {.ship = ship, .bay = static_cast<Bay>(bay), .offer = inside ? 0 : -1}); }
