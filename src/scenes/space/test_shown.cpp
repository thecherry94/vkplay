// What of a fight stands on the stage, without a card: a stand-in for the renderer writes down what comes, moves and goes, and the real FightShown plays before it.
#include "base/sound.h"
#include "game/fight.h"
#include "game/life/purse.h"
#include "scenes/space/fight_shown.h"
#include "scenes/space/mounts.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {

int g_failures = 0;
void expect(bool ok, const std::string& what)
{
    if (ok) return;
    if (++g_failures < 40) std::printf("FAIL %s\n", what.c_str());
}

// As many places in each run as the game asks for, and a list of who stands there. What the renderer would only write into its log is a failure here.
class StandIn final : public Stage {
public:
    StandIn()
    {
        for (const ThingsScript::Run& r : runs_) for (const std::string& name : r.meshes) names_.insert(name);
    }
    uint32_t mesh(std::string_view name) const override
    {
        const auto it = names_.find(std::string(name));
        return it == names_.end() ? UINT32_MAX : static_cast<uint32_t>(std::distance(names_.begin(), it));
    }
    Handle spawn(uint32_t run, uint32_t mesh, const glm::mat4&, bool) override
    {
        const std::string name = mesh < names_.size() ? *std::next(names_.begin(), mesh) : "a mesh that there is not";
        const std::vector<std::string>& may = runs_.at(run).meshes;
        expect(std::ranges::find(may, name) != may.end(), name + " has no place in run " + std::to_string(run));
        expect(static_cast<uint32_t>(std::ranges::count(there_, run, [](const auto& t) { return t.second.first; })) < runs_[run].count, "run " + std::to_string(run) + " is full, and " + name + " stays out");
        there_[++last_] = {run, name};
        return {last_, 1};
    }
    bool move(uint32_t run, Handle thing, const glm::mat4&) override { return is_there(run, thing); }
    bool remove(uint32_t run, Handle thing, bool) override { return is_there(run, thing) && there_.erase(thing.number); }
    Handle arrives(const std::filesystem::path&, std::string_view, uint32_t) override { return {}; }
    Arriving how_far(Handle) const override { return Arriving::Never; }
    Handle spawn(uint32_t, Handle, const glm::mat4&, bool) override { return {}; }
    bool leaves(Handle) override { return true; }
    bool finish_arriving() override { return true; }
    FreeLamps& lamps() override { return lamps_; }
    Effects& effects() override { return effects_; }
    void bodies(const SpaceBodies&) override {}
    void air(const glm::vec3&, float, const glm::vec3&, float, float, float) override {}
    bool shift(glm::vec3) override { return true; }
    bool create(Gpu&, const SceneInit&) override { return true; }
    bool draw(const SceneFrame&) override { return true; }
    void destroy(Gpu&) override {}

    // All but the rocks, which wait for some frames and are the same for everybody.
    std::multiset<std::string> stands() const
    {
        std::multiset<std::string> all;
        for (const auto& [number, thing] : there_) if (thing.first != kRocksRun) all.insert(thing.second);
        return all;
    }

private:
    bool is_there(uint32_t run, Handle thing)
    {
        const auto it = there_.find(thing.number);
        const bool ok = it != there_.end() && it->second.first == run;
        expect(ok, "somebody moves or takes away what is not there");
        return ok;
    }
    const std::vector<ThingsScript::Run> runs_ = fight_runs();
    std::set<std::string> names_;
    std::map<uint32_t, std::pair<uint32_t, std::string>> there_;        // the run, and what it is
    uint32_t last_ = 0;
    FreeLamps lamps_;
    Effects effects_;
};

Tuning g_tuning;
constexpr ShipKind kKinds[] = {ShipKind::Sparrow, ShipKind::Harrier, ShipKind::Shrike, ShipKind::Gyrfalcon, ShipKind::Buzzard, ShipKind::Lancer, ShipKind::Gnat, ShipKind::GnatOwn, ShipKind::Fighter, ShipKind::Petrel};
std::string name_of(ShipKind kind) { return ship_mesh(kind, kOurs); }

// One pilot alone, and whoever watches him from 60 metres away.
struct Show {
    Fight fight = fight_in_peace(3, g_tuning, false, {}, {1, 0, 0, 0});
    StandIn stage;
    Sounds sounds;
    FightShown shown;

    explicit Show(ShipKind kind) { fight_boards(fight, kind), me().armed = 1, shown.begin(stage, sounds, fight, {}); }
    Ship& me() { return *world_find(fight.world, fight.player); }
    FightView view() const
    {
        return {.before = fight.world, .now = fight.world, .station = nullptr, .part = 1, .origin = {}, .player = fight.player, .first_person = false, .photo = false, .dt = 1.0f / 60, .shot_lasts = 1, .eye = {30, 20, 50}, .hulls = fight.tuning.hulls};
    }
    void frame(const std::vector<Event>& events = {})
    {
        stage.effects().now.clear();
        shown.happened(stage, sounds, events, view()), shown.show(stage, sounds, view());
    }
    int shows(Look look, const glm::vec3& place, float within) const
    {
        return static_cast<int>(std::ranges::count_if(const_cast<StandIn&>(stage).effects().now, [&](const EffectNow& e) { return e.look == look && glm::distance(e.place, place) < within; }));
    }
};

// In the hall, and wherever he boards another ship, it keeps its number. Until 2027-01-01 the fire, the glass and the pilot of the one before stayed on it.
void another_ship()
{
    for (const ShipKind from : kKinds)
        for (const ShipKind to : kKinds) {
            Show a(from), b(to);
            a.frame(), b.frame();
            fight_boards(a.fight, to), a.me().armed = 1;
            a.frame();
            const auto has = a.stage.stands(), wants = b.stage.stands();
            expect(!wants.empty() && has == wants, name_of(from) + " to " + name_of(to) + ": something else stands there than if he had come in it");
            if (has != wants) {
                for (const std::string& s : has) if (has.count(s) != wants.count(s)) std::printf("     %s: %zu, and there should be %zu\n", s.c_str(), has.count(s), wants.count(s));
            }
        }
}

// Each round begins with an empty stage. One that leaves a thing behind has used up its places some rounds later.
void rounds()
{
    for (const ShipKind kind : kKinds) {
        Show s(kind);
        s.frame();
        const auto once = s.stage.stands();
        for (int i = 0; i < 2; ++i) {
            s.shown.begin(s.stage, s.sounds, s.fight, {});
            for (const std::string& left : s.stage.stands()) expect(false, name_of(kind) + ": " + left + " is left over from the round before");
            s.frame();
            expect(s.stage.stands() == once, name_of(kind) + ": another round looks like the first");
        }
    }
}

// The same after a whole fight, with everything that comes and goes in one: raiders of all kinds, missiles, wrecks, pieces.
void after_a_fight()
{
    for (const std::vector<ShipKind>& kinds : {std::vector{ShipKind::Lancer, ShipKind::Light}, {ShipKind::Gnat, ShipKind::Bulwark, ShipKind::Heavy}, {ShipKind::Shrike, ShipKind::Gyrfalcon, ShipKind::Buzzard, ShipKind::Harrier}}) {
        Show s(ShipKind::Sparrow);
        s.fight = fight_begin(5, g_tuning, true, {}, 0.9f, ShipKind::Harrier);
        s.fight.kinds = kinds, s.fight.more = 2;
        s.shown.begin(s.stage, s.sounds, s.fight, {});
        std::set<std::string> seen;
        for (int i = 0; i < 60 * 90; ++i) {
            const World before = s.fight.world;
            std::vector<Event> events;
            fight_step(s.fight, {}, events), fight_step(s.fight, {}, events);
            FightView v = s.view();
            const FightView now = {.before = before, .now = v.now, .station = nullptr, .part = 1, .origin = {}, .player = v.player, .first_person = false, .photo = false, .dt = v.dt, .shot_lasts = g_tuning.gun.left, .eye = glm::dvec3(0, 200, 6000), .hulls = v.hulls};
            s.stage.effects().now.clear();
            s.shown.happened(s.stage, s.sounds, events, now), s.shown.show(s.stage, s.sounds, now);
            if (i % 20 == 0) for (const std::string& name : s.stage.stands()) seen.insert(name);
        }
        const bool pieces = std::ranges::any_of(seen, [](const std::string& n) { return n.starts_with("wreck_"); });
        std::printf("a fight with %zu kinds: %zu different things were seen\n", kinds.size(), seen.size());
        expect(pieces && seen.size() > 20, "something happens in it");
        s.shown.begin(s.stage, s.sounds, s.fight, {});
        for (const std::string& left : s.stage.stands()) expect(false, left + " is left over from a whole fight");
    }
}

// An engine that is out burns nowhere, and the others go on. A nozzle belongs to the engine that it sits behind; one in the middle between two to both of them, and it goes out with the last.
void nozzles()
{
    for (const ShipKind kind : {ShipKind::Sparrow, ShipKind::Harrier, ShipKind::Shrike, ShipKind::Gyrfalcon, ShipKind::Buzzard, ShipKind::Lancer, ShipKind::Petrel, ShipKind::Goshawk, ShipKind::Caracara, ShipKind::Light, ShipKind::Heavy, ShipKind::Bulwark, ShipKind::Gnat, ShipKind::GnatOwn}) {
        const ShipParts& parts = g_tuning.hulls.parts[static_cast<size_t>(kind)];
        const Engines engines = engines_of(kind);
        std::vector<size_t> all;
        for (size_t i = 0; i < parts.size(); ++i) if (parts[i].kind == PartKind::Engine) all.push_back(i);
        for (uint32_t out = 0; out < 1u << all.size(); ++out) {
            Show s(kind);
            for (size_t k = 0; k < all.size(); ++k) if (out >> k & 1) s.me().parts[all[k]] = 0;
            int burns[3] = {};
            constexpr int kFrames = 60;                                 // a hurt one misfires
            for (int i = 0; i < kFrames; ++i) {
                s.frame();
                for (int n = 0; n < engines.count; ++n) burns[n] += s.shows(Look::Flame, glm::vec3(s.me().place) + engines.at[n] + glm::vec3(engines.apart, 0, 0), 0.01f) > 0;
            }
            for (int n = 0; n < engines.count; ++n) {
                const auto beside = [&](size_t i) { return glm::distance(glm::vec2(engines.at[n]), glm::vec2(parts[i].place)); };
                float least = 1e9f;
                for (const size_t i : all) least = std::min(least, beside(i));
                int its = 0, dead = 0;
                for (size_t k = 0; k < all.size(); ++k) if (beside(all[k]) < 1.1f * least + 0.05f) ++its, dead += out >> k & 1;
                const std::string who = name_of(kind) + ", engines out " + std::to_string(out) + ": nozzle " + std::to_string(n) + " burns in " + std::to_string(burns[n]) + " of 60 pictures";
                expect(dead == its ? burns[n] == 0 : dead == 0 ? burns[n] == kFrames : burns[n] > 0 && burns[n] < kFrames, who);
            }
        }
    }
}

// A Lancer has one lance: one beam comes out of it, and none when it is out.
void one_lance()
{
    for (const bool out : {false, true}) {
        Show s(ShipKind::Lancer);
        const ShipParts& parts = g_tuning.hulls.parts[static_cast<size_t>(ShipKind::Lancer)];
        size_t lance = 0;                                               // on its crest
        for (size_t i = 0; i < parts.size(); ++i) if ((parts[i].kind == PartKind::Weapon || parts[i].kind == PartKind::Laser) && parts[i].place.y > 1) lance = i;
        if (out) s.me().parts[lance] = 0;
        const glm::dvec3 at = s.me().place + glm::dvec3(0, 0, -300);
        s.frame({{.what = Event::What::Laser, .ship = s.fight.player, .from = s.me().place, .at = at, .strength = static_cast<float>(Gun::Beam)}});
        int beams = 0;
        for (const EffectNow& e : s.stage.effects().now) beams += e.look == Look::Beam && glm::distance(e.other, glm::vec3(at)) < 0.01f;
        expect(lance > 0 && beams == (out ? 0 : 1), std::string(out ? "its lance is out" : "it shoots") + ", and " + std::to_string(beams) + " beams come out of it");
    }
}

// Sounds that go on until somebody ends them: another round ends all of them, whatever the ship was doing.
void silence()
{
    for (const ShipKind kind : {ShipKind::Lancer, ShipKind::Sparrow}) {
        Show s(kind);
        expect(sound_open(s.sounds, VKPLAY_SOURCE_ASSETS "/sounds", false), "the sounds are there");
        s.me().boosts = true;
        if (kind == ShipKind::Lancer) s.me().glow = 0.6f;
        else s.me().arms.guns[0].gun = Gun::Lance, s.me().guns[0].charge = 0.1f;
        s.frame();
        const uint32_t before = sound_voices(s.sounds);
        s.shown.begin(s.stage, s.sounds, s.fight, {});
        std::vector<float> heard(size_t{2} * kSoundRate);
        for (int i = 0; i < 20; ++i) sound_mix(s.sounds, heard.data(), kSoundRate);         // whatever ends by itself has ended after 20 seconds
        expect(before >= 3 && sound_voices(s.sounds) == 0, name_of(kind) + ": of " + std::to_string(before) + " sounds " + std::to_string(sound_voices(s.sounds)) + " go on in the next round");
        sound_close(s.sounds);
    }
}

}   // namespace

int main()
{
    const std::string wrong = tuning_load(VKPLAY_SOURCE_ASSETS "/game/tuning.txt", g_tuning) + hulls_load(VKPLAY_SOURCE_ASSETS "/game/hulls", g_tuning.hulls);
    expect(wrong.empty(), "the numbers of the game: " + wrong);
    if (wrong.empty()) another_ship(), rounds(), after_a_fight(), nozzles(), one_lance(), silence();
    if (g_failures == 0) std::printf("what stands there belongs there\n");
    return g_failures ? 1 : 0;
}
