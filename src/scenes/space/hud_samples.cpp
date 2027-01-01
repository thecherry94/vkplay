#include "scenes/space/hud_samples.h"

#include "scenes/space/cockpit.h"
#include "scenes/space/pen.h"

#include <glm/gtc/matrix_transform.hpp>

#include <functional>

using glm::vec2;
using glm::vec3;

namespace {

// Every part of the kit once: what one looks at after a change to pen_kit.cpp or to a look.
void kit(Pen& pen, HoloSource* holo)
{
    const DisplayLook& l = look();
    const auto at = [&](float x, float y) { return vec2(x, y) * pen.unit(1.0f / 1440); };
    pen.behind();
    pen.head({"Workshop", "Harrier", "at Kestrel", "kestrel", {{"Credits", "12,480"}, {"Hold", "4 / 16 t"}}});
    float y = pen.group(at(120, 280), at(760, 0).x, "Weapons", "Size");
    constexpr Pen::Row kIs[] = {Pen::Row::Open, Pen::Row::Plain, Pen::Row::Lit, Pen::Row::Chosen};
    constexpr const char* kNames[] = {"Shoulder lasers", "Belly gun", "Missiles", "Lance"};
    constexpr const char* kSigns[] = {"laser", "gun", "missile", "scatter"};
    for (int i = 0; i < 4; ++i) {
        const float high = pen.unit(px(84)), x = at(120, 0).x, to = at(760, 0).x;
        pen.row({x, y}, {to, y + high}, kIs[i]), pen.emblem({x + pen.unit(px(44)), y + high / 2}, pen.unit(px(50)), kSigns[i], pen.ink(kIs[i], l.value));
        pen.write({x + pen.unit(px(90)), y + high / 2}, l.type.name, pen.ink(kIs[i], l.title), kNames[i]), pen.figures({to - pen.unit(px(24)), y + high / 2}, l.type.number, pen.ink(kIs[i], l.value), i == 3 ? "6,960" : "2");
        if (i < 3 && l.kind != LookKind::Ember) pen.hair({x, y + high}, to);
        y += high + pen.unit(px(l.kind == LookKind::Ember ? 7.0f : 2.0f));
    }
    pen.paragraph(at(120, 750), l.type.sentence, l.text, "Hold the trigger for a second, then one huge hit. After three it has to cool down.", at(640, 0).x);
    pen.limit(at(120, 860), at(550, 1040), {"Energy", 31, 34, 40, "", "3 more with the lance"}), pen.limit(at(620, 860), at(1050, 1040), {"Weight", 46, 47, 60, "t", "1 t more"}), pen.limit(at(1120, 860), at(1550, 1040), {"Heat", 22, 29, 30, "", "close to the limit"});
    const float right = at(1640, 0).x, wide = at(800, 0).x;
    pen.group(at(1640, 280), right + wide, "Against your beam laser");
    const Pen::Against kLines[] = {{"Damage a second", "58", "3.5 times", 1}, {"On shields", "80 %", "47 % less", -0.5f}, {"On hulls", "90 %", "50 % more", 0.5f}, {"Range", "2,000 m", "33 % more", 0.33f}, {"Energy a second", "17", "19 % more", -0.19f}};
    for (int i = 0; i < 5; ++i) pen.against(at(1640, 350 + 54 * static_cast<float>(i)), wide, kLines[i]);
    pen.write(at(1640, 760), l.type.huge, l.title, "636"), pen.write(at(2060, 720), l.type.figure, l.value, "12,480"), pen.write(at(2060, 790), l.type.label, l.label, "credits more at Wren");
    pen.press(at(1900, 880), at(2440, 972), "Buy and fit 6,960", "Enter"), pen.press(at(1640, 880), at(1870, 972), "Sell", nullptr, false, false);
    float x = pen.hint(at(120, 1362), {"W", "S"}, "choose");
    pen.hint({x, at(0, 1362).y}, {"Enter"}, "buy and fit");
    pen.meter(at(1640, 1040), at(360, 0).x, 0.64f, l.own), pen.meter(at(2060, 1040), at(360, 0).x, 0.22f, l.danger), pen.dial(at(1720, 1220), pen.unit(px(90)), 0.6f, l.lit);
    const vec2 m = at(2100, 1220), r = at(236, 66);
    pen.ring(m, r, 0.64f, l.own, 1);
    if (holo) pen.holo(holo->ship(ShipKind::Harrier, 0, glm::mat3(1)), m - at(0, 30), pen.unit(px(340)), l.lit);
    pen.ring(m, r, 0.64f, l.own, -1);
    x = at(820, 0).x, y = at(0, 300).y;
    for (const std::string_view name : emblems()) { pen.emblem({x, y}, pen.unit(px(56)), name, l.value); if ((x += pen.unit(px(92))) > at(1540, 0).x) x = at(820, 0).x, y += pen.unit(px(92)); }
}

HudFacts nothing(HudSample) { return {}; }

// He lies in the harbour and looks at the screen of the station.
HudFacts docked(HudSample how)
{
    HudFacts f;
    f.alive = true, f.under_way = true, f.since_begin = 60, f.purse = how == HudSample::Long ? "1,312,480 credits" : "12,480 credits", f.hold = "4 / 16 t", f.pointer = {5, 5};
    f.desk.on = true, f.desk.title = "Kestrel", f.desk.sub = "Port, berth 01";
    f.desk.cards = {{"Workshop", "weapons, parts, ships"}, {"Trade", "six kinds of goods"}, {"Jobs", "four that suit your ship"}, {"People", "what they say about you"}, {"Leave", "fuel, then out"}};
    return f;
}
HudFacts home(HudSample how) { HudFacts f = docked(how); f.desk.home = true, f.desk.card = 1; if (how == HudSample::Long) f.paid = "2,960 credits", f.paid_for = "10 t of parts to Wren, 2 passengers to Plover"; return f; }
HudFacts trade(HudSample how)
{
    HudFacts f = docked(how);
    f.desk.name = "Trade", f.desk.page = 0, f.desk.row = 3;
    if (how == HudSample::Empty) return f.desk.rows.clear(), f.desk.row = 0, f;
    using R = HudFacts::Desk::Row;
    f.desk.rows = {
        R{"Plates", "wanted, 1080 t of 1610 here", "117", 'w', false, "NEEDED HERE", "Kestrel buys it", "Rolled metal for hulls and walls, straight from the smelter. The port builds parts from it and mends ships with it.", {{"They pay", "117 a tonne"}, {"In store", "1080 of 1610 t"}, {"In your hold", "0 t"}, {"Made at", "Dipper"}, {"Needed at", "Heron"}, {"Free in hold", "12 of 16 t"}}, "Sell", ""},
        R{"Fuel", "wanted, 805 t of 910 here", "82", 'w', false, "NEEDED HERE", "Kestrel buys it", "What every drive burns.", {{"They pay", "82 a tonne"}, {"In store", "805 of 910 t"}, {"In your hold", "0 t"}}, "Sell", ""},
        R{"Food", "wanted, 758 t of 1190 here", "78", 'w', false, "NEEDED HERE", "Kestrel buys it", "From the farm rings.", {{"They pay", "78 a tonne"}, {"In store", "758 of 1190 t"}, {"In your hold", "0 t"}}, "Sell", ""},
        R{"Parts", "152 t for sale", "238", 'w', true, "MADE HERE", "Kestrel sells it", "Pumps, bearings, seals: whatever turns wears out in the end. Everybody needs them, and only Kestrel makes them.", {{"They ask", "238 a tonne"}, {"In store", "152 t"}, {"In your hold", "4 t"}, {"Made at", "Kestrel"}, {"Needed at", how == HudSample::Long ? "Wren, Plover, Rook, Siskin and Linnet" : "Wren"}, {"Free in hold", "12 of 16 t"}}, "Sell", "Buy"}};
    return f;
}
HudFacts jobs(HudSample how)
{
    HudFacts f = docked(how);
    f.desk.name = "Jobs", f.desk.page = 1;
    if (how == HudSample::Empty) return f;
    using R = HudFacts::Desk::Row;
    f.desk.rows = {
        R{"10 t of parts to Wren", "Delivery, 11 km, 16 min", "1,062", 'h', false, "DELIVERY", "Kestrel Control, for Kestrel Port", "Wren, the habitat, is using up its parts: 65 percent of its stores are left. Pumps, seals, bearings: whatever turns wears out in the end. Take 10 tonnes from our stores to them. The load goes into your hold at once and costs you nothing; it is unloaded as soon as you dock there.", {{"Pay", "1,062 credits"}, {"Time left", "16 min"}, {"Cargo", "10 t, 12 t free"}, {"Distance", "11 km"}, {"Danger", "low"}, {"Standing", "Kestrel Port +2"}}, "", "Accept"},
        R{"Kasper Tamm to Linnet", "Passenger, 19 km, 18 min", "537", 'p'}, R{"Ines Falk to Wren", "Passenger, 11 km, 18 min", "378", 'p'}, R{"Bounty for 5 raiders", "Bounty, 0 of 5, 36 min", "1,450", 'r', true}, R{"The raiders' nest at Shrike", "Bounty, dangerous, 2 h 6 min", "6,500", 'n'}, R{"The raiders' corvette", "Bounty, very dangerous, 1 h 36 min", "9,000", 'n'}};
    if (how == HudSample::Long) for (int i = 0; i < 5; ++i) f.desk.rows.push_back(f.desk.rows[static_cast<size_t>(i)]);
    return f;
}

// In the hall below the pad.
HudFacts hall(HudSample how)
{
    HudFacts f;
    f.alive = true, f.under_way = true, f.since_begin = 60, f.purse = how == HudSample::Long ? "1,312,480 credits" : "12,480 credits", f.hold = "4 / 16 t", f.pointer = {5, 5};
    f.shop.on = f.shop.ready = true, f.shop.where = "Kestrel";
    return f;
}
HudFacts rooms(HudSample how) { HudFacts f = hall(how); f.shop.seen.cards = {{"Weapons", "what is in the hatches, and how it fires"}, {"Ships", "what you own, and what there is"}, {"Training", "a fight for nothing"}}; return f; }
HudFacts weapons(HudSample how)
{
    HudFacts f = hall(how);
    f.shop.inside = true, f.shop.offer = 2;
    WorkshopSeen& s = f.shop.seen;
    s.places = {{.title = "Shoulder lasers", .sub = "Beam laser", .group = "WEAPONS", .bay = 0}, {.title = "Belly gun", .sub = "Autocannon", .bay = 1}, {.title = "Missiles", .sub = "Seekers", .bay = 2}, {.title = "Engines", .group = "UPGRADES", .level = 1, .of = 3, .bay = 3}, {.title = "Shield generator", .level = 0, .of = 3, .bay = 4}, {.title = "Missile racks", .level = 2, .of = 2, .bay = 5},
                {.title = "Fuel tank", .of = 2, .bay = 6}, {.title = "Hold", .of = 2, .bay = 7}, {.title = "Triggers", .group = "CONTROLS", .bay = 8}};
    s.offers = {{.title = "Beam laser", .value = "yours", .his = true}, {.title = "Pulse laser", .value = "2,560"}, {.title = "Lance", .value = "6,960"}, {.title = "Scatter gun", .value = "3,100"}};
    s.aims = true, s.title = "Lance", s.text = "Hold the trigger for a second, then one huge hit. A third of it goes through any shield. After three hits it has to cool down.", s.button = "Buy for 6,960";
    s.bars = {{"Damage a second", "58", 0.25f, 0.9f, "3.5 times", 1}, {"In one hit", "59", 0, 1}, {"On shields", "80 %", 1, 0.5f, "47 % less", -1}, {"On hulls", "90 %", 0.4f, 0.6f, "50 % more", 1}, {"Range", "2,000 m", 0.5f, 0.7f, "33 % more", 1}, {"Until it is hot", "5 s", 0.5f, 0.6f, "15 % more", 1}, {"Energy a second", "17", 0.5f, 0.6f, "19 % more", -1}};
    if (how == HudSample::Long) s.needs = "you cannot pay for it yet", s.button.clear();
    if (how == HudSample::Empty) s.offers.resize(1), s.bars.resize(1), f.shop.offer = 0;
    return f;
}
HudFacts ships(HudSample how)
{
    HudFacts f = hall(how);
    f.shop.inside = true, f.shop.card = 1, f.shop.offer = 1;
    WorkshopSeen& s = f.shop.seen;
    s.offers = {{.title = "Sparrow", .value = "yours", .his = true, .group = "FIGHTERS"}, {.title = "Harrier", .value = "22,000"}, {.title = "Gyrfalcon", .value = "30,000", .dear = true}, {.title = "Shrike", .value = "36,000", .dear = true}, {.title = "Buzzard", .value = "42,000", .dear = true}, {.title = "Petrel", .value = "48,000", .dear = true, .group = "CORVETTE"}};
    s.title = "Harrier", s.kind = "Point the nose first, then shoot everything at once.", s.text = "What the Watch flies. Two larger lasers on its shoulders, a heavy gun in its belly, and twice the shield and hull of a Sparrow. It turns slower.", s.ability = "Snap turn", s.does = "The nose comes round at once while you drift on. Your shield is off for 2 seconds.", s.button = "Buy for 22,000";
    s.bars = {{"Damage a second", "103", 0.2f, 0.6f, "3.0 times", 1}, {"Shield", "175", 0.3f, 0.6f, "2.2 times", 1}, {"Hull", "175", 0.3f, 0.6f, "2.2 times", 1}, {"Turns", "64 deg / s", 0.9f, 0.6f, "29 % less", -1}, {"Speed", "350 m/s", 0.9f, 0.8f, "12 % less", -1}, {"Hold", "16 t", 0.4f, 0.6f, "33 % more", 1}};
    return f;
}

// In a fight: in the Harrier, as in the picture docs/superpowers/research/ui-2027-01-01/drafts/base-seat.jpg.
HudFacts fight(HudSample how)
{
    HudFacts f;
    f.alive = true, f.under_way = true, f.since_begin = 60, f.armed = 1, f.fov_y = 60;
    f.speed = 212, f.throttle = 0.6f, f.shield = 0.64f, f.hull = 1, f.store = 0.71f, f.missiles = 4, f.flares = 6, f.charges = 2.3f, f.charges_most = 3, f.power[0] = 2, f.power[1] = 3, f.power[2] = 1;
    f.guns_first = "2 beam lasers", f.guns_second = "Autocannon", f.ability = "Snap turn", f.ability_ready = 1, f.missile_comes = true, f.fuel = 0.8f;
    f.others = {{.place = {16, 30, -630}, .metres = 640, .shield = 0.22f, .hull = 0.81f, .target = true, .name = "Vargo"}, {.place = {-200, 20, -355}, .metres = 410, .shield = 1, .hull = 1, .half_long = 16, .heavy = true}};
    f.has_lead = true, f.lead = {-60, 28, -630}, f.nose_at = {0, 0, -1000}, f.aim = {0, 0, -1000};
    f.goals = {{.name = "Kestrel", .what = "Port", .towards = glm::normalize(vec3(0.55f, 0.10f, -1)), .metres = 18000, .chosen = true}};
    f.radio = {.who = "Vargo", .words = how == HudSample::Long ? "You should have paid when we asked nicely, Kestrel. Last chance to run, and then nobody will find enough of you." : "Last chance to run.", .typed = 1, .fades = 1, .voice = 7, .loud = {0.2f, 0.5f, 0.9f, 0.4f, 0.7f, 0.3f}};
    return f;
}
HudFacts seat(HudSample how)
{
    HudFacts f = fight(how);
    f.first_person = f.seated = true, f.seat = &seat_of(ShipKind::Harrier), f.cockpit = glm::mat4(1);
    f.view = glm::translate(glm::mat4(1), -vec3(f.seat->eyes));
    return f;
}

struct Sample { const char* name; HudFacts (*facts)(HudSample); };
constexpr Sample kSamples[] = {{"kit", nothing}, {"seat", seat}, {"chase", fight}, {"home", home}, {"trade", trade}, {"jobs", jobs}, {"rooms", rooms}, {"weapons", weapons}, {"ships", ships}};

}   // namespace

std::vector<std::string> hud_sample_names()
{
    std::vector<std::string> out;
    for (const Sample& s : kSamples) out.emplace_back(s.name);
    return out;
}
HudFacts hud_sample(const std::string& screen, HudSample how)
{
    for (const Sample& s : kSamples) if (screen == s.name) return s.facts(how);
    return {};
}
void hud_sample_draw(const std::string& screen, HudSample how, ImDrawList& list, vec2 size, ImTextureID behind, HoloSource* holo)
{
    if (screen == "kit") {
        Pen pen{list, size, glm::mat4(1)};
        pen.out_of_focus = behind;
        return kit(pen, holo);
    }
    HudFacts f = hud_sample(screen, how);
    f.holo = holo, f.blurred = behind;
    hud_draw(f, list, size);
}
