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
    pen.limit(at(120, 860), at(550, 1040), {"Energy", 31, 34, 40, "34", "31", "of 40", "6 left"}), pen.limit(at(620, 860), at(1050, 1040), {"Weight", 46, 41, 60, "41", "46", "of 60 t", "19 t left"}), pen.limit(at(1120, 860), at(1550, 1040), {"Heat", 0.7f, 1.2f, 1, "1.5 s", "2.6 s", "until hot", "that is very soon"});
    const float right = at(1640, 0).x, wide = at(800, 0).x;
    pen.group(at(1640, 280), right + wide, "Against your beam laser");
    const Pen::Against kLines[] = {{"Damage a second", "58", "3.5 times", 1}, {"On shields", "80 %", "47 % less", -0.5f}, {"On hulls", "90 %", "50 % more", 0.5f}, {"Range", "2,000 m", "33 % more", 0.33f}, {"Drain a second", "17", "19 % more", -0.19f}};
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
    f.aim = f.nose_at = eyes(1280, 720, 700), f.shield = f.hull = f.store = 1, f.fuel = 0.8f, f.speed = 148, f.speed_most = 165, f.throttle = 0.9f, f.charges = f.charges_most = 3, f.racks = has_racks(kind), f.missiles = f.racks ? 4 : 0, f.flares = f.racks ? 6 : 3;
    f.ability = "Snap turn", f.ability_ready = 1, f.purse = "12,480 credits", f.hold = "4 / 16 t", f.guns_first = "2 beam lasers", f.guns_second = "Autocannon", f.pointer = {0.04f, 0.03f};
    return f;
}
void radio_says(HudFacts& f, HudSample how)
{
    f.radio = {.who = "Vargo", .words = how == HudSample::Long ? "You should have paid when we asked nicely, Kestrel. Last chance to run, and then nobody will find enough of you." : "Last chance to run.", .typed = 1, .fades = 1, .loud = {0.2f, 0.5f, 0.9f, 0.4f, 0.7f, 0.3f}};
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
// The ship throws him to the right of his seat, and what hangs beside it seems to go to the left.
HudFacts seat_flung(HudSample how) { HudFacts f = seat(how); f.view = glm::translate(glm::mat4(1), -(eyes_of(ShipKind::Harrier, true).at + vec3(0.09f, 0.03f, 0))); return f; }
// The target flies just below the sight, where it is also told that the shield is nearly gone.
HudFacts below(HudSample how, bool sits)
{
    HudFacts f = fights(how, ShipKind::Harrier, sits);
    f.shield = f.own_ship.shield = 0.15f, f.missile_comes = false, f.others[0].place = eyes_of(ShipKind::Harrier, sits)(1270, 900, 180), f.lead = eyes_of(ShipKind::Harrier, sits)(1320, 930, 180);
    return f;
}
HudFacts seat_below(HudSample how) { return below(how, true); }
HudFacts chase_below(HudSample how) { return below(how, false); }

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
HudFacts seat_gnat(HudSample how) { HudFacts f = fights(how, ShipKind::GnatOwn, true); f.ability = "Kick", f.hold = "0 / 2 t", f.guns_first = how == HudSample::Long ? "Pulse laser + Scatter gun" : "Beam laser"; f.coughs = how != HudSample::Plain, f.ability_ready = f.coughs ? 0.3f : 1.0f, f.ability_in = 5; return f; }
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

// Somebody talks, and what one can answer.
HudFacts radio(HudSample how) { HudFacts f = chase(how == HudSample::Empty ? HudSample::Plain : how); f.missile_comes = false, f.since_begin = 61.2f; if (how == HudSample::Empty) f.radio.typed = 0.3f, f.radio.words = "You should have paid when we asked nicely."; return f; }
HudFacts civil(HudSample how)
{
    HudFacts f = radio(how);
    f.radio.civil = true, f.radio.who = "Kestrel Control", f.radio.words = how == HudSample::Long ? "Berth 14, and mind the freighter in the lane beside you. Come in through the mouth at no more than 60 metres a second, and keep to the lights until you are above your pad." : "Berth 14. Come in slowly.";
    f.radio.cut = how == HudSample::Empty, f.radio.typed = 1;
    return f;
}
HudFacts talks(HudSample how)
{
    HudFacts f = civil(how);
    f.talk = {.who = how == HudSample::Long ? "Siskin Control" : "Harrow 3", .note = how == HudSample::Long ? "Pell Diggers, fuel depot, 13 km" : "Halden Guild, hauler, 840 m", .feels = how == HudSample::Long ? 1 : 3}, f.radio.who = f.talk.who;
    f.choices = {"Ask for a berth", "Where are you going?"};
    if (how == HudSample::Long) f.choices = {"Ask for a berth", "What do you need most?", "Has anybody seen raiders around here tonight?", "Nothing. Good flight."};
    if (how == HudSample::Empty) f.radio.fades = 0, f.talk.feels = -1;
    return f;
}
HudFacts berth(HudSample how) { HudFacts f = talks(how); f.dock.on = true, f.radio.fades = 0, f.choices = {"Fly in by yourself", "Give the berth back"}; return f; }

constexpr HudSampleOf kSamples[] = {{"kit", nothing}, {"radio", radio}, {"civil", civil}, {"talk", talks}, {"berth", berth},
                               {"seat", seat}, {"chase", chase}, {"seat_hurt", seat_hurt}, {"chase_hurt", chase_hurt}, {"seat_around", seat_around}, {"chase_around", chase_around}, {"seat_travel", seat_travel}, {"chase_travel", chase_travel}, {"seat_hunted", seat_hunted}, {"chase_hunted", chase_hunted},
                               {"seat_pulled", seat_pulled}, {"chase_pulled", chase_pulled}, {"seat_dock", seat_dock}, {"chase_dock", chase_dock}, {"seat_night", seat_night}, {"chase_night", chase_night}, {"seat_highway", seat_highway}, {"chase_highway", chase_highway}, {"seat_keys", seat_keys}, {"chase_keys", chase_keys},
                               {"seat_flung", seat_flung}, {"seat_below", seat_below}, {"chase_below", chase_below}, {"seat_talk", seat_talk}, {"chase_talk", chase_talk}, {"seat_nest", seat_nest}, {"chase_nest", chase_nest}, {"chase_corvette", chase_corvette}, {"seat_gnat", seat_gnat}, {"seat_sparrow", seat_sparrow}, {"seat_buzzard", seat_buzzard}, {"seat_shrike", seat_shrike}, {"seat_gyrfalcon", seat_gyrfalcon}, {"seat_aside", seat_aside},
                               {"chase_arena", chase_arena}, {"epilogue", epilogue}};
std::vector<HudSampleOf> all()
{
    std::vector<HudSampleOf> out(std::begin(kSamples), std::end(kSamples));
    out.insert(out.end(), hud_samples_hall().begin(), hud_samples_hall().end());
    return out;
}

}   // namespace

std::vector<std::string> hud_sample_names()
{
    std::vector<std::string> out;
    for (const HudSampleOf& s : all()) out.emplace_back(s.name);
    for (const std::string& name : station_sample_names()) out.push_back(name);
    return out;
}
HudFacts hud_sample(const std::string& screen, HudSample how)
{
    for (const HudSampleOf& s : all()) if (screen == s.name) return s.facts(how);
    return station_sample(screen, how);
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
