#include "scenes/space/hud_samples.h"

#include "game/sim/hull.h"
#include "scenes/space/cockpit.h"
#include "scenes/space/pen.h"
#include "scenes/space/ship_outline.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cmath>
#include <filesystem>
#include <map>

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

// ---------------------------------------------------------------- in flight

// The shapes of the real ships, for their plans and for what they look like in a ring without holograms. None, if the files are not there.
const Hulls& hulls()
{
    static const Hulls known = [] {
        Hulls h;
        for (const std::filesystem::path folder : {VKPLAY_SOURCE_ASSETS "/game/hulls", "assets/game/hulls"}) if (std::filesystem::exists(folder / "parts.txt") && hulls_load(folder, h).empty()) return h;
        return Hulls{};
    }();
    return known;
}
HudFacts::Body body(ShipKind kind, std::initializer_list<float> parts = {})
{
    static std::map<ShipKind, ShipOutline> outlines;
    static const ShipOutline square = {.lines = {{-5, -8, 5, -8}, {5, -8, 5, 8}, {5, 8, -5, 8}, {-5, 8, -5, -8}}, .low = {-5, -8}, .high = {5, 8}};
    const auto k = static_cast<size_t>(kind);
    HudFacts::Body b;
    b.kind = kind, b.outline = &square;
    if (!hulls().of[k]) return b;
    b.outline = &outlines.try_emplace(kind, outline_of(*hulls().of[k], stands_upright(hulls().parts[k]))).first->second;
    for (size_t i = 0; i < hulls().parts[k].size(); ++i) b.parts.push_back({part_name(hulls().parts[k], i), b.outline->seen(hulls().parts[k][i].place), hulls().parts[k][i].radius, i < parts.size() ? parts.begin()[i] : 1.0f});
    return b;
}

// The eyes look along -z from `eyes`. What one sees at x, y of a picture with 2560 x 1440 pixels lies there, so many metres away.
struct Eyes {
    vec3 at;
    float fov;
    vec3 operator()(float x, float y, float away) const { const float t = std::tan(glm::radians(fov) / 2) / 720; return at + away * vec3((x - 1280) * t, (720 - y) * t, -1); }
    vec3 way(float x, float y) const { return glm::normalize((*this)(x, y, 1) - at); }
};
Eyes eyes_of(ShipKind kind, bool sits) { return sits ? Eyes{vec3(seat_of(kind).eyes), 64} : Eyes{capital(kind) ? vec3(0, 37, 158) : vec3(0, 13, 50), 60}; }

HudFacts flies(ShipKind kind, bool sits)
{
    HudFacts f;
    const Eyes eyes = eyes_of(kind, sits);
    f.alive = true, f.under_way = true, f.since_begin = 60.2f, f.fov_y = eyes.fov, f.view = glm::translate(glm::mat4(1), -eyes.at);
    f.first_person = f.seated = sits, f.seat = &seat_of(kind), f.own_ship = body(kind), f.own_ship.shield = 1;
    f.aim = f.nose_at = eyes(1280, 720, 700), f.shield = f.hull = f.store = 1, f.fuel = 0.8f, f.speed = 148, f.speed_most = 165, f.throttle = 0.9f, f.charges = f.charges_most = 3, f.missiles = 4, f.flares = 6;
    f.ability = "Snap turn", f.ability_ready = 1, f.purse = "12,480 credits", f.hold = "4 / 16 t", f.guns_first = "2 beam lasers", f.guns_second = "Autocannon", f.pointer = {0.04f, 0.03f};
    return f;
}
void radio_says(HudFacts& f, HudSample how)
{
    f.radio = {.who = "Vargo", .words = how == HudSample::Long ? "You should have paid when we asked nicely, Kestrel. Last chance to run, and then nobody will find enough of you." : "Last chance to run.", .typed = 1, .fades = 1, .voice = 7, .loud = {0.2f, 0.5f, 0.9f, 0.4f, 0.7f, 0.3f}};
}

// A fight, as in the picture docs/superpowers/research/ui-2027-01-01/drafts/base-seat.jpg for the seat of the Harrier; from behind the same with other places.
HudFacts fights(HudSample how, ShipKind kind, bool sits)
{
    HudFacts f = flies(kind, sits);
    const Eyes eyes = eyes_of(kind, sits);
    f.armed = 1, f.speed = 212, f.speed_most = 350, f.throttle = 0.6f, f.shield = f.own_ship.shield = 0.64f, f.store = 0.71f, f.charges = 2.3f, f.power[1] = 3, f.power[2] = 1, f.enemies = 2, f.hurt = 0;
    f.missile_comes = how != HudSample::Empty, f.missile_in = 3.6f, f.throws = true;
    const vec2 target = sits ? vec2(1345, 500) : vec2(738, 720), other = sits ? vec2(445, 570) : vec2(2300, 420);
    f.others = {{.place = eyes(target.x, target.y, 58), .low = {-9, -4, -1}, .high = {9, 4.5f, 1}, .ship = "Skua", .metres = 640, .shield = 0.22f, .hull = 0.81f, .target = true},
                {.place = eyes(other.x, other.y, sits ? 40.0f : 120.0f), .low = {-12.5f, -4, -1}, .high = {12.5f, 4, 1}, .ship = "Marabou", .metres = 410, .shield = 1, .hull = 1, .half_long = 16, .heavy = true}};
    f.theirs = body(ShipKind::Light), f.theirs.title = "Skua", f.theirs.note = "raider", f.theirs.pilot = "Vargo", f.theirs.shield = 0.22f, f.theirs.hull = 0.81f;
    f.has_lead = true, f.lead = sits ? eyes(1078, 512, 58) : eyes(960, 740, 58);
    f.goals = {{.name = "Kestrel", .what = "station at Aster", .towards = sits ? eyes.way(2075, 575) : eyes.way(1833, 300), .metres = 18000, .chosen = true}};
    f.passers = {eyes(300, 700, 3000), eyes(2300, 650, 5000)};
    if (how != HudSample::Empty) radio_says(f, how);
    if (how == HudSample::Long) {
        f.guns_first = "2 pulse lasers + Lance", f.guns_second = "2 scatter guns + Rail gun", f.theirs.title = "Caracara", f.theirs.note = "raider corvette", f.theirs.pilot = "Hollingsworth", f.theirs.chosen = 0, f.set = 2, f.ability = "Armoured bow", f.ability_ready = 0.3f, f.ability_in = 14;
        f.arms.missile = Arms::Torpedo, f.others[0].metres = 2340, f.goals[0].name = "Shrike", f.goals[0].what = "raiders' nest", f.goals[0].metres = 2.35e11;
        for (int i = 0; i < 6; ++i) f.others.push_back({.place = eyes(1400 + 150 * static_cast<float>(i), 250 + 60 * static_cast<float>(i), 600 + 200 * static_cast<float>(i)), .ship = i % 2 ? "Bulwark" : "Gnat", .metres = 600 + 200 * static_cast<float>(i), .shield = 1, .hull = 1});
        f.others.push_back({.place = eyes(1000, 900, 400), .metres = 400, .ours = true}), f.others.push_back({.place = eyes(-4000, 300, 400), .ship = "Gnat", .metres = 900, .shield = 1, .hull = 1}), f.enemies = 9;
    }
    return f;
}
HudFacts seat(HudSample how) { return fights(how, ShipKind::Harrier, true); }
HudFacts chase(HudSample how) { return fights(how, ShipKind::Harrier, false); }

// Everything is broken: shield and hull nearly gone, a laser too hot, parts that are out, and no air.
HudFacts broken(HudSample how, bool sits)
{
    HudFacts f = fights(how, ShipKind::Harrier, sits);
    f.shield = f.own_ship.shield = 0.08f, f.hull = 0.22f, f.heat = 0.93f, f.overheated = true, f.store = 0.12f, f.air = 45, f.hurt = 0.7f, f.power[0] = 1, f.power[2] = 3, f.power_new = 1, f.power_to = 3, f.fuel = 0.12f, f.flares = 0, f.missiles = 0, f.charges = 1.4f, f.ability_ready = 0.2f, f.ability_in = 9, f.fixed = true, f.snaps = true, f.lock = 1;
    f.own = body(ShipKind::Harrier, {0, 0.4f, 1, 0.9f, 0.2f}), f.own.hull = 0.22f, f.own.mending = 0, f.own.mended_in = 12, f.own_ship.parts = f.own.parts, f.says = "left engine out", f.says_share = 1;
    f.theirs.chosen = 1, f.part_seen = true, f.part_at = f.others[0].place + vec3(4, 0, 0);
    return f;
}
HudFacts seat_hurt(HudSample how) { return broken(how, true); }
HudFacts chase_hurt(HudSample how) { return broken(how, false); }

// Under way around Kestrel: stations, a lane, the highway, jobs, and somebody new who reads what to do next.
HudFacts around(HudSample how, bool sits)
{
    HudFacts f = flies(ShipKind::Harrier, sits);
    const Eyes eyes = eyes_of(ShipKind::Harrier, sits);
    f.hints = true;
    if (how == HudSample::Empty) return f.ability.clear(), f.purse.clear(), f;
    f.goals = {{.name = "Pellworm", .what = "mine at Pell", .towards = eyes.way(1500, 330), .metres = 5.8e10, .seconds = 53, .chosen = true, .danger = 1, .danger_word = "medium"}, {.name = "Morrow", .what = "shipyard at Aster", .towards = eyes.way(560, 560), .metres = 5.5e7, .seconds = 31},
               {.name = "signal", .what = "nobody knows", .towards = eyes.way(2150, 250), .metres = 3.1e9, .signal = true}};
    f.gates = {{.name = "lane to Pellworm", .towards = eyes.way(1720, 620), .metres = 2400, .to_goal = true}, {.name = "lane to Morrow", .towards = eyes.way(330, 300), .metres = 3900}};
    f.neighbours = {{.name = "Wren", .place = eyes(900, 420, 11000), .metres = 11000, .wanted = true}, {.name = "Plover", .place = eyes(1060, 480, 15000), .metres = 15000}, {.name = "Aster Watch", .place = eyes(2050, 760, 2100), .metres = 2100, .patrol = true}, {.name = "Linnet", .place = eyes(980, 455, 19000), .metres = 19000}};
    f.station = {.on = true, .chosen = false, .name = "Kestrel", .note = "Port", .feels = 3, .place = eyes(1250, 1000, 2500), .metres = 2500};
    f.highway = true, f.highway_at = eyes(1950, 480, 3200), f.highway_metres = 3200;
    f.passers = {eyes(300, 700, 3000), eyes(2300, 650, 5000), eyes(1300, 200, 900)};
    f.jobs = {{"10 t of parts to Wren", "11 km, 16 min left, 1,062 credits"}, {"Bounty for 5 raiders", "DONE   dock anywhere: 1,450 credits"}};
    f.tidings = {{"Delivered to Wren: 1,062 credits", true}}, f.news = {{"Aster Watch", 3}, {"Kestrel Port", -2}};
    if (how == HudSample::Long) {
        for (const char* job : {"The raiders' corvette", "Ines Falk to Plover", "The raiders' nest at Shrike"}) f.jobs.push_back({job, "0 of 1 shot down, 1 h 36 min left, 9,000 credits"});
        f.station.chosen = true, f.station.feels = 0, f.station.place = eyes(1700, 700, 900), f.station.metres = 900, f.goals[0].towards = eyes.way(-900, 800), f.goals[2].looked_at = true, f.says = "no burst this close to a station", f.says_share = 1, f.tidings.push_back({"The load for Linnet came too late", false});
        radio_says(f, how);
    }
    return f;
}
HudFacts seat_around(HudSample how) { return around(how, true); }
HudFacts chase_around(HudSample how) { return around(how, false); }

// Far away, with the whole drive.
HudFacts travels(HudSample how, bool sits)
{
    HudFacts f = flies(ShipKind::Harrier, sits);
    const Eyes eyes = eyes_of(ShipKind::Harrier, sits);
    f.fast = true, f.speed = 4.2e8f, f.throttle = 1, f.fuel = how == HudSample::Long ? 0.15f : 0.62f;
    f.goals = {{.name = "Shrike", .what = "raiders' nest", .towards = eyes.way(1420, 660), .metres = 2.35e11, .seconds = 94, .chosen = true, .danger = 2, .danger_word = "high"}, {.name = "signal", .what = "distress call", .towards = eyes.way(1180, 560), .metres = 4.0e9, .signal = true, .looked_at = true}, {.name = "Kestrel", .what = "station at Aster", .towards = eyes.way(500, 300), .metres = 9.1e10}};
    if (how == HudSample::Long) f.charged = 6;
    if (how == HudSample::Empty) f.fast = false, f.speed = 120, f.loads = 0.6f, f.goals.resize(1);
    return f;
}
HudFacts seat_travel(HudSample how) { return travels(how, true); }
HudFacts chase_travel(HudSample how) { return travels(how, false); }

HudFacts hunted(HudSample how, bool sits)
{
    HudFacts f = travels(HudSample::Plain, sits);
    f.caught = HudFacts::Caught::Hunted, f.raiders = 3, f.rank = "VETERANS", f.behind = 2.4e6f;
    if (how == HudSample::Long) radio_says(f, how);
    return f;
}
HudFacts pulled(HudSample how, bool sits)
{
    HudFacts f = hunted(how, sits);
    const Eyes eyes = eyes_of(ShipKind::Harrier, sits);
    f.caught = HudFacts::Caught::Pulls, f.balance = how == HudSample::Long ? 0.2f : 0.58f, f.held = 0.4f, f.way_out = eyes.way(1700, 480), f.nose = eyes.way(1280, 720);
    return f;
}
HudFacts seat_hunted(HudSample how) { return hunted(how, true); }
HudFacts chase_hunted(HudSample how) { return hunted(how, false); }
HudFacts seat_pulled(HudSample how) { return pulled(how, true); }
HudFacts chase_pulled(HudSample how) { return pulled(how, false); }

HudFacts docks(HudSample how, bool sits)
{
    HudFacts f = flies(ShipKind::Harrier, sits);
    f.dock = {.on = true, .held = how == HudSample::Empty, .what = "automatic approach to Kestrel", .left = 320, .limit = 40, .beside = how == HudSample::Long ? vec2(60, -35) : vec2(6, 4)}, f.speed = how == HudSample::Long ? 92.0f : 38.0f;
    f.choices = {"Let the station fly", "I have changed my mind"}, f.talk = {.who = "Kestrel Control", .note = "port, 320 m", .feels = 2};
    return f;
}
HudFacts seat_dock(HudSample how) { return docks(how, true); }
HudFacts chase_dock(HudSample how) { return docks(how, false); }

// The first night: whom he guards, what he has to break, and a beam that comes close.
HudFacts nights(HudSample how, bool sits)
{
    HudFacts f = fights(HudSample::Empty, ShipKind::Harrier, sits);
    const Eyes eyes = eyes_of(ShipKind::Harrier, sits);
    f.goals.clear(), f.purse.clear(), f.night = "break the two shield generators", f.ward = {.on = true, .shield = how == HudSample::Long ? 0.0f : 0.55f, .hull = 0.3f}, f.in_line = how == HudSample::Long ? 2 : 1, f.may_skip = true, f.skips = 0.4f;
    f.breaks = {{.name = "shield generator", .place = eyes(1900, 380, 1800), .metres = 1800, .hull = 0.6f, .shield = 0}, {.name = "shield generator", .place = how == HudSample::Long ? eyes(-700, 300, 2100) : eyes(1960, 400, 2100), .metres = 2100, .hull = 1, .shield = 0.4f}};
    f.others.push_back({.place = eyes(1000, 880, 400), .metres = 400, .ours = true});
    return f;
}
HudFacts seat_night(HudSample how) { return nights(how, true); }
HudFacts chase_night(HudSample how) { return nights(how, false); }

HudFacts rides(HudSample how, bool sits)
{
    HudFacts f = around(HudSample::Plain, sits);
    f.carried = true, f.station.on = false, f.highway = false, f.hints = false, f.gates.clear(), f.news.clear(), f.tidings.clear(), f.speed = 1450;
    for (HudFacts::Neighbour& n : f.neighbours) n.seconds = static_cast<float>(n.metres / 900);
    if (how == HudSample::Long) f.carried = false, f.gates = {{.name = "lane to Pellworm", .towards = f.goals[0].towards, .metres = 1900, .to_goal = true, .back_in = true, .dark = true}};
    return f;
}
HudFacts seat_highway(HudSample how) { return rides(how, true); }
HudFacts chase_highway(HudSample how) { return rides(how, false); }

HudFacts seat_keys(HudSample how) { HudFacts f = around(how == HudSample::Long ? HudSample::Plain : how, true); f.keys = true; return f; }
HudFacts chase_keys(HudSample how) { HudFacts f = around(how == HudSample::Long ? HudSample::Plain : how, false); f.keys = true; return f; }
HudFacts asks(HudSample how, bool sits)
{
    HudFacts f = around(HudSample::Plain, sits);
    const Eyes eyes = eyes_of(ShipKind::Harrier, sits);
    f.station.on = false, f.hints = false, f.jobs.clear();
    f.others = {{.place = eyes(1620, 560, 320), .low = {-20, -9, -6}, .high = {20, 9, 6}, .metres = 320, .shield = 1, .hull = 1, .target = true, .armed = how == HudSample::Long, .hold = how == HudSample::Long ? "12 t of something without papers" : "", .feels = 1, .caught = true, .name = "Brightwater hauler", .note = "Kestrel Port, parts to Wren"}};
    if (how == HudSample::Empty) return f.may_hail = f.may_scan = true, f;
    if (how == HudSample::Long) return f.scan = 0.6f, f;
    f.choices = {"Where are you going?", "Stop, this is a scan", "Good flight"}, f.talk = {.who = "Brightwater", .note = "Kestrel Port, hauler, 320 m", .feels = 1};
    return f;
}
HudFacts seat_talk(HudSample how) { return asks(how, true); }
HudFacts chase_talk(HudSample how) { return asks(how, false); }

// In a raiders' nest: what to break there, and where the turrets are.
HudFacts nest_(HudSample how, bool sits)
{
    HudFacts f = fights(HudSample::Empty, ShipKind::Harrier, sits);
    const Eyes eyes = eyes_of(ShipKind::Harrier, sits);
    f.tasks = {{"dish", how == HudSample::Long ? "help is on its way" : "they call for help in 40 s", eyes(1900, 300, 900), 900}, {"generator", "", eyes(how == HudSample::Long ? 5000.0f : 1500.0f, 800, 1400), 1400}};
    f.others.push_back({.place = eyes(2100, 620, 500), .metres = 500, .shield = 1, .hull = 1, .stands = "turret"}), f.dazzled = 2, f.drive_out = 11;
    return f;
}
HudFacts seat_nest(HudSample how) { return nest_(how, true); }
HudFacts chase_nest(HudSample how) { return nest_(how, false); }

HudFacts chase_corvette(HudSample how)
{
    HudFacts f = fights(how, ShipKind::Petrel, false);
    f.turrets = 5, f.turrets_all = 6, f.long_gun = how == HudSample::Long ? 1.0f : 0.45f, f.ability.clear(), f.arms.missile = Arms::Swarm, f.missiles = 8, f.flares = 12, f.charges_most = 0;
    return f;
}
HudFacts seat_sparrow(HudSample how) { HudFacts f = fights(how, ShipKind::Sparrow, true); f.ability = "Go dark", f.guns_first = how == HudSample::Long ? "Pulse laser + Scatter gun" : "Beam laser"; return f; }
HudFacts seat_buzzard(HudSample how) { HudFacts f = fights(how, ShipKind::Buzzard, true); f.ability = "Splinters", f.arms.missile = Arms::Swarm; return f; }
HudFacts seat_shrike(HudSample how) { return fights(how, ShipKind::Shrike, true); }
HudFacts seat_gyrfalcon(HudSample how) { HudFacts f = fights(how, ShipKind::Gyrfalcon, true); f.ability = "Dive"; return f; }
// He turns his head to the screens at his sides; long: to the right.
HudFacts seat_aside(HudSample how)
{
    HudFacts f = around(how, true);
    const float turned = how == HudSample::Long ? -62.0f : 62.0f;
    if (how != HudSample::Long) f.own = body(ShipKind::Harrier, {0, 0.4f, 1, 0.9f}), f.own_ship.parts = f.own.parts;
    f.view = glm::transpose(glm::mat4_cast(glm::angleAxis(glm::radians(turned), vec3(0, 1, 0)) * glm::angleAxis(glm::radians(-16.0f), vec3(1, 0, 0)))) * glm::translate(glm::mat4(1), -vec3(f.seat->eyes)), f.looks_around = true;
    return f;
}
HudFacts chase_arena(HudSample how)
{
    HudFacts f = fights(how == HudSample::Plain ? HudSample::Empty : how, ShipKind::Harrier, false);
    f.under_way = false, f.goals.clear(), f.purse.clear(), f.wave = 1, f.waves = 3, f.outside = how == HudSample::Empty ? 0.0f : 8.0f;
    if (how == HudSample::Empty) f.end = HudFacts::End::Won, f.others.clear(), f.theirs = {}, f.enemies = 0, f.has_lead = false;
    return f;
}
HudFacts epilogue(HudSample)
{
    HudFacts f;
    f.alive = true, f.black = 1, f.since_begin = 60, f.epilogue = {{"The Meridian burned for two days.", 1}, {"Of her crew 212 were picked up. Four of them because you stayed.", 1}, {"The Watch has closed your file. The bill for picking you up is 1,500 credits.", 0.6f}};
    return f;
}

struct Sample { const char* name; HudFacts (*facts)(HudSample); };
constexpr Sample kSamples[] = {{"kit", nothing}, {"home", home}, {"trade", trade}, {"jobs", jobs}, {"rooms", rooms}, {"weapons", weapons}, {"ships", ships},
                               {"seat", seat}, {"chase", chase}, {"seat_hurt", seat_hurt}, {"chase_hurt", chase_hurt}, {"seat_around", seat_around}, {"chase_around", chase_around}, {"seat_travel", seat_travel}, {"chase_travel", chase_travel}, {"seat_hunted", seat_hunted}, {"chase_hunted", chase_hunted},
                               {"seat_pulled", seat_pulled}, {"chase_pulled", chase_pulled}, {"seat_dock", seat_dock}, {"chase_dock", chase_dock}, {"seat_night", seat_night}, {"chase_night", chase_night}, {"seat_highway", seat_highway}, {"chase_highway", chase_highway}, {"seat_keys", seat_keys}, {"chase_keys", chase_keys},
                               {"seat_talk", seat_talk}, {"chase_talk", chase_talk}, {"seat_nest", seat_nest}, {"chase_nest", chase_nest}, {"chase_corvette", chase_corvette}, {"seat_sparrow", seat_sparrow}, {"seat_buzzard", seat_buzzard}, {"seat_shrike", seat_shrike}, {"seat_gyrfalcon", seat_gyrfalcon}, {"seat_aside", seat_aside},
                               {"chase_arena", chase_arena}, {"epilogue", epilogue}};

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
