#include "scenes/space/workshop_shown.h"
#include "scenes/space/space_scene.h"

#include "base/assets.h"
#include "base/log.h"
#include "base/platform.h"
#include "base/kept_settings.h"
#include "base/sharpness.h"
#include "base/ui_light.h"
#include "base/space_sky.h"
#include "base/voice.h"
#include "game/story/night_words.h"
#include "game/sim/ability.h"
#include "game/sim/burst.h"
#include "game/chatter.h"
#include "game/fight.h"
#include "game/journey.h"
#include "game/sim/weapons.h"
#include "game/sim/power.h"
#include "game/sim/wrecks.h"
#include "scenes/model/stage.h"
#include "scenes/space/fight_shown.h"
#include "scenes/space/holo_shown.h"
#include "scenes/space/hud.h"
#include "scenes/space/look.h"
#include "scenes/space/place_loader.h"
#include "scenes/space/ship_outline.h"
#include "scenes/space/steering.h"

#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <future>
#include <optional>
#include <utility>

using glm::dvec3;
using glm::vec3;

namespace {

constexpr double kShiftAfter = 2000;            // metres from the middle of the picture; then that comes to the ship
constexpr float kSunAzimuth = 118, kSunElevation = 24, kPlanetAzimuth = 212, kPlanetElevation = -16, kPlanetDegrees = 74;
constexpr float kSpaceSun = 5;

vec3 direction_at(float azimuth, float elevation)
{
    const float a = glm::radians(azimuth), e = glm::radians(elevation);
    return {std::sin(a) * std::cos(e), std::sin(e), std::cos(a) * std::cos(e)};
}

class SpaceScene final : public Scene {
public:
    SpaceScene()
    {
        // What --set may still change.
        for (const auto& [name, value] : std::initializer_list<std::pair<const char*, float>>{
                 {"renderer", 2}, {"upscaler", 3}, {"render_lines", 540}, {"space", 1}, {"sun_azimuth", kSunAzimuth}, {"sun_elevation", kSunElevation}, {"sun_strength", kSpaceSun}, {"sun_size", 0.5f},
                 {"planet_azimuth", kPlanetAzimuth}, {"planet_elevation", kPlanetElevation}, {"planet_degrees", kPlanetDegrees}, {"star_light", 2.5f}, {"nebulae", 0.1f}, {"bloom", 0.05f}, {"bloom_width", 0.86f}, {"auto_exposure", 0}, {"exposure", 0.1f}, {"shine_spread", 1}, {"view_rays", 1}}) {
            if (!stage_->set(name, value)) log_error("the renderer has no setting '{}'", name);
        }
    }
    bool create(Gpu& gpu, const SceneInit& init) override;
    bool resize(Gpu& gpu, VkExtent2D extent) override 
    {
        const bool can = stage_->resize(gpu, extent);
        holo_.resize(gpu, extent);
        return can;
    }
    bool draw(const SceneFrame& frame) override;
    bool set(std::string_view name, float value) override;
    void ui() override;
    void destroy(Gpu& gpu) override
    {
        keeps(0, true);
        // What an evening brings: prices are set by that (docs/superpowers/plans/2026-12-30-the-climb.md).
        if (evening_) log_info("this evening: {:.0f} credits and {:.0f} owed at first, {:.0f} and {:.0f} at the end, after {:.0f} minutes", evening_->credits, evening_->owes, journey_.purse.credits, journey_.purse.owes, std::chrono::duration<double>(std::chrono::steady_clock::now() - evening_->from).count() / 60);
        sound_close(sounds_);
        holo_.destroy(gpu);
        stage_->destroy(gpu);
    }
    bool drives() const override { return true; }
    bool goes_back() override;
    SceneView drive(const Controls& controls, float dt) override;
    void hud(glm::vec2 size) override
    {
        hud_size_ = size;
        if (show_hud_) {
            // Only what one stops to read lies over the picture out of focus; in flight the picture is what one looks at.
            const bool stops = facts_.desk.on || facts_.shop.on;
            ui_light_want({.glow = look().glow, .backdrop = stops});
            facts_.blurred = stops ? ui_backdrop() : ImTextureID{};
            hud_draw(facts_, *ImGui::GetBackgroundDrawList(), size);
        }
        if (holo_shows_ > 0) holo_looked_at(size);
    }

private:
    void begin();
    void choose_target(const Controls& controls, const Ship* me);
    void keeps(float passed, bool now);
    std::optional<Saved> saved_;        // from another evening
    std::filesystem::path save_file_;   // empty: nothing is kept
    std::array<double, 6> kept_ = {};
    float keep_in_ = 5;
    int saving_ = -1;
    KeptSettings settings_;                 // what he has chosen on his own screen, apart from his pilot
    int look_said_ = -1;                // --set look
    void things_come_and_go();
    void sky(const SceneView& view);
    void drive_says(DriveSays says);
    bool autopilot(ShipInput& input);
    void ambush_says(const FightView& view);
    void goals_seen(HudFacts& facts) const;
    void radio(const std::vector<Event>& events, float dt);
    int station_before(const Ship* me, double* beside = nullptr) const;
    dvec3 station_at_place(size_t post) const;
    int target_post_ = -1;              // a station that he has chosen
    void speaks(const Said& said);
    void tasks(HudFacts& facts) const;
    void neighbours(HudFacts& facts) const;
    void fill_facts(const Controls& controls, const Ship* me, const SceneView& view, float dt);
    vec3 local(const dvec3& place) const { return vec3(place - origin_); }

    std::unique_ptr<Stage> stage_ = make_stage({.runs = fight_runs(), .only_patterns = true, .lamps = true, .room = place_room(), .effects = true});
    Sounds sounds_;
    TuningFile tuning_file_;
    Tuning tuning_;
    Journey journey_;
    Fight& fight_ = journey_.fight;     // the world as it is around the player
    PlaceLoader loader_;                // and what is seen of it
    PlaceDoor door_;
    std::filesystem::path assets_;
    void bring_places();
    PlaceBody giants() const { return {"models/space/giants.gltf", {"meridian", "stranger"}}; }
    std::string berth_;                 // in which he wakes up
    void wakes_up();
    void night_goes_on();               // the first night: it begins, and it ends
    int night_said_ = 0;                // --set night: with which beat it begins, 1 to 10
    bool first_night_ = false;          // of somebody who has never flown before
    float skips_ = 0;                   // seconds that he has held Enter
    bool night_was_ = false, comes_again_ = false;
    float black_ = 0;                   // before the eyes: 1 all of it
    NightRadio night_radio_;
    // Also what stands around it: whoever arrives sees all of it at once. If that never comes, he sees the place without.
    bool is_here(size_t place) const { return loader_.how_far(place_body(journey_.system.places[place])) == PlaceDoor::Far::Ready && loader_.how_far(place_around(journey_.system, place)) != PlaceDoor::Far::Comes; }
    std::future<RockGrid> coming_;      // what stands at a place that one will soon see
    std::optional<size_t> coming_which_;
    bool arena_ = false, patient_ = true, hurried_ = false, approach_ = false;
    int begin_at_ = 0, approach_how_ = 1;
    bool seed_said_ = false;
    float goal_for_ = 0;                // seconds in which another press of the key means: the next one
    float caught_ = 0.33f;              // on how many trips raiders come
    std::vector<AmbushSays> ambush_said_;       // since the last picture
    struct {
        Chatter chatter;
        Said said;
        std::vector<float> loud;        // of what is said, 30 a second
        double since = 1e9, lasts = 0;  // seconds; how long the voice takes
        Handle sound;
    } radio_;
    Handle pull_sound_;
    std::string says_;
    Handle drive_sound_;
    float says_for_ = 0;
    bool went_dark_ = false;                // so that one hears when it ends
    // How many lines are drawn before the picture is enlarged: by itself, or as he wants it.
    enum class Lines : uint8_t { Automatic, Full, Sharp, Medium, Fast, kCount };
    void picks_lines(Lines lines);
    Lines picks_ = Lines::kCount;           // kCount: nobody has said anything; a window then does it by itself, and everything else draws what `render_lines` says
    Sharpness sharpness_;
    World hall_before_, hall_now_;          // the world with another ship of his in the hall
    bool cut_ = false;                      // this picture has nothing to do with the last one
    float passed_ = 0;
    World before_;                      // the world one step ago
    FightShown shown_;
    HudFacts facts_;
    Holograms holo_;
    int holo_shows_ = 0;            // --set holo: for looking at them
    void holo_looked_at(glm::vec2 size);
    ChaseCamera camera_, seen_;     // behind the ship, or in its cockpit; and the same with a look around
    LookAround look_;
    CockpitState cockpit_;
    bool keys_shown_ = false, is_new_ = false;      // the list of keys, by K; a pilot who has only just begun
    float point_ = 0;               // --set point: the pointer lies that far to the right, in halves of the picture's height
    int power_said_ = 0;            // --set power: 1 to 4 press that key, 0 lets go
    float power_new_ = 0;           // seconds that the display still shows a change
    int power_to_ = 0;
    bool digit_answers_ = false;    // the digit that is held down belongs to a talk
    int burst_said_ = 0;            // --set burst: 1 ahead, 2 to the right, 3 to the left; 0 lets go of the key
    glm::vec2 look_held_ = {};      // degrees, for looking at one thing (--set look)
    dvec3 felt_speed_ = {};
    dvec3 origin_ = {};                 // whole metres
    bool pressed_drive_ = false;
    int hurts_ = 0;                         // for looking at damage: 1, and parts of his ship and of the target are hurt or out
    struct { double around = 0, up = 12, far = 0, along = 0, fov = 32; bool theirs = false; } photo_;            // a camera that stands still beside his ship, or beside the raider who is closest to him: far > 0
    int close_ = 0, trigger_ = 0;           // for looking at a ship from close by, and for shooting without a hand
    bool weapons_out_ = false;              // what the player wants; the rules say when they are
    double waits_ = 0;                  // seconds that the fight is behind the clock, less than a step
    float since_begin_ = 0;
    uint64_t rounds_ = 0;
    uint32_t target_ = 0, helped_ = 0;
    uint32_t parts_of_ = 0;             // whose part he has chosen, and which; -1: all of the ship
    int part_ = -1;
    std::map<ShipKind, ShipOutline> outlines_;
    HudFacts::Body body_of(const Ship& ship);
    void choose_part(bool next);
    float hit_ = 0;                     // 1 when a shot of ours lands, fading
    Fight::State told_ = Fight::State::Runs;
    bool bot_ = false, first_person_ = false, show_hud_ = true, fresh_ = true, has_sound_ = false, paused_ = false, again_ = false;
    float loud_ = 0.8f, bursts_ = 0;
    std::optional<Arms> wants_arms_;    // --set arms
    std::optional<std::array<int, kParts>> wants_parts_;         // --set fitted
    int shop_ = -1, practice_ = 0;      // --set shop, --set practice
    bool practised_ = false;            // in the last picture
    ShipKind camera_kind_ = ShipKind::Fighter;
    int set_ = 0, raiders_ = 0;         // which set of groups he has in hand; --set raiders
    float set_new_ = 0;                 // seconds that its name still stands there
    bool fixed_ = false;
    void takes_set(int set) { set_ = (set % kGunSets + kGunSets) % kGunSets, set_new_ = 2.5f; }
    // Whether what he fires just now has to be aimed ahead of whoever he means.
    bool aims_ahead(const Ship& me, const Controls& c) const
    {
        const uint8_t pressed = static_cast<uint8_t>((c.buttons[0] ? group_bit(set_, 0) : 0) | (c.buttons[1] ? group_bit(set_, 1) : 0));
        const auto any = [&](bool shining) { return std::ranges::any_of(me.arms.guns, [&](const GunFit& g) { return g.gun != Gun::None && (g.groups & pressed) && shines(g.gun) == shining; }); };
        return any(false) && !any(true);
    }
    bool at_quay_ = false, petrel_ = false;     // the camera is there; --set petrel
    struct Evening { double credits, owes; std::chrono::steady_clock::time_point from; };
    std::optional<Evening> evening_;            // how it began, in a window
    bool harrier_ = false, shrike_ = false, gyrfalcon_ = false, buzzard_ = false, gnat_ = false, lancer_ = false;
    int poses_ = -1;                    // --set poses: which kind of ship stands there alone
    uint32_t posed_ = 0;
    int ends_ = 0;
    float apart_ = 1;
    ShipKind stood_ = ShipKind::Sparrow;        // in the hall, in the last picture
    double credits_ = -1;                       // below 0: as he has
    double quay_clock_ = 0;
    Workshop shop_heard_;               // as it was in the last picture
    std::array<int, 3> shop_moves_ = {};
    bool berthed_ = false;
    Docking::State docking_was_ = Docking::State::None;
    void shop_sounds();
    WorkshopEye shop_eye_;              // in the hall of the workshop
    bool in_hall_ = false;
    float scattered_ = 0.13f;               // light that comes back from everything around a station (SpaceBodies::scattered)
    int seed_ = 1, visit_ = 0;
    size_t holds_seen_ = 0;
    glm::vec2 hud_size_ = {1280, 720}, desk_pointer_ = {};
    bool desk_clicked_ = false, back_ = false;
    float held_amount_ = 0;             // seconds that the key for more or fewer tonnes has been down
    int card_heard_ = -2;
    double quits_ = 0;                  // seconds that are left to press it again, after he has pressed Esc at a station where nothing is behind him
    int dock_ = 0, desk_page_ = -1;
    int contact_ = 0;                   // for looking at it: 1 hails whoever is there, 2 scans him
    int capital_ = 0;                   // 1: a corvette with two raiders comes for the player, 2: one without a pilot stands before him, to be looked at; 3: and it breaks up
    bool owed_ = false;                 // for looking at it: he has done what he was asked for, and nobody has paid him yet
    float raid_soon_ = 0;               // seconds until raiders fall upon a freighter, if one does not want to wait for them
    size_t tour_ = 0;                   // which corner of the way through the nest comes next
    glm::dquat last_facing_ = {1, 0, 0, 0};
    dvec3 last_place_ = {};             // of the ship; when it is gone the camera stays
};

bool SpaceScene::create(Gpu& gpu, const SceneInit& init)
{
    std::filesystem::path shapes, numbers;
    if (!asset_path(init.assets, "models/space/things.txt", shapes) || !asset_path(init.assets, "game/tuning.txt", numbers)) return false;
    tuning_file_.path = numbers;
    if (const std::string problem = tuning_load(numbers, tuning_); !problem.empty()) {
        log_error("'{}': {}", path_text(numbers), problem);
        return false;
    }
    if (const std::string lacks = fitting_lacks(tuning_); !lacks.empty()) log_warn("{}", lacks);
    if (const std::string problem = hulls_load(numbers.parent_path() / "hulls", tuning_.hulls); !problem.empty()) {
        log_error("{}: {}", path_text(numbers.parent_path() / "hulls"), problem);
        return false;
    }
    std::filesystem::path system;
    if (!asset_path(init.assets, "game/system.txt", system)) return false;
    if (const std::string problem = system_load(system, journey_.system); !problem.empty()) {
        log_error("'{}': {}", path_text(system), problem);
        return false;
    }
    patient_ = !init.interactive && !hurried_;
    if (init.interactive && picks_ == Lines::kCount) picks_lines(Lines::Automatic);
    assets_ = init.assets;
    door_.arrives = [this](const std::string& file, const std::string& object, uint32_t berth) { return stage_->arrives(assets_ / file, object, berth); };
    door_.how_far = [this](Handle mesh) { const Stage::Arriving far = stage_->how_far(mesh); return far == Stage::Arriving::Ready ? PlaceDoor::Far::Ready : far == Stage::Arriving::Never ? PlaceDoor::Far::Never : PlaceDoor::Far::Comes; };
    door_.leaves = [this](Handle mesh) { return stage_->leaves(mesh); };
    shown_.body = [this](std::string_view object) {
        if (has_night(journey_.night)) return loader_.mesh(giants(), object);
        if (!journey_.here) return Handle{};
        const Handle is = loader_.mesh(place_body(journey_.system.places[*journey_.here]), object);
        return is ? is : loader_.mesh(place_around(journey_.system, *journey_.here), object);
    };
    // Another start is another day, unless somebody wants to see the same one again.
    if (init.interactive && !seed_said_) seed_ = 1 + static_cast<int>(std::chrono::system_clock::now().time_since_epoch() / std::chrono::milliseconds(1) % 1000000), log_info("the dice: --set seed={}", seed_);
    SceneInit own = init;
    if (own.model.empty()) own.model = shapes;
    holo_.reads(init.assets);
    if (!stage_->create(gpu, own) || !holo_.create(gpu, *stage_, tuning_.hulls, [this](std::string_view object) { return loader_.mesh(giants(), object); })) return false;
    // A window goes on where he stopped; whatever takes pictures or measures begins anew, unless it asks for a pilot of its own.
    if (init.interactive && saving_ < 0) saving_ = 1;
    if (saving_ > 0 && !arena_ && visit_ == 0) {
        save_file_ = init.assets.parent_path() / "saves" / (saving_ == 2 ? "test.txt" : "pilot.txt");
        Saved read;
        std::string says;
        if (save_load(save_file_, read, says)) saved_ = std::move(read), log_info("goes on: {:.0f} credits, {}, from '{}'", saved_->credits, saved_->berth.empty() ? "out there" : "in a berth at " + saved_->berth, path_text(save_file_));
        else is_new_ = true, first_night_ = init.interactive || night_said_ > 0, log_info("a new pilot, who will be kept in '{}'", path_text(save_file_));
        if (!says.empty()) log_warn("{}", says);
    }
    if (init.interactive && saving_ > 0) settings_ = kept_settings_read(init.assets.parent_path() / "saves" / "settings.txt");
    look_use(static_cast<LookKind>(look_said_ >= 0 ? look_said_ : settings_.number("style", 0, static_cast<int>(LookKind::kCount) - 1)));
    has_sound_ = loud_ > 0 && sound_open(sounds_, init.assets / "sounds", init.interactive);
    return true;
}

// Another round, with other rocks and other luck.
void SpaceScene::begin()
{
    const uint64_t seed = static_cast<uint64_t>(seed_) + 7919 * rounds_++;
    if (coming_.valid()) coming_.wait();
    coming_ = {};
    const bool around = visit_ > 21;                   // 22 to 27 the smaller stations, 28 the highway, 29 the middle of the traffic; more of them below
    const size_t visits = around ? 0 : visit_ > 11 ? 3 : visit_ > 7 ? 2 : visit_ > 4 ? 1 : 0;      // which place, if one wants to look at one: 1 the mine, 2 the shipyard, 3 the nest
    if (arena_ || (visit_ > 0 && visits == 0 && !around)) {         // three waves in the field beside the station
        const System system = journey_.system;
        journey_.drive = {}, journey_.wingman = 0, journey_.here = 0, journey_.ride = {};
        fight_ = fight_begin(seed, tuning_, bot_, system.places[0].place - kStation);
        if (raiders_ == 1) fight_.kinds = {ShipKind::Lancer};
        if (raiders_ == 2) fight_.kinds = {ShipKind::Gnat}, fight_.more = 3;
        if (raiders_ == 3) fight_.kinds = {ShipKind::Bulwark, ShipKind::Light, ShipKind::Light};
        if (raiders_ == 4) fight_.kinds = {ShipKind::Light, ShipKind::Lancer, ShipKind::Gnat, ShipKind::Gnat, ShipKind::Bulwark};
    } else {
        // Whoever is lost begins again where he was last.
        const size_t at = std::min(visits > 0 || around ? visits : rounds_ > 1 && fight_.state == Fight::State::Lost ? journey_.last_station : rounds_ == 1 && saved_ && begin_at_ == 0 ? saved_->place : static_cast<size_t>(begin_at_), journey_.system.places.size() - 1);
        if (journey_.fixed > 0) journey_.system.places.resize(journey_.fixed);
        if (rounds_ > 1 && fight_.state == Fight::State::Lost) purse_lost(journey_.purse);
        Journey fresh = journey_begin(seed, journey_.system, tuning_, false, at);
        journey_.fight = std::move(fresh.fight), journey_.drive = {}, journey_.wingman = fresh.wingman, journey_.here = {};
        journey_.fixed = fresh.fixed, journey_.signs.clear(), journey_.ambush = {}, journey_.raid = fresh.raid, contact_forgives(journey_.contact), journey_.docking = {}, journey_.desk = {}, journey_.purse.jobs.clear(), journey_.purse.news.clear(), journey_.hand = {}, journey_.node.reset(), journey_.carried = {}, journey_.traffic = {}, journey_.ride = {}, journey_.nest = {}, tour_ = 0, journey_.chance = fresh.chance, journey_.last_station = fresh.last_station, journey_.caught = visits == 3 ? 0.0 : static_cast<double>(caught_);
        journey_.drive.goal = at == 0 ? 1 : 0;
        journey_.here = at;                          // so that this one is brought first
        bring_places();
        if (rounds_ == 1 && saved_) save_continues(*saved_, journey_);
        if (!capital(flown_kind(journey_.purse))) fight_boards(journey_.fight, flown_kind(journey_.purse));      // whoever was lost gets the same one back
        if (is_here(at)) journey_at(journey_, at, place_things(journey_.system, at, seed));
        else journey_.here = {}, journey_.fight.grid = {};       // its berth is just being left: a few pictures later
    }
    if (arena_ || (visit_ > 0 && visits == 0 && !around)) bring_places();
    says_for_ = 0;
    sound_stop(sounds_, drive_sound_), sound_stop(sounds_, radio_.sound);
    radio_ = {}, radio_.chatter.chance = seed * 31 + 5, radio_.chatter.names = seed;
    if (visit_ == 4) {                  // two raiders without a pilot stand before the ship, to be looked at from close by
        const Ship me = *world_find(fight_.world, fight_.player);
        const auto put = [&](ShipKind kind, const dvec3& at, double turned) { world_add(fight_.world, tuning_, kind, kTheirs, me.place + me.facing * (at * static_cast<double>(apart_)), me.facing * glm::angleAxis(glm::radians(turned), dvec3(0, 1, 0))); };
        if (poses_ >= 0 && poses_ < static_cast<int>(kShipKinds)) {             // one ship of any kind, as it stands in a yard: to be looked at from all sides (photo=)
            const auto kind = static_cast<ShipKind>(poses_);
            const bool raider = kind == ShipKind::Light || kind == ShipKind::Heavy || kind == ShipKind::Caracara || (kind >= ShipKind::Lancer && kind <= ShipKind::Bulwark);
            const dvec3 at = me.place + me.facing * dvec3(0, 150, capital(kind) ? -700 : -300);
            posed_ = capital(kind) ? capital_add(fight_.world, tuning_, kind, raider ? kTheirs : kOurs, at, me.facing) : world_add(fight_.world, tuning_, kind, raider ? kTheirs : kOurs, at, me.facing).id;
            std::erase_if(fight_.world.ships, [&](const Ship& o) { return o.id != fight_.player && o.id != posed_ && o.rides != posed_; });            // or somebody shoots at it
        } else if (raiders_ == 5) put(ShipKind::Shrike, {-17, 6, -52}, 40), put(ShipKind::Gyrfalcon, {17, 5, -50}, -35);
        else if (raiders_ > 0) put(ShipKind::Lancer, {17, 7, -22}, -35), put(ShipKind::Gnat, {4, 8, -20}, 150), put(ShipKind::Gnat, {-3, 11, -26}, 200), put(ShipKind::Bulwark, {-32, 9, -55}, 215);
        else put(ShipKind::Light, {17, 7, -22}, -35), put(ShipKind::Light, {4, 12, -58}, 150), put(ShipKind::Heavy, {-32, 9, -55}, 215);
    } else if (capital_ > 0) {
        const Ship me = *world_find(fight_.world, fight_.player);
        const dvec3 at = me.place + me.facing * (capital_ == 1 ? dvec3(500, 160, -3200) : dvec3(-20, 6, -150));
        const uint32_t it = capital_ == 1 ? fight_capital(fight_, ShipKind::Caracara, kTheirs, at, me.facing * glm::angleAxis(2.2, dvec3(0, 1, 0)), 0.5f) : capital_add(fight_.world, tuning_, ShipKind::Caracara, kTheirs, at, me.facing * glm::angleAxis(2.3, dvec3(0, 1, 0)));
        if (capital_ == 3) world_find(fight_.world, it)->hull = 0;
        for (int i = 0; capital_ == 1 && i < 2; ++i) {
            const uint32_t id = world_add(fight_.world, tuning_, ShipKind::Light, kTheirs, at + dvec3(120 * (i ? 1 : -1), 60, 40), me.facing * glm::angleAxis(3.1, dvec3(0, 1, 0))).id;
            fight_joins(fight_, id, 0.5f, it);
        }
    } else if (visits > 0 && fight_.grid.station) {         // 5 before the mine's pit, 6 in it, 7 at its pier; 8 before the open side of the dock, 9 in the ribs of the cruiser, 10 behind the yard, 11 over its bow; 12 before the nest's throat, 13 in it, 14 in the hall, 15 at the shaft, 16 before the back door
        constexpr dvec3 kFrom[] = {{330, -230, 820}, {105, -60, 405}, {250, 640, 420}, {760, 330, 760}, {5, 6, 430}, {-900, 260, 520}, {70, 120, -560}, {520, 80, 2050}, {56, -85, 800}, {100, 40, 170}, {700, 410, 1040}, {-1560, 160, -520}, {10, 14, 40}, {90, 55, 60}, {-150, -30, -30}, {330, 640, 1100}};
        constexpr dvec3 kTo[] = {{0, 20, 260}, {-35, -135, 325}, {0, 520, 230}, {-40, -10, 60}, {0, -2, -40}, {-380, 0, 40}, {-20, 60, -120}, {0, -20, 0}, {-25, -62, 520}, {-60, -20, -80}, {190, 100, 300}, {-750, 100, -300}, {-28, -8, -90}, {330, 110, 150}, {-232, -76, -138}, {120, 420, 500}};
        const Station& s = *fight_.grid.station;
        const auto which = static_cast<size_t>(std::min(visit_, 20) - 5);
        Ship& ship = *world_find(fight_.world, fight_.player);
        ship.place = s.place + s.stands * kFrom[which], ship.speed = dvec3(0);
        ship.facing = glm::quatLookAt(glm::normalize(s.stands * (kTo[which] - kFrom[which])), s.stands[1]);
        if (visit_ >= 19) {                 // what stands somewhere else each time: 19 the reactor, 20 the dish, 21 the first of the turrets
            std::vector<Event> none;
            (void)journey_step(journey_, {}, false, none);
            const Nest& n = journey_.nest;
            if (const Ship* it = world_find(fight_.world, visit_ == 19 ? n.reactor : visit_ == 20 ? n.dish : n.turrets.empty() ? 0 : n.turrets[0])) {
                const dvec3 at = it->place + (visit_ == 20 ? it->facing * dvec3(0, 24, 0) : dvec3(0)), out = visit_ == 20 ? it->facing * dvec3(0.5, 0.45, -1) : visit_ == 21 ? nose_of(*it) + it->facing * dvec3(0.5, 0.2, 0) : station_normal(*fight_.grid.station, it->place) + dvec3(0, 0.3, 0);
                Ship& me = *world_find(fight_.world, fight_.player);
                me.place = at + glm::normalize(out) * (visit_ == 20 ? 90.0 : visit_ == 21 ? 26.0 : 62.0), me.facing = glm::quatLookAt(glm::normalize(at - me.place), dvec3(0, 1, 0));
            }
        }
    } else if (around && journey_.traffic.life) {
        const Life& life = *journey_.traffic.life;
        const dvec3 middle = journey_.system.places[0].place;
        Ship& ship = *world_find(fight_.world, fight_.player);
        ship.speed = dvec3(0);
        dvec3 to = middle;
        // 33 and 34 the power station and the farm, 35 the harbour from outside, 36 in its hall, 37 out of it, 38 through its mouth.
        const auto which = static_cast<size_t>(visit_ < 28 ? visit_ - 22 : visit_ > 32 && visit_ < 36 ? visit_ - 27 : 1000);
        if (which < journey_.system.posts.size()) {
            const SmallStation& p = journey_.system.posts[which];
            const Station s = station_at(p.place, p.looks);
            ship.place = p.place + s.stands * (visit_ == 35 ? dvec3(520, 240, 1330) : dvec3(330, 150, 480)), to = p.place + s.stands * dvec3(0, 0, visit_ == 35 ? 330 : 0);
        } else if (visit_ > 35 && visit_ < 39 && journey_.system.posts.size() > 8) {
            const SmallStation& p = journey_.system.posts[8];
            const Station s = station_at(p.place, p.looks);
            const dvec3 from = visit_ == 36 ? dvec3(30, 18, 540) : visit_ == 37 ? dvec3(-40, 30, 175) : dvec3(6, -6, 790), at = visit_ == 36 ? dvec3(-10, -14, 100) : visit_ == 37 ? dvec3(20, -10, 560) : dvec3(0, -8, 200);
            ship.place = p.place + s.stands * from, to = p.place + s.stands * at;
        } else if (visit_ == 28 && life.highway.there()) {
            const Tube& t = life.highway.tubes[0];
            const double at = tube_near(t, life.posts[2].at).along - 9000;
            ship.place = middle + tube_at(t, at - 500), to = middle + tube_at(t, at);
        } else if (visit_ == 30) {              // 30 before the lane to the mine, 31 behind the patrol around Kestrel, 32 out in the lane, before a ring by which one gets in again
            const Track t = track_of(journey_.system, 0, false);
            ship.place = t.begin - t.ahead * 520.0 + dvec3(150, 90, 0), to = t.begin + t.ahead * 900.0;
        } else if (visit_ == 31 && !life.beats.empty()) {
            const auto one = std::ranges::find(life.craft, Trade::Frigate, &Craft::trade);
            const Flown f = craft_at(life, *one, life.now);
            ship.place = middle + f.at + f.facing * dvec3(150, 55, 210), to = middle + f.at + f.facing * dvec3(-20, 0, -40), ship.speed = f.speed;
        } else if (visit_ == 32) {
            const Track t = track_of(journey_.system, 0, false);
            ship.place = t.begin + t.ahead * (0.4 * t.length) + dvec3(500, 300, 0), journey_.node = lane_from_node(t, ship.place + t.ahead * 3000.0);
            to = journey_.node->begin;
        } else ship.place = middle + dvec3(1500, 900, 2300), to = middle + dvec3(300, 0, 500);
        ship.facing = glm::quatLookAt(glm::normalize(to - ship.place), dvec3(0, 1, 0));
        if (Ship* wing = world_find(fight_.world, journey_.wingman)) wing->place = ship.place + ship.facing * dvec3(30, 6, 34), wing->facing = ship.facing;
    } else if (visit_ > 0) {            // beside the station instead of where the fight begins: 1 before its bay, 2 at its ring, 3 in the bay
        const dvec3 looks = glm::normalize(kStationLooks), side = glm::normalize(glm::cross(dvec3(0, 1, 0), looks)), middle = fight_.middle + kStation;
        Ship& ship = *std::ranges::find(fight_.world.ships, fight_.player, &Ship::id);
        ship.place = visit_ == 1 ? middle + 1500.0 * looks + 300.0 * side + dvec3(0, 160, 0) : visit_ == 2 ? middle + 330.0 * looks + 780.0 * side + dvec3(0, 60, 0) : middle + 330.0 * looks;
        const dvec3 to = visit_ == 2 ? middle + 330.0 * side : middle;
        ship.facing = glm::quatLookAt(glm::normalize(to - ship.place), dvec3(0, 1, 0));
        ship.speed = dvec3(0);
    }
    if (raid_soon_ > 0) journey_.raid.next = static_cast<double>(raid_soon_), journey_.caught = std::max(journey_.caught, 0.01);
    berth_ = rounds_ == 1 && saved_ ? saved_->berth : "";
    wakes_up();
    saved_.reset();
    before_ = fight_.world;
    const Ship& me = *world_find(fight_.world, fight_.player);
    const dvec3 origin = glm::round(me.place);
    origin_ = origin;
    shown_.begin(*stage_, sounds_, fight_, origin_);
    Effects& effects = stage_->effects();
    effects.stars.strength = 1.6f;
    chase_begin(camera_, me.place, me.facing, first_person_);
    last_place_ = me.place, last_facing_ = me.facing;
    if (rounds_ == 1 && saving_ > 0) evening_ = Evening{journey_.purse.credits, journey_.purse.owes, std::chrono::steady_clock::now()};
    if (credits_ >= 0) journey_.purse.credits = std::exchange(credits_, -1.0);
    if (harrier_ && !arena_) journey_.purse.parked[1] = {.his = true, .arms = arms_built(kOwn[1].kind)}, fighter_takes(journey_.purse, 1), fight_boards(fight_, kOwn[1].kind);
    for (const auto& [wants, which] : {std::pair{gyrfalcon_, 2}, {shrike_, 3}, {buzzard_, 4}, {gnat_, 5}})
        if (wants && !arena_) journey_.purse.parked[static_cast<size_t>(which)] = {.his = true, .arms = arms_built(kOwn[which].kind)}, fighter_takes(journey_.purse, static_cast<size_t>(which)), fight_boards(fight_, kOwn[which].kind);
    if (petrel_ && !arena_) journey_.purse.corvette = journey_.purse.flies = true, journey_.purse.fuel = kCorvetteTank, fight_boards(fight_, ShipKind::Petrel);
    if (lancer_) fight_boards(fight_, ShipKind::Lancer), first_person_ = false;
    waits_ = 0, since_begin_ = 0, target_ = 0;
    fresh_ = true, again_ = false;
}

bool SpaceScene::set(std::string_view name, float value)
{
    const bool on = value != 0;
    if (name == "bot") return bot_ = on, true;
    if (name == "sharpness") return picks_lines(static_cast<Lines>(std::clamp(value, 0.0f, static_cast<float>(Lines::Fast)))), true;
    if (name == "render_lines" || name == "quality") picks_ = Lines::Fast;       // whoever names a size wants that one
    if (name == "power") return power_said_ = static_cast<int>(std::clamp(value, 0.0f, 4.0f)), true;
    if (name == "point") return point_ = value, true;
    if (name == "keys") return keys_shown_ = on, true;
    if (name == "style") return look_said_ = std::clamp(static_cast<int>(value), 0, static_cast<int>(LookKind::kCount) - 1), look_use(static_cast<LookKind>(look_said_)), true;
    if (name == "burst") return burst_said_ = static_cast<int>(value), true;
    if (name == "weapons") return weapons_out_ = on, true;
    if (name == "seed") return seed_said_ = true, seed_ = static_cast<int>(std::clamp(value, 0.0f, 1e6f)), true;
    if (name == "first_person") return first_person_ = on, true;
    if (name == "look") return look_held_.x = value, true;
    if (name == "look_up") return look_held_.y = value, true;
    if (name == "again") return again_ = on, true;
    if (name == "arena") return arena_ = on, true;
    if (name == "begin_at") return begin_at_ = static_cast<int>(std::clamp(value, 0.0f, 100.0f)), true;
    if (name == "approach") return approach_ = on, approach_how_ = static_cast<int>(value), true;
    if (name == "signs") return journey_.only_signs = static_cast<int>(std::clamp(value, 0.0f, 3.0f)), true;
    if (name == "save") return saving_ = static_cast<int>(value), true;                 // 0: nothing is read or kept, 2: a pilot for tests
    if (name == "page") return desk_page_ = static_cast<int>(value), true;             // of a station's screen, for looking at it
    if (name == "dock") return dock_ = static_cast<int>(value), true;                 // 1: asks for a berth at Kestrel, 2: and is taken in
    if (name == "contact") return contact_ = static_cast<int>(value), true;
    if (name == "standing") return journey_.contact.standing[Owner::Watch] = std::clamp(static_cast<double>(value), -100.0, 100.0), true;       // of the Watch; at @N, since a round begins with less anger
    if (name == "capital") return capital_ = static_cast<int>(value), true;
    if (name == "owed") return owed_ = value > 0, true;
    if (name == "raid") return raid_soon_ = value, true;
    if (name == "ambush") return caught_ = std::clamp(value, 0.0f, 1.0f), journey_.caught = static_cast<double>(caught_), true;
    if (name == "apart") return apart_ = std::clamp(value, 1.0f, 100.0f), true;        // with visit=4: the raiders stand so many times farther away
    if (name == "visit") return visit_ = static_cast<int>(value), true;
    if (name == "fuel") return journey_.purse.fuel = std::clamp(static_cast<double>(value), 0.0, 1.0) * tank_room(journey_.purse), true;
    if (name == "ends") return ends_ = std::clamp(static_cast<int>(value), 0, 3), true;       // for looking at it: all raiders end, 1 at once, 2 tumbling, 3 in parts
    if (name == "hurts") return hurts_ = static_cast<int>(value), true;
    if (name == "photo") return photo_.far = value, true;
    if (name == "photo_around") return photo_.around = value, true;
    if (name == "photo_up") return photo_.up = value, true;
    if (name == "photo_along") return photo_.along = value, true;
    if (name == "poses") return poses_ = static_cast<int>(value), true;      // with visit=4: the ship of that number in ShipKind, alone
    if (name == "photo_theirs") return photo_.theirs = value > 0, true;
    if (name == "photo_fov") return photo_.fov = std::clamp(static_cast<double>(value), 5.0, 90.0), true;
    if (name == "close") return close_ = static_cast<int>(value), true;
    if (name == "trigger") return trigger_ = static_cast<int>(value), true;
    if (name == "bursts") return bursts_ = std::max(value, 0.0f), true;
    if (name == "hud") return show_hud_ = on, true;
    if (name == "holo") return holo_shows_ = static_cast<int>(std::clamp(value, 0.0f, 9.0f)), true;       // holo_show in holo_shown.h
    if (name == "break") holo_.mistake = static_cast<uint32_t>(std::clamp(value, 0.0f, 1e6f));       // and the stage hears of it as well
    if (name == "reactor" || name == "dish") {                     // 0, in the raiders' nest: it bursts
        if (Ship* it = world_find(fight_.world, name == "dish" ? journey_.nest.dish : journey_.nest.reactor); it && !on) it->hull = 0;
        return true;
    }
    if (name == "impatient" && !on) hurried_ = false;
    if (name == "impatient" && on) hurried_ = true;                 // a run without a window that waits for nothing, for measuring
    if (name == "night") return night_said_ = std::clamp(static_cast<int>(value), 0, kNightBeats), true;       // the first night, from this beat on
    if (name == "practice") return practice_ = std::clamp(static_cast<int>(value), 0, 12), shop_ = practice_ > 0 ? 10 * static_cast<int>(Bay::Practice) + std::min(practice_, 9) : -1, true;   // with dock=2 visit=38: out for a fight against these, 1 to 6
    if (name == "shop") return shop_ = std::clamp(static_cast<int>(value), 0, 119), true;       // while docked at Kestrel: into the workshop, to place shop / 10, and there to row shop % 10 of what there is, from 1; 100: up again; 107: only to the cards; 110 to 113: what is ready-made
    if (name == "harrier") return harrier_ = on, true;          // likewise his Harrier
    if (name == "shrike") return shrike_ = on, true;
    if (name == "gyrfalcon") return gyrfalcon_ = on, true;
    if (name == "buzzard") return buzzard_ = on, true;
    if (name == "gnat") return gnat_ = on, true;
    if (name == "lancer") return lancer_ = on, true;            // for a trial: the raiders' ship with their numbers, seen from outside only. Nobody sells it, and his own one is back after a stop
    if (name == "credits") return credits_ = static_cast<double>(value), true;      // so many, at the beginning
    if (name == "petrel") return petrel_ = on, true;            // from the start: his own corvette, and he is in it
    if (name == "arms") {                                   // 100 x laser + 10 x gun + missiles, as in Arms: 210 is lance, scatter gun, seekers
        const int n = static_cast<int>(value);
        const int of[3] = {n / 100 % 10, n / 10 % 10, n % 10};
        if (!(value >= 0 && value < 300) || std::ranges::any_of(of, [](int k) { return k >= kArmsOfEach; })) return false;
        Arms arms;
        for (size_t slot = 0; slot < 3; ++slot) arm_put(arms, slot, static_cast<uint8_t>(of[slot]));
        return wants_arms_ = arms, true;
    }
    if (name == "fitted") {                                 // a digit for each of kFittings, 0 to 2: 00201 is coils II and nozzles I
        int n = static_cast<int>(value);
        std::array<int, kParts> steps = {};
        for (size_t i = kParts; i-- > 0; n /= 10) if ((steps[i] = n % 10) > kMostSteps || n < 0) return false;
        return n == 0 ? wants_parts_ = steps, true : false;
    }
    if (name == "fixed") return fixed_ = on, true;              // together with arms: in mounts that look where the nose does
    if (name == "set") return takes_set(static_cast<int>(value) - 1), true;       // which of the three sets of groups he has in hand, 1 to 3
    if (name == "raiders") {                                // 1 lancers, 2 gnats, 3 a bulwark, 4 all of them: who comes in an arena, or stands there with visit=4
        return raiders_ = std::clamp(static_cast<int>(value), 0, 5), true;        // 5, only with visit=4: a Shrike and a Gyrfalcon, to look at
    }
    if (name == "scattered") return scattered_ = value >= 0 ? std::min(value, 10.0f) : 0.0f, true;
    if (name == "loud") return loud_ = value >= 0 ? std::min(value, 1.0f) : 0.0f, true;
    return stage_->set(name, value);
}

void SpaceScene::picks_lines(Lines lines)
{
    constexpr float kLines[] = {0, 4320, 960, 720, 540};
    picks_ = lines;
    if (lines == Lines::Automatic) sharpness_ = {}, stage_->set("render_lines", static_cast<float>(sharpness_.lines));
    else stage_->set("render_lines", kLines[static_cast<size_t>(lines)]);
}

bool SpaceScene::draw(const SceneFrame& frame)
{
    if (picks_ == Lines::Automatic && frame.timers) {
        const auto whole = std::ranges::find(frame.timers->results, "frame", &PassTime::name);
        const float ms = whole != frame.timers->results.end() ? static_cast<float>(whole->ms) : 0;
        const uint32_t before = sharpness_.lines, now = sharpness_step(sharpness_, ms, passed_, frame.extent.height, cut_);
        if (now != before) log_info("sharpness: {} lines instead of {}, a frame took {:.1f} ms", now, before, ms), stage_->set("render_lines", static_cast<float>(now));
    }
    if (!stage_->draw(frame)) return false;
    holo_.draw(frame.cmd, frame.timers);
    return true;
}

void SpaceScene::holo_looked_at(glm::vec2 size)
{
    if (holo_shows_ == 4) return holo_show_all(holo_, holo_wanted(journey_.system), *ImGui::GetBackgroundDrawList(), size);
    const Ship* const me = world_find(fight_.world, fight_.player);
    const Ship* other = world_find(fight_.world, target_);
    if (!other) for (const Ship& s : fight_.world.ships) if (s.id != fight_.player && flies(s.kind) && (!other || s.side == kTheirs)) other = &s;
    holo_show(holo_, holo_shows_, me ? me->kind : ShipKind::Sparrow, other ? other->kind : ShipKind::Light, static_cast<double>(fight_.world.step) * kStep, *ImGui::GetBackgroundDrawList(), size);
}

void SpaceScene::ui()
{
    ImGui::Checkbox("somebody else flies", &bot_);
    if (ImGui::IsItemDeactivatedAfterEdit()) begin();
    ImGui::SliderFloat("volume", &loud_, 0, 1, "%.2f");
    if (ImGui::Button("another round")) begin();
    if (!save_file_.empty() && ImGui::Button("a new pilot")) {          // the old one stays beside it
        std::error_code error;
        std::filesystem::path old = save_file_;
        old += ".retired";
        std::filesystem::rename(save_file_, old, error);
        journey_.purse = {}, journey_.contact = {}, journey_.waits.reset(), begin();
    }
    ImGui::TextUnformatted("numbers: assets/game/tuning.txt, read again when saved");
    stage_->ui();
}

// Whenever something has changed that he would not like to do again, and once a minute.
void SpaceScene::keeps(float passed, bool now)
{
    if (save_file_.empty() || rounds_ == 0 || first_night_) return;
    const Purse& p = journey_.purse;
    const std::array<double, 6> is = {p.credits, static_cast<double>(p.jobs.size()), hold_used(p), static_cast<double>(p.holds + 3 * (p.racks + 3 * (p.coils + 3 * (p.tanks + 3 * p.jets)))), static_cast<double>(journey_.docking.state == Docking::State::Docked), static_cast<double>(world_find(fight_.world, fight_.player) != nullptr)};
    if (is != kept_) kept_ = is, keep_in_ = std::min(keep_in_, 0.7f);
    if ((keep_in_ -= passed) > 0 && !now) return;
    keep_in_ = 60;
    if (const std::string wrong = save_write(save_file_, save_of(journey_)); !wrong.empty()) log_warn("the pilot is not saved: {}", wrong), says_ = "not saved: " + wrong, says_for_ = 5;
}

void SpaceScene::choose_target(const Controls& controls, const Ship* me)
{
    if (!world_find(fight_.world, target_)) target_ = 0;
    if (!me) return;
    std::vector<uint32_t> enemies;
    // Those who fly come first, then what stands close by, and the dish from anywhere.
    for (const bool flying : {true, false})
        for (const Ship& s : fight_.world.ships)
            if (s.side == kTheirs && !hidden(s) && flies(s.kind) == flying && (flying || s.id == target_ || glm::distance(s.place, me->place) < (s.kind == ShipKind::Turret ? 900 : s.kind == ShipKind::Mounted ? 2500 : 6000))) enemies.push_back(s.id);
    if (has_night(journey_.night)) {                        // of the black one only what he is to break, and that before all others
        const std::vector<uint32_t> goals = night_goals(journey_.night, fight_.world);
        std::erase_if(enemies, [&](uint32_t id) { const Ship& s = *world_find(fight_.world, id); return giant(s.kind) || s.rides != 0; });
        enemies.insert(enemies.begin(), goals.begin(), goals.end());
        if (std::ranges::find(enemies, target_) == enemies.end()) target_ = 0;
    }
    // Whoever only has his own business is looked at on purpose: with him before the nose.
    if (const Ship* now = world_find(fight_.world, target_); now && now->side == kNobodys && glm::distance(now->place, me->place) > 1.1 * kRealWithin) target_ = 0;
    if (controls.pressed.test('T')) {
        uint32_t found = 0;
        double least = 0.9945;                  // 6 degrees
        for (const Ship& s : fight_.world.ships) {
            const dvec3 off = s.place - me->place;
            const double away = glm::length(off), beside = glm::dot(off / std::max(away, 1.0), nose_of(*me)) + 0.02 * std::min(1.0, static_cast<double>(fight_.tuning.ships[static_cast<size_t>(s.kind)].length) / std::max(away, 1.0));
            if (s.side == kNobodys && s.id != target_ && beside > least) least = beside, found = s.id;
        }
        const bool threatened = std::ranges::any_of(enemies, [&](uint32_t id) { return glm::distance(world_find(fight_.world, id)->place, me->place) < 3000; });
        // Or a station that he looks at, after the ship before it.
        double beside = 180;
        const int chosen = std::exchange(target_post_, -1), station = station_before(me, &beside);
        const bool ship_first = found && (chosen >= 0 || target_ == 0 || beside > 12);
        if (!threatened && !ship_first && station >= 0 && station != chosen && beside < 12) return void((target_post_ = station, target_ = 0));
        if (found && !threatened) return void(target_ = found);
        if (enemies.empty()) target_ = 0;
    }
    if (enemies.empty()) return;
    if (const Ship* now = world_find(fight_.world, target_); now && now->side == kNobodys && !controls.pressed.test(Controls::Tab)) return;
    if (controls.pressed.test('T') || controls.pressed.test(Controls::Tab)) {
        const auto now = std::ranges::find(enemies, target_);
        target_ = now == enemies.end() || now + 1 == enemies.end() ? enemies.front() : *(now + 1);
    }
    if (target_ == 0) {
        target_ = aimed_at(fight_.world, *me);
        if (target_ == 0) target_ = *std::ranges::min_element(enemies, {}, [&](uint32_t id) { const Ship& s = *world_find(fight_.world, id); return glm::distance(s.place, me->place) + (flies(s.kind) ? 0 : 1e5); });
    }
}

// The bodies of places come and go while one flies. Without a window, and when a round begins, everybody waits for them; else nobody ever does.
void SpaceScene::bring_places()
{
    std::vector<PlaceBody> wanted;
    if (has_night(journey_.night)) wanted.push_back(giants());
    else if (arena_ || (visit_ > 0 && visit_ < 5)) wanted.push_back(place_body(journey_.system.places[0]));
    else {
        const std::vector<size_t> places = places_wanted(journey_);
        for (const size_t place : places) wanted.push_back(place_body(journey_.system.places[place]));
        for (const size_t place : places) if (PlaceBody around = place_around(journey_.system, place); !around.file.empty()) { wanted.push_back(std::move(around)); break; }
    }
    loader_.step(door_, wanted);
    if (!patient_ && rounds_ > 0 && since_begin_ > 0) return;
    (void)stage_->finish_arriving();
    loader_.step(door_, wanted);
}

// What stands at a place is worked out by another thread while one is still far away.
void SpaceScene::things_come_and_go()
{
    bring_places();
    if (arena_ || (visit_ > 0 && visit_ < 5) || has_night(journey_.night)) return;
    if (comes_again_) {                                     // back from another time: what stood around him has to be brought once more
        if (!journey_.here) comes_again_ = false;
        else if (is_here(*journey_.here)) comes_again_ = false, shown_.comes(*stage_, fight_.grid, origin_);
        return;
    }
    const std::optional<size_t> wants = journey_wants(journey_);
    // Something that never comes is left out, instead of having somebody fall out before nothing.
    for (size_t i = 0; i < journey_.fixed; ++i) {
        Place& p = journey_.system.places[i];
        if (p.gone || loader_.how_far(place_body(p)) != PlaceDoor::Far::Never) continue;
        log_error("'{}' cannot be shown, so nobody can fly there", p.name);
        p.gone = true, says_ = p.name + ": no signal", says_for_ = 5;
    }
    journey_.drive.awaited = journey_.drive.goal && *journey_.drive.goal < journey_.fixed && !is_here(*journey_.drive.goal) ? journey_.drive.goal : std::nullopt;
    if (wants == journey_.here) return;
    if (journey_.here) shown_.goes(*stage_), journey_at(journey_, {}, {});
    if (!wants) return;
    if (!coming_.valid() || coming_which_ != wants) {
        if (coming_.valid()) coming_.wait();
        coming_which_ = wants;
        coming_ = std::async(std::launch::async, place_things, journey_.system, *wants, static_cast<uint64_t>(seed_));
    }
    if (patient_) coming_.wait();
    if (coming_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    if (!is_here(*wants)) return;                           // the rules know nothing that one does not see
    // From now on the middle of the picture rests again, near the ship, in whole metres.
    journey_at(journey_, wants, coming_.get());
    if (const Ship* me = world_find(fight_.world, fight_.player); me && *wants < journey_.fixed) log_info("{} is there, {:.0f} km away", journey_.system.places[*wants].name, glm::distance(me->place, journey_.system.places[*wants].place) / 1000);
    shown_.comes(*stage_, fight_.grid, origin_);
}

// The first night. While its two large ships are still on their way to the card nothing moves, and it is dark.
void SpaceScene::night_goes_on()
{
    Night& n = journey_.night;
    if (night_said_ > 0 && !n.on && !arena_ && since_begin_ > 0.2f) {
        night_begins(journey_, static_cast<uint64_t>(seed_), static_cast<Night::Beat>(std::exchange(night_said_, 0) - 1));
        log_info("night: begins");
    }
    // Whoever has never flown begins with it.
    if (first_night_ && !n.on && since_begin_ > 0.05f) night_begins(journey_, static_cast<uint64_t>(seed_)), log_info("night: begins, for a new pilot");
    if (n.on && n.ends) {
        log_info("night: over, {}", n.saved ? "her people got out" : "nobody got out");
        const Night was = n;
        night_leaves(journey_);
        journey_.purse.night = night_kept(was);
        if (std::exchange(first_night_, false)) {           // months later
            saved_ = career_begins(was), rounds_ = 0, night_was_ = false, black_ = 1;
            shown_.goes(*stage_);
            begin();
            return keeps(0, true);
        }
    }
    if (n.on != night_was_) {
        night_was_ = n.on, night_radio_ = {}, target_ = 0, weapons_out_ = false;
        shown_.goes(*stage_), comes_again_ = !n.on, black_ = 1;
        before_ = fight_.world;
    }
}

// In the berth where he fell asleep; as soon as the stations are there.
void SpaceScene::wakes_up()
{
    if (berth_.empty() || !journey_.traffic.life) return;
    const std::vector<Post>& posts = journey_.traffic.life->posts;
    const auto post = std::ranges::find(posts, std::exchange(berth_, {}), &Post::name);
    if (post == posts.end() || post->keeps_away <= 0 || !docking_asks(journey_, static_cast<uint32_t>(post - posts.begin())).empty()) return;
    Docking& d = journey_.docking;
    d.state = Docking::State::Docked, d.since = 60;
    Ship& ship = *world_find(fight_.world, fight_.player);
    ship.place = journey_.system.places[journey_.traffic.place].place + d.way.back(), ship.facing = glm::quatLookAt(d.out, std::abs(d.out.y) < 0.98 ? dvec3(0, 1, 0) : dvec3(1, 0, 0)), ship.speed = {}, ship.throttle = 0;
    before_ = fight_.world;
}

// Sun, planets and moons as they stand for whoever looks.
void SpaceScene::sky(const SceneView& view)
{
    const std::vector<Body>& bodies = journey_.system.bodies;
    const dvec3 eye = seen_.place;
    const dvec3 to_sun = bodies[0].place - eye;
    const double away = glm::length(to_sun);
    SpaceBodies seen = {.to_sun = vec3(to_sun / away), .sun = kSpaceSun * static_cast<float>(std::clamp(std::pow(1.496e11 / away, 0.7), 0.35, 1.8)), .all = {}, .scattered = scattered_ * vec3(0.72f, 0.93f, 1.12f)};
    // Around a station there is always light from somewhere; far out a shadow is black.
    if (const auto& station = fight_.grid.station) seen.scattered *= 0.12f + 0.88f * static_cast<float>(1 - glm::smoothstep(15e3, 90e3, glm::distance(station->place, eye)));
    else seen.scattered *= 0.12f;
    Effects& effects = stage_->effects();
    effects.stars.others = {};
    size_t hides = 0;
    for (size_t i = 1; i < bodies.size(); ++i) {
        const Body& b = bodies[i];
        SkyBody s = body_seen(eye, b.place, b.radius);
        s.ground = static_cast<Ground>(b.ground), s.seed = static_cast<float>(b.seed), s.axis = vec3(b.axis), s.ring = static_cast<float>(b.ring), s.air = static_cast<float>(b.air), s.tint = vec3(b.tint);
        seen.all.push_back(s);
        if (b.ring > 0) effects.stars.to_planet = s.to, effects.stars.planet_degrees = 2 * glm::degrees(std::asin(s.half)), effects.stars.ring = s.axis;
        else if (hides < effects.stars.others.size() && s.half > 1e-4f) effects.stars.others[hides++] = glm::vec4(s.to, s.half);
    }
    stage_->bodies(seen);
    effects.to_sun = seen.to_sun, effects.sun = vec3(seen.sun);

    // The sun's disc, as far away as makes no difference, and what a lens makes of it.
    const float half = static_cast<float>(bodies[0].radius / away) * 1.33f;
    const vec3 through = sun_through(seen, half), sun = view.position + 1e6f * seen.to_sun;
    if (glm::dot(through, vec3(1)) < 1e-4f) return;
    effect_show(effects, {.look = Look::Disc, .place = sun, .light = 900.0f * through, .size = 1e6f * half});
    effect_show(effects, {.look = Look::Glare, .place = sun, .other = {1e6f * half, 0, 0}, .light = through * vec3(1.5f, 1.4f, 1.25f), .size = 0.5f});
    constexpr struct { float where, size; vec3 light; } kGhosts[] = {{-0.35f, 0.045f, {0.10f, 0.16f, 0.20f}}, {-0.62f, 0.10f, {0.05f, 0.09f, 0.06f}}, {0.42f, 0.03f, {0.20f, 0.12f, 0.06f}}, {-1.15f, 0.17f, {0.035f, 0.03f, 0.06f}}, {0.7f, 0.02f, {0.12f, 0.16f, 0.22f}}};
    for (const auto& g : kGhosts) effect_show(effects, {.look = Look::Ghost, .place = sun, .other = {1e6f * half, g.where, 0}, .light = 0.16f * g.light * through, .size = g.size});
}

void SpaceScene::drive_says(DriveSays says)
{
    const auto say = [&](const char* words) { says_ = words, says_for_ = 2.5f; };
    const auto lets_go = [&] { sound_stop(sounds_, drive_sound_), sound_play(sounds_, "drive_out", {.own = true}, 0.8f), camera_.shakes = 0.8f; };
    switch (says) {
    case DriveSays::Nothing: break;
    case DriveSays::Loads:
        if (journey_.drive.weak) say("the tank is empty: the drive runs weakly");
        drive_sound_ = sound_loop(sounds_, "drive_loads", {.own = true}, 0.55f); break;
    case DriveSays::Stops: say("drive off"), sound_stop(sounds_, drive_sound_); break;
    case DriveSays::Out: say("the drive is still out"); break;
    case DriveSays::TooClose: say("too close to a station for the drive"); break;
    case DriveSays::Goes: sound_stop(sounds_, drive_sound_), sound_play(sounds_, "drive_goes", {.own = true}, 0.9f), drive_sound_ = sound_loop(sounds_, "drive", {.own = true}, 0.4f), camera_.shakes = 0.9f;
        if (!journey_.signs.empty()) say("signals beside the way   look at one and press G"), says_for_ = 5;
        break;
    case DriveSays::Arrives:
        if (journey_.here && *journey_.here < journey_.fixed) say(journey_.system.places[*journey_.here].name.c_str());
        lets_go();
        break;
    case DriveSays::LetsGo: lets_go(); break;
    case DriveSays::Ground: say("too low for the drive"), lets_go(); break;
    case DriveSays::Charged: say("charged"); break;
    case DriveSays::Whole: say("full drive"), sound_play(sounds_, "drive_goes", {.own = true}, 0.6f, 1.25f), camera_.shakes = std::max(camera_.shakes, 0.5f); break;
    }
}

// Somebody who flies to the goal by himself, for films and measurements. Returns whether he presses the drive's key.
bool SpaceScene::autopilot(ShipInput& input)
{
    const Ship* me = world_find(fight_.world, fight_.player);
    if (!me || !journey_.drive.goal) return false;
    if (approach_how_ == 4 && !journey_.system.lanes.empty()) {     // 4: through the lane that begins where he is, and at its end through the next one: round and round
        const auto away_from = [&](const Lane& l) { return glm::distance(journey_.system.places[l.a].place, me->place); };
        const auto next = std::ranges::min_element(journey_.system.lanes, {}, away_from);
        const Track t = track_of(journey_.system, static_cast<size_t>(next - journey_.system.lanes.begin()), false);
        const dvec3 before = t.begin - me->place;
        const double away = glm::dot(before, t.ahead);
        // Straight at the ring from before it, else first to a place before it.
        const dvec3 way = away > 0.5 * glm::length(before) ? before : before - t.ahead * 900.0;
        const dvec3 to = glm::inverse(me->facing) * glm::normalize(way);
        input = {};
        input.turn = {static_cast<float>(std::clamp(to.y * 3, -0.6, 0.6)), static_cast<float>(std::clamp(-to.x * 3, -0.6, 0.6)), 0};
        if (to.z > 0) input.turn.y = to.x > 0 ? -0.6f : 0.6f;
        input.thrust.z = 1, input.boost = glm::length(way) > 1500 && -to.z > 0.97;
        return false;
    }
    if (approach_how_ == 6) {                                   // 6: with a cruise to whoever is being attacked near the station
        const Ship* prey = journey_.raid.state == Raid::State::On ? world_find(fight_.world, journey_.raid.ship) : nullptr;
        input = {};
        if (!prey) return false;
        const dvec3 off = prey->place - me->place, to = glm::inverse(me->facing) * glm::normalize(off);
        const double hard = journey_.drive.state == Drive::State::On ? 0.09 : 0.6;
        input.turn = {static_cast<float>(std::clamp(to.y * 3, -hard, hard)), static_cast<float>(std::clamp(-to.x * 3, -hard, hard)), 0};
        if (to.z > 0) input.turn.y = to.x > 0 ? -0.6f : 0.6f;
        input.thrust.z = glm::length(off) > 600 ? 1.0f : -1.0f;
        return journey_.drive.state == Drive::State::Off && glm::length(off) > 2600 && -to.z > 0.998;
    }
    if (approach_how_ == 5 && fight_.grid.station && fight_.grid.station->file == "nest") {         // 5: through the raiders' caves: in by the throat, through the hall, and out to the sun
        constexpr dvec3 kWay[] = {{77, -90, 1375}, {75, -88, 875}, {31, -78, 700}, {-28, -56, 512}, {12, -38, 338}, {80, 0, 180}, {130, 40, 100}, {155, 72, 205}, {193, 100, 305}, {360, 186, 570}, {514, 267, 812}, {1125, 590, 1775}, {3250, 1750, 5000}};
        const Station& s = *fight_.grid.station;
        const dvec3 at = glm::transpose(s.stands) * (me->place - s.place);
        while (tour_ + 1 < std::size(kWay) && glm::distance(at, kWay[tour_]) < (tour_ == 0 ? 260 : 38)) ++tour_;
        const dvec3 to = glm::inverse(me->facing) * glm::normalize(s.stands * (kWay[tour_] - at));
        input = {};
        input.turn = {static_cast<float>(std::clamp(to.y * 2.5, -0.7, 0.7)), static_cast<float>(std::clamp(-to.x * 2.5, -0.7, 0.7)), 0};
        if (to.z > 0) input.turn.y = to.x > 0 ? -0.7f : 0.7f;
        const float wants = tour_ == 0 || tour_ > 10 ? 1.0f : tour_ > 4 && tour_ < 8 ? 0.22f : 0.38f;
        input.thrust.z = me->throttle < wants - 0.02f ? 1.0f : me->throttle > wants + 0.02f ? -1.0f : 0.0f, input.boost = tour_ == 0 && glm::distance(at, kWay[0]) > 1200;
        return false;
    }
    if (approach_how_ == 3) {                                   // 3: to the first signal
        const auto far = std::ranges::find(journey_.signs, Sign::State::Far, &Sign::state), there = std::ranges::find(journey_.signs, Sign::State::There, &Sign::state);
        if (there != journey_.signs.end()) {
            const dvec3 off = journey_.system.places[there->place].place - me->place, to = glm::inverse(me->facing) * glm::normalize(off);
            input = {};
            input.turn = {static_cast<float>(std::clamp(to.y * 3, -0.6, 0.6)), static_cast<float>(std::clamp(-to.x * 3, -0.6, 0.6)), 0};
            input.thrust.z = glm::length(off) > 700 ? 1.0f : -1.0f, input.boost = glm::length(off) > 1500;
            if (glm::length(off) < 700 && me->throttle < 0.35f) input.thrust.z = 0;
            return false;
        }
        if (far != journey_.signs.end() && far == journey_.signs.begin() && journey_.drive.on_for > 1) journey_.drive.goal = far->place;
    }
    const dvec3 off = journey_.system.places[*journey_.drive.goal].place - me->place, to = glm::inverse(me->facing) * glm::normalize(off);
    input = {};
    if (journey_.ambush.state == Ambush::State::Pulls) {        // 1: he struggles, 2: he does nothing
        const dvec3 out = glm::inverse(me->facing) * journey_.ambush.pull.to;
        if (approach_how_ == 1) input.turn = {static_cast<float>(std::clamp(out.y * 3, -1.0, 1.0)), static_cast<float>(std::clamp(-out.x * 3, -1.0, 1.0)), 0};
        return false;
    }
    if (journey_.ambush.state == Ambush::State::Fight) return false;
    input.turn = {static_cast<float>(std::clamp(to.y * 3, -0.6, 0.6)), static_cast<float>(std::clamp(-to.x * 3, -0.6, 0.6)), 0};
    if (to.z > 0) input.turn.y = to.x > 0 ? -0.6f : 0.6f;
    input.thrust.z = 1;
    return journey_.drive.state == Drive::State::Off && glm::length(off) > 1e6 && -to.z > 0.999;
}

// What raiders in fast flight do to eyes and ears.
void SpaceScene::ambush_says(const FightView& view)
{
    const auto say = [&](const char* words) { says_ = words, says_for_ = 2.5f; };
    const vec3 at = local(last_place_), ahead = vec3(last_facing_ * dvec3(0, 0, -1));
    const auto quiet = [&] { sound_stop(sounds_, pull_sound_), pull_sound_ = {}; };
    for (const AmbushSays s : std::exchange(ambush_said_, {})) switch (s) {
        case AmbushSays::Nothing: break;
        case AmbushSays::Hunted: sound_play(sounds_, "hunted", {.own = true}, 0.55f); break;
        case AmbushSays::Pulls: pull_sound_ = sound_loop(sounds_, "pulled", {.own = true}, 0.7f), sound_play(sounds_, "hull", {.own = true}, 0.9f, 0.6f), camera_.shakes = 1, camera_.wider = 14; break;
        case AmbushSays::GotAway: say("got away"), quiet(), sound_play(sounds_, "got_away", {.own = true}, 0.9f), camera_.shakes = 0.7f, camera_.wider = 34; break;
        case AmbushSays::TornOut:
            // Now the ship turns over, and the eye is not strong enough to keep up with it.
            quiet(), sound_stop(sounds_, drive_sound_), sound_play(sounds_, "torn", {.own = true}, 1.0f);
            shown_.torn_out(*stage_, view, at, ahead), camera_.shakes = 1, camera_.wider = 46;
            break;
        case AmbushSays::DroppedOut: say("let go: here they come"), quiet(); break;
        case AmbushSays::Clear: say("clear"); break;
        case AmbushSays::Wreck: say("a wreck: fly to its middle"), sound_play(sounds_, "signal", {.own = true}, 0.4f, 0.7f); break;
        case AmbushSays::Call: say("\"...anybody? Please...\""), says_for_ = 4, sound_play(sounds_, "signal", {.own = true}, 0.6f); break;
        case AmbushSays::Trap: say("it was a trap"), sound_play(sounds_, "hunted", {.own = true}, 0.55f); break;
        case AmbushSays::Salvaged: say(has_racks(flown_kind(journey_.purse)) ? "missiles, flares and plates for the hull" : "flares and plates for the hull"), says_for_ = 4, sound_play(sounds_, "shield_back", {.own = true}, 0.8f); break;
        case AmbushSays::Thanks: say("\"Thank you. I owe you one.\""), says_for_ = 4, sound_play(sounds_, "signal", {.own = true}, 0.5f, 1.2f); break;
        case AmbushSays::TooLate: say("too late"); break;
        case AmbushSays::NestSees: say("they have seen you"), sound_play(sounds_, "hunted", {.own = true}, 0.55f); break;
        case AmbushSays::NestMore: say("more of them"), sound_play(sounds_, "hunted", {.own = true}, 0.4f); break;
        case AmbushSays::NestEmpty: say("the nest is empty"), says_for_ = 6; break;
        case AmbushSays::NestDark: say("their reactor is gone: the turrets are dead"), says_for_ = 5, sound_play(sounds_, "power_down", {.own = true}, 0.8f); break;
        case AmbushSays::NestCalls: say("they are calling for help"), says_for_ = 4, sound_play(sounds_, "hunted", {.own = true}, 0.5f); break;
        case AmbushSays::NestHelp: say("somebody has answered them"), says_for_ = 4; break;
        case AmbushSays::NestCut: say("their dish is gone: nobody will come"), says_for_ = 4, sound_play(sounds_, "signal", {.own = true}, 0.35f, 0.6f); break;
        case AmbushSays::LaneTakes: sound_play(sounds_, "drive_goes", {.own = true}, 0.8f), pull_sound_ = sound_loop(sounds_, "lane", {.own = true}, 0.1f), camera_.shakes = 0.25f; break;
        case AmbushSays::LaneEnds: say(journey_.system.places[journey_.main_goal].name.c_str()), quiet(), sound_play(sounds_, "drive_out", {.own = true}, 0.45f), camera_.shakes = 0.2f; break;
        case AmbushSays::LaneLeft: say("left the lane"), quiet(), sound_play(sounds_, "drive_out", {.own = true}, 0.8f), camera_.shakes = 0.8f; break;
        case AmbushSays::RaidCalls: say("raiders on a freighter: look for the mark"), says_for_ = 5, sound_play(sounds_, "hunted", {.own = true}, 0.5f); break;
        case AmbushSays::CorvetteThere: say("the corvette: its shield covers its turrets"), says_for_ = 5, sound_play(sounds_, "hunted", {.own = true}, 0.6f); break;
        case AmbushSays::CorvetteGone: say("the corvette is gone"), says_for_ = 6, sound_play(sounds_, "signal", {.own = true}, 0.5f, 1.2f); break;
        case AmbushSays::RaidPatrol: case AmbushSays::RaidLost: case AmbushSays::CorvetteHelp: break;
        case AmbushSays::CorvetteOspreys: say("the Watch's corvette is here"), says_for_ = 5, sound_play(sounds_, "signal", {.own = true}, 0.5f, 0.8f); break;
        case AmbushSays::RaidSaved: sound_play(sounds_, "signal", {.own = true}, 0.5f, 1.2f); break;
        case AmbushSays::TubeTakes: sound_play(sounds_, "drive_goes", {.own = true}, 0.5f, 1.25f), pull_sound_ = sound_loop(sounds_, "lane", {.own = true}, 0.3f), camera_.shakes = 0.3f, camera_.wider = 12; break;
        case AmbushSays::TubeLeft: quiet(), sound_play(sounds_, "drive_out", {.own = true}, 0.45f, 1.2f), camera_.shakes = 0.3f; break;
        case AmbushSays::LaneBroken:
            quiet(), sound_play(sounds_, "torn", {.own = true}, 1.0f), say("raiders have broken the lane"), says_for_ = 5;
            shown_.torn_out(*stage_, view, at, ahead), camera_.shakes = 1, camera_.wider = 46;
            break;
        }
    const Ambush& a = journey_.ambush;
    if (a.state != Ambush::State::Pulls && !journey_.ride.track && journey_.carried.tube < 0 && pull_sound_) quiet();
    if (pull_sound_ && a.state == Ambush::State::Pulls) sound_change(sounds_, pull_sound_, {.own = true}, 0.55f + 0.45f * static_cast<float>(1 - a.pull.balance), 0.85f + 0.55f * static_cast<float>(1 - a.pull.balance) + 0.25f * static_cast<float>(a.pull.jerk));
}

// Dish and reactor are easy to break and hard to find (Philipp, 2026-12-29: "I am having trouble finding the generator and coms station"). So both are marked, whatever stands before them. The way
// there everybody has to find himself: a trail of lights through the caves was "a little bit over the top".
void SpaceScene::tasks(HudFacts& f) const
{
    const Nest& n = journey_.nest;
    const Ship* me = world_find(fight_.world, fight_.player);
    if (const Ship* prey = me ? world_find(fight_.world, journey_.raid.ship) : nullptr) f.tasks.push_back({.name = journey_.raid.name, .note = std::format("hull {:.0f} %", 100 * prey->hull), .place = local(prey->place), .metres = glm::distance(prey->place, me->place)});
    if (!me || !fight_.grid.station || !n.there || (n.state != Nest::State::Alarm && n.state != Nest::State::Empty && (visit_ < 12 || visit_ > 21))) return;
    const auto marks = [&](const char* name, const dvec3& at, std::string note) { f.tasks.push_back({.name = name, .note = std::move(note), .place = local(at), .metres = glm::distance(at, me->place)}); };
    if (n.state == Nest::State::Empty) {                        // then there is only what they have taken
        if (const auto& den = journey_.system.places[*journey_.here].den) marks("stores", fight_.grid.station->place + fight_.grid.station->stands * den->stores, "");
        return;
    }
    if (const Ship* dish = world_find(fight_.world, n.dish)) marks("dish", dish->place + dish->facing * dvec3(0, 24, 0), n.call == Nest::Call::No ? std::format("they call for help in {:.0f} s", std::max(0.0, n.calls_after - n.since)) : n.call == Nest::Call::Sent ? "help is on its way" : "");
    if (const Ship* core = world_find(fight_.world, n.reactor)) marks("generator", core->place, "");
}

// The smaller stations around, the highway, and who it is that he looks at.
void SpaceScene::neighbours(HudFacts& f) const
{
    const Ship* me = world_find(fight_.world, fight_.player);
    const Traffic& t = journey_.traffic;
    if (!me || !t.life || journey_.here != t.place || f.fast || f.rides > 0) return;
    const dvec3 middle = journey_.system.places[t.place].place;
    // Whom his voice would reach just now: always to be seen, before he presses anything.
    if (const int post = journey_.hand.post; post >= 0 && journey_.hand.station && journey_.docking.state == Docking::State::None && journey_.contact.choices.empty() && journey_.carried.tube < 0) {
        const Post& p = t.life->posts[static_cast<size_t>(post)];
        f.station = {.on = true, .chosen = target_post_ == post, .name = p.name, .note = [&] { std::string is = post_is(p.kind); is[0] = static_cast<char>(is[0] - 32); return is; }(), .feels = static_cast<int>(feels(journey_.contact.standing[p.owner])), .place = local(station_at_place(static_cast<size_t>(post))), .metres = glm::distance(station_at_place(static_cast<size_t>(post)), me->place)};
    }
    const Highway& h = t.life->highway;
    const bool on = journey_.carried.tube >= 0 && h.there();
    f.carried = on;
    for (const Post& p : t.life->posts) {
        if (p.keeps_away <= 0 || (f.station.on && f.station.name == p.name)) continue;
        const dvec3 at = middle + p.at;
        const double metres = glm::distance(at, me->place);
        if (metres > 60000) continue;
        HudFacts::Neighbour n = {.name = p.name, .place = local(at), .metres = metres};
        if (on) {
            const Tube& tube = h.tubes[static_cast<size_t>(journey_.carried.tube)];
            const double left = std::fmod(tube_near(tube, p.at).along - journey_.carried.along + 2 * tube.length(), tube.length());
            n.seconds = static_cast<float>(left / (0.6 * kTubeFast));
        }
        n.wanted = std::ranges::any_of(journey_.purse.jobs, [&](const Job& job) { return job.count == 0 && job.kind != Job::Kind::Nest && job.kind != Job::Kind::Corvette && &t.life->posts[job.to] == &p; });
        if (p.kind != Post::Kind::Port || on || n.wanted) f.neighbours.push_back(std::move(n));      // the large one is a goal, and marked as that
    }
    if (!on)
        for (const Craft& c : t.life->craft) {
            if (c.beat < 0 || c.slot != 0) continue;
            const dvec3 at = middle + craft_at(*t.life, c, (static_cast<double>(fight_.world.step) - 2 + waits_ / kStep) * kStep).at;
            if (const double metres = glm::distance(at, me->place); metres < 5000) f.neighbours.push_back({.name = kOwnerNames[static_cast<size_t>(c.owner)], .place = local(at), .metres = metres, .patrol = true});
        }
    if (h.there() && !on && journey_.drive.state == Drive::State::Off) {
        TubeNear near[2] = {tube_near(h.tubes[0], me->place - middle), tube_near(h.tubes[1], me->place - middle)};
        const size_t which = near[0].away < near[1].away ? 0 : 1;
        // A little ahead of him, so that he comes in at a slant.
        if (const TubeNear& n = near[which]; n.away < 9000) f.highway = true, f.highway_at = local(middle + tube_at(h.tubes[which], n.along + std::min(0.7 * n.away, 1500.0))), f.highway_metres = n.away;
    }
}

// Where one looks for a station: Kestrel's harbour, not the middle of its wheel.
dvec3 SpaceScene::station_at_place(size_t post) const
{
    const Traffic& t = journey_.traffic;
    const Post& p = t.life->posts[post];
    if (p.kind == Post::Kind::Port)
        for (const SmallStation& h : journey_.system.posts) if (h.kind == "harbour" && h.near == t.place) return h.place + h.looks * 300.0;
    return journey_.system.places[t.place].place + p.at;
}

// The station that he means: the one he has chosen; else the one closest to where he looks, and close by it need not even be before him. -1: none can hear him. beside: degrees from his nose.
int SpaceScene::station_before(const Ship* me, double* beside) const
{
    const Traffic& t = journey_.traffic;
    if (!me || !t.life || journey_.here != t.place) return -1;
    int best = -1;
    double least = 1e300;
    for (size_t i = 0; i < t.life->posts.size(); ++i) {
        if (t.life->posts[i].keeps_away <= 0) continue;
        const dvec3 off = station_at_place(i) - me->place;
        const double away = glm::length(off), angle = glm::degrees(std::acos(std::clamp(glm::dot(off / std::max(away, 1.0), nose_of(*me)), -1.0, 1.0)));
        // A large thing close by fills half of the view: whoever looks at its edge means it as well.
        const double off_it = std::max(0.0, angle - glm::degrees(std::atan2(t.life->posts[i].keeps_away * 0.6, away)));
        if (away > kStationHears || (off_it > 50 && away > 3500)) continue;
        const double cost = static_cast<int>(i) == target_post_ ? -1 : off_it + 1.2 * away / 1000;
        if (cost < least) {
            least = cost, best = static_cast<int>(i);
            if (beside) *beside = off_it;
        }
    }
    return best;
}

// The workshop, for the ears: the lift, each hatch that begins to move, something heavy that is put into it, and a sale.
void SpaceScene::shop_sounds()
{
    const Workshop& w = journey_.workshop;
    const auto plays = [&](const char* name, float loud, float pitch) { sound_play(sounds_, name, {.own = true}, loud, pitch); };
    if (const Docking::State was = std::exchange(docking_was_, journey_.docking.state); was != docking_was_) {
        if (docking_was_ == Docking::State::CastsOff) plays("servo", 0.5f, 0.45f), plays("hull", 0.22f, 0.5f), log_info("the ship casts off");
        if (docking_was_ == Docking::State::None && holds_ship(was)) log_info("the ship is out of its berth");
    }
    if (const bool rests = journey_.docking.state == Docking::State::Docked; std::exchange(berthed_, rests) != rests && rests) log_info("in a berth at {}", journey_.traffic.life->posts[journey_.docking.post].name);
    if (w.state != shop_heard_.state) {
        log_info("workshop: {}", w.state == Workshop::State::Sinks ? "down" : w.state == Workshop::State::There ? "there" : w.state == Workshop::State::Rises ? "up" : "left");
        if (w.state == Workshop::State::Sinks || w.state == Workshop::State::Rises) plays("servo", 0.5f, 0.45f);
        if (w.state == Workshop::State::Sinks) plays("kick", 0.18f, 0.55f);
    }
    if (w.state == Workshop::State::There && w.since >= kComesDown && shop_heard_.since < kComesDown) log_info("workshop: on its supports"), plays("hull", 0.22f, 0.6f);
    if (const Desk& d = journey_.desk; journey_.docking.state == Docking::State::Docked && std::exchange(card_heard_, d.home ? d.card : -1) != (d.home ? d.card : -1)) log_info("station: {} {}", d.home ? "before" : "in", kPages[static_cast<size_t>(d.home ? kCards[d.card] : d.page)]);
    if (in_workshop(w) && w.bay != shop_heard_.bay && w.bay < kBays) log_info("workshop: looks at {}", kBayNames[w.bay]);
    if (in_workshop(w) && w.bay != shop_heard_.bay && w.bay == kBays) log_info("workshop: asks which room");
    for (size_t k = 0; k < w.out.size(); ++k) {
        const float by = w.out[k] - shop_heard_.out[k];
        const int way = by > 0 ? 1 : by < 0 ? -1 : 0;
        if (way != 0 && way != shop_moves_[k]) plays("servo", 0.42f, way > 0 ? 1.0f : 1.18f);
        shop_moves_[k] = way;
    }
    if (in_workshop(w) && in_workshop(shop_heard_) && w.shown != shop_heard_.shown) {
        plays("hull", 0.2f, 0.8f);
        Arms now = w.shown, before = shop_heard_.shown;
        for (size_t k = 0; k < 3; ++k) if (arm_in(now, k) != arm_in(before, k)) log_info("workshop: the hatch holds {}", kArmsForSale[k][arm_in(now, k)].name);
    }
    if (w.said > shop_heard_.said) log_info("workshop: says {}, {}", w.good ? "yes" : "no", w.says), w.good ? plays("shield_back", 0.4f, 1.2f) : plays("lock", 0.3f, 0.6f);
    shop_heard_ = w;
}

// What they say: words for the eyes, and a voice for the ears that is made at that moment, in a few milliseconds.
void SpaceScene::radio(const std::vector<Event>& events, float dt)
{
    shop_sounds();
    radio_.since += static_cast<double>(dt);
    // More than one thing may have been said in the steps of this picture; the last one stays in `said`.
    Journey& j = journey_;
    const AmbushSays now = std::exchange(j.said, ambush_said_.empty() ? AmbushSays::Nothing : ambush_said_.back());
    if (const size_t seen = j.contact.seen.size(); seen != holds_seen_) {
        if (seen > holds_seen_) sound_play(sounds_, "signal", {.own = true}, 0.35f, 1.4f);
        holds_seen_ = seen;
    }
    if (has_night(j.night)) {
        j.said = now;
        if (const std::optional<Said> said = night_says(night_radio_, j.night, fight_.world, static_cast<double>(dt)); said && black_ < 0.9f) speaks(*said);
        return;
    }
    // Whoever speaks to him himself goes before all others.
    if (const std::optional<Reply> reply = std::exchange(j.contact.reply, {})) {
        j.said = now;
        const Said to_him = {.who = reply->who, .words = reply->words, .voice = static_cast<uint32_t>(std::hash<std::string>{}(reply->who)) | 1u, .civil = true};
        radio_.chatter.talks_for = chatter_lasts(to_him.words), radio_.chatter.quiet_for = 0, radio_.chatter.weight = 3;
        return speaks(to_him);
    }
    std::optional<Said> said = chatter_hears(radio_.chatter, j, events, static_cast<double>(dt));
    j.said = now;
    // While he talks to somebody nobody else fills the air with his berth.
    if (said && !(said->quiet && !j.contact.choices.empty())) speaks(*said);
}

void SpaceScene::speaks(const Said& said)
{
    sound_stop(sounds_, radio_.sound);
    if (said.quiet) return void((radio_.said = said, radio_.loud.clear(), radio_.since = 0, radio_.lasts = 0));
    std::vector<float> voice = voice_gibberish(said.words, {.which = said.voice, .cut = said.cut});
    radio_.said = said, radio_.loud = voice_envelope(voice, 30), radio_.since = 0, radio_.lasts = static_cast<double>(voice.size()) / kVoiceRate;
    radio_.sound = sound_say(sounds_, std::move(voice), kVoiceRate, {.own = true}, 0.34f);
}

void SpaceScene::goals_seen(HudFacts& f) const
{
    const Drive& d = journey_.drive;
    const Ambush& a = journey_.ambush;
    f.caught = a.state == Ambush::State::Hunted ? HudFacts::Caught::Hunted : a.state == Ambush::State::Pulls ? HudFacts::Caught::Pulls : HudFacts::Caught::No;
    constexpr const char* kRanks[] = {"NOVICES", "VETERANS", "ACES"};
    f.rank = kRanks[static_cast<size_t>(a.rank)], f.raiders = a.raiders, f.behind = static_cast<float>(a.behind), f.way_out = vec3(a.pull.to);
    f.balance = static_cast<float>(a.pull.balance), f.held = static_cast<float>(a.pull.held), f.jerk = static_cast<float>(a.pull.jerk);
    f.dead = static_cast<float>(1 - tumble_answers(a.tumble)), f.drive_out = static_cast<float>(journey_.drive.out_for);
    f.cruise = d.cruise, f.fast = d.state == Drive::State::On, f.loads = d.state == Drive::State::Loads ? static_cast<float>(d.loaded / kDriveLoads) : 0.0f;
    f.charged = f.fast ? static_cast<float>(d.charged) : 0.0f;
    f.says = says_, f.says_share = says_for_ / 2.5f;
    const Ship* me = world_find(fight_.world, fight_.player);
    if (me) f.nose = vec3(nose_of(*me));
    if (journey_.ride.track) f.rides = static_cast<float>(kLaneTakes - journey_.ride.since);
    for (size_t i = 0; i < journey_.system.lanes.size() && !f.fast && f.rides <= 0; ++i)
        for (const bool back : {false, true}) {
            const Track t = track_of(journey_.system, i, back);
            const dvec3 off = t.begin - seen_.place;
            if (glm::length(off) < 40000) f.gates.push_back({.name = "lane to " + journey_.system.places[t.to].name, .towards = vec3(glm::normalize(off)), .metres = glm::length(off), .to_goal = d.goal == t.to});
        }
    if (journey_.node && !f.fast && f.rides <= 0) {
        const dvec3 off = journey_.node->begin - seen_.place;
        f.gates.push_back({.name = "lane to " + journey_.system.places[journey_.node->to].name, .towards = vec3(glm::normalize(off)), .metres = glm::length(off), .to_goal = true, .back_in = true, .dark = fight_enemies(fight_) > 0});
    }
    const std::optional<size_t> at = me ? flies_at(*me, journey_.system) : std::nullopt;
    for (size_t i = 0; i < journey_.system.places.size(); ++i) {
        const Place& p = journey_.system.places[i];
        const auto sign = std::ranges::find(journey_.signs, i, &Sign::place);
        if (p.gone || (i >= journey_.fixed && (sign == journey_.signs.end() || sign->state == Sign::State::Done))) continue;
        if (const double room = me && p.held ? kNoDriveWithin - glm::distance(p.place, me->place) : 0; room > 0) f.beside = p.name, f.clear_in = static_cast<float>(room);
        const dvec3 off = p.place - seen_.place;
        const double metres = glm::length(off);
        const bool chosen = d.goal == i;
        f.goals.push_back({.name = p.name, .what = i < journey_.fixed ? p.raiders ? std::string("raiders' nest") : std::format("{} at {}", p.file == "kestrel" ? "station" : p.file, journey_.system.bodies[p.body].name) : sign->kind == Sign::Kind::Corvette ? "raider corvette" : metres > kSignKnown ? "nobody knows" : sign->kind == Sign::Kind::Wreck ? "wreck" : "distress call", .towards = vec3(off / metres), .metres = metres, .seconds = metres > 2 * kLetsGo ? static_cast<float>(f.fast ? std::log(metres / kLetsGo) / kShare : drive_time(metres)) : 0.0f, .chosen = chosen, .in_the_way = chosen && in_the_way(journey_.system, camera_.place, p.place, 1.02).has_value(),
                           .danger = chosen ? danger_of_way(journey_) : 0, .danger_word = kDangerWords[chosen ? danger_of_way(journey_) : 0], .signal = i >= journey_.fixed, .looked_at = at == i, .take = i >= journey_.fixed && sign->state == Sign::State::There && sign->kind == Sign::Kind::Wreck});
    }
}

// book-begin: drive
// Esc is the way back wherever he lies in a berth, and out of a training fight. Before the cards of the station there is nothing behind him: then it takes two of them to close the game.
bool SpaceScene::goes_back()
{
    const bool docked = journey_.docking.state == Docking::State::Docked;
    if (!practises(journey_) && !docked) return false;
    if (docked && !in_workshop(journey_.workshop) && journey_.desk.home) return std::exchange(quits_, 4.0) <= 0;
    return back_ = true;
}

SceneView SpaceScene::drive(const Controls& controls, float dt)
{
    quits_ -= static_cast<double>(dt);
    Tuning fresh = tuning_;
    if (tuning_follow(tuning_file_, fresh)) tuning_ = fresh, fight_.tuning = fresh, log_info("other numbers for the game");
    if (rounds_ == 0 || again_) begin();    // the places for things exist since the first `resize`
    if (controls.pressed.test('V')) {
        if (const Ship* mine = world_find(fight_.world, fight_.player); mine && mine->kind == ShipKind::Lancer) says_ = "this ship has no cockpit yet", says_for_ = 2.5f;
        else first_person_ = !first_person_, fresh_ = true;
    }
    if (controls.pressed.test('P')) paused_ = !paused_;
    if (controls.pressed.test('J')) pressed_drive_ = true;
    if (controls.pressed.test('K')) keys_shown_ = !keys_shown_;
    if (controls.pressed.test('F')) weapons_out_ = !weapons_out_;
    if (controls.pressed.test('M')) {       // how all displays look
        look_use(look_next(look().kind));
        settings_.keep("style", std::to_string(static_cast<int>(look().kind)));
        says_ = std::string("Displays: ") + look().name, says_for_ = 2.5f;
        log_info("{}", says_);
    }
    if (controls.pressed.test('L')) {       // how many lines are drawn before they are enlarged: his eyes decide, on his own screen, in the middle of a flight
        constexpr const char* kSays[] = {"Sharpness: automatic", "Sharpness: full, slow", "Sharpness: high", "Sharpness: medium", "Sharpness: low, fastest"};
        picks_lines(static_cast<Lines>((static_cast<size_t>(picks_) + 1) % static_cast<size_t>(Lines::kCount)));
        says_ = kSays[static_cast<size_t>(picks_)], says_for_ = 3;
        log_info("{}", says_);
    }
    if (controls.pressed.test('U')) takes_set(set_ + 1);
    choose_part(controls.pressed.test('N'));
    if (hurts_ > 0 && world_find(fight_.world, fight_.player) && world_find(fight_.world, target_)) {
        hurts_ = 0;
        Ship &me = *world_find(fight_.world, fight_.player), &it = *world_find(fight_.world, target_);
        me.parts[1] = 0, me.parts[5] = 0.3f, me.parts[4] = 0.7f, me.parts[7] = 0, me.hull = 0.5f, it.parts[0] = 0, it.parts[2] = 0.4f, it.shield = 0, it.hull = 0.7f, part_ = 1, parts_of_ = target_;
    }
    {   // Whom he talks to and looks at: the ship before him, or else the station that is nearest to his nose.
        ContactHand& hand = journey_.hand;
        if (const Ship* me = contact_ > 0 ? world_find(fight_.world, fight_.player) : nullptr; me && !target_) {
            double least = kScanWithin;
            for (const Ship& s : fight_.world.ships) if (const double away = glm::distance(s.place, me->place); s.side == kNobodys && away < least) least = away, target_ = s.id;
        }
        hand.target = target_, hand.scans = controls.held.test('X') || contact_ == 2;
        // On the screen of a station: the pointer when it is moved, keys otherwise.
        if (shop_ >= 0 && workshop_here(journey_) && journey_.docking.since > 1) {
            const Workshop& w = journey_.workshop;
            WorkshopHand& does = journey_.workshop_hand;
            if (w.state == Workshop::State::Away) does.opens = true;
            else if (w.state == Workshop::State::There && w.since > kComesDown) {
                const int bay = shop_ / 10, row = shop_ % 10;
                if (shop_ == 107) shop_ = -1;
                else if (shop_ == 100) does.leaves = true, shop_ = -1;
                else if (w.bay != bay) does.bay = bay;
                else if (row > 0 && !w.inside) does.enters = true;
                else does.offer = row > 0 ? (practice_ > 0 ? practice_ : row) - 1 : -1, does.backs = row == 0 && w.inside && room_of(bay) == ShopRoom::Fit, shop_ = -1;
            }
        }
        if (const Workshop& w = journey_.workshop; practice_ > 0 && shop_ < 0 && w.inside && w.bay == static_cast<int>(Bay::Practice) && w.offer == practice_ - 1) practice_ = 0, journey_.workshop_hand.takes = true;
        if (const bool now = practises(journey_); now != std::exchange(practised_, now)) {
            log_info("practice: {}", now ? "begins" : "over");
            if (now && bot_) fight_joins(fight_, fight_.player, 0.8f, 0);
            target_ = 0;
            if (now) weapons_out_ = true;                   // they shoot at once
        }
        if (WorkshopHand& shop = journey_.workshop_hand; in_workshop(journey_.workshop)) {
            const auto pressed = [&](int key) { return controls.pressed.test(static_cast<size_t>(key)); };
            const ShopAt at = shop_at(facts_.shop, hud_size_, hud_size_ * 0.5f + glm::vec2(controls.pointer.x, -controls.pointer.y) * hud_size_.y * 0.5f);
            const bool clicked = controls.buttons[0] && !desk_clicked_;
            const bool cards = room_of(journey_.workshop.bay) == ShopRoom::Home, left = pressed('A') || pressed(Controls::Left), right = pressed('D') || pressed(Controls::Right);
            shop.moves += static_cast<int>(pressed('S') || pressed(Controls::Down) || (cards && right)) - static_cast<int>(pressed('W') || pressed(Controls::Up) || (cards && left));
            // Enter: into the list of this part, and there it buys.
            const bool looks = room_of(journey_.workshop.bay) == ShopRoom::Fit && !journey_.workshop.inside;
            shop.enters |= (!cards && right) || (looks && pressed(Controls::Enter)), shop.takes |= !looks && pressed(Controls::Enter);
            shop.turns |= pressed('E') || (clicked && at.turns);
            if (clicked && at.card >= 0) shop.card = at.card;
            shop.backs |= std::exchange(back_, false) || (!cards && left) || (clicked && at.back), shop.leaves |= pressed('H');
            if (clicked && at.bay >= 0) shop.bay = at.bay;
            if (clicked && at.offer >= 0) shop.offer = at.offer;
            shop.takes |= clicked && at.takes;
        } else if (DeskHand& desk = journey_.desk_hand; journey_.docking.state == Docking::State::Docked) {
            const auto pressed = [&](int key) { return controls.pressed.test(static_cast<size_t>(key)); };
            const DeskAt at = desk_at(facts_.desk, hud_size_, hud_size_ * 0.5f + glm::vec2(controls.pointer.x, -controls.pointer.y) * hud_size_.y * 0.5f);
            const bool moved = glm::distance(controls.pointer, desk_pointer_) > 0.004f, clicked = controls.buttons[0] && !desk_clicked_;
            const bool home = journey_.desk.home, left = pressed('A') || pressed(Controls::Left), right = pressed('D') || pressed(Controls::Right);
            for (int i = 0; i < static_cast<int>(std::size(kCards)); ++i) if (pressed('1' + i)) desk.card = i;
            if (pressed('W') || pressed(Controls::Up)) --desk.moves;
            if (pressed('S') || pressed(Controls::Down)) ++desk.moves;
            if (home) desk.moves += static_cast<int>(right) - static_cast<int>(left);
            else if (journey_.desk.page == Desk::Page::Market) {        // fewer, more; whoever holds the key gets there in steps
                const bool less = controls.held.test('A') || controls.held.test(Controls::Left), more = controls.held.test('D') || controls.held.test(Controls::Right);
                held_amount_ = less != more ? held_amount_ + std::min(dt, 0.1f) : 0;
                desk.amount += static_cast<int>(right) - static_cast<int>(left);
                for (; held_amount_ > 0.45f; held_amount_ -= 0.06f) desk.amount += more ? 1 : -1;
            } else if (left || right) desk.does = right ? 1 : -1;
            desk.backs |= std::exchange(back_, false) || (clicked && at.back);
            if (pressed(Controls::Enter)) desk.does = 2;
            if (clicked && at.row >= 0) desk.row = at.row;         // not already when it passes over one: on the way to the buttons it passes over many
            if (clicked && at.card >= 0) desk.card = at.card;
            if (clicked && at.button != 0) desk.does = at.button;
            if (clicked && at.tonnes > 0) desk.tonnes = at.tonnes;
            if (clicked) desk.amount += at.amount;
            desk.all |= controls.held.test(Controls::Shift);
            if (moved) desk_pointer_ = controls.pointer;
        }
        desk_clicked_ = controls.buttons[0];
        hand.hails |= controls.pressed.test('H') || std::exchange(back_, false) || (contact_ == 1 && target_ && std::exchange(contact_, 0));
        for (int i = 1; i <= 4; ++i) if (controls.pressed.test(static_cast<size_t>('0' + i))) hand.answer = i;
        if (desk_page_ >= 0 && journey_.docking.state == Docking::State::Docked && journey_.docking.since > 1) journey_.desk_hand = {.page = desk_page_ % 10, .row = 0, .does = desk_page_ > 9 ? 2 : 0}, desk_page_ = -1;          // 12: and Enter is pressed there
        if (owed_ && journey_.traffic.life) owed_ = false, journey_.purse.jobs.push_back({.kind = Job::Kind::Corvette, .pay = 9000, .until = journey_.traffic.life->now + 5000, .done = 1, .who = "Rook Control", .text = "The raiders' corvette"});
        if (dock_ > 0 && fight_.world.step > 30 && fight_.world.step % 40 < 3) {       // for looking at it, without a hand
            const Docking::State s = journey_.docking.state;
            if (s == Docking::State::None && journey_.contact.choices.empty()) hand.post = 0, target_ = hand.target = 0, hand.hails = true;
            else if (s == Docking::State::None || (s == Docking::State::ByHand && dock_ > 1)) hand.answer = 1;
            else dock_ = 0;
        }
        if (!hand.hails || dock_ == 0) hand.post = station_before(world_find(fight_.world, fight_.player));
        // A ship that he has chosen goes first, unless he looks at a station and that ship is somewhere else, or he has chosen the station.
        {
            const Ship *me = world_find(fight_.world, fight_.player), *it = world_find(fight_.world, target_);
            const bool ship = me && it && it->side == kNobodys;
            const double turned = ship ? glm::degrees(std::acos(std::clamp(glm::dot(glm::normalize(it->place - me->place), nose_of(*me)), -1.0, 1.0))) : 180;
            double beside = 180;
            hand.station = hand.post >= 0 && (!ship || target_post_ >= 0 || (station_before(me, &beside) >= 0 && beside < 8 && turned > 20));
        }
    }
    if (controls.pressed.test('G')) journey_.drive.goal = next_goal(journey_, goal_for_ > 0), goal_for_ = 2.5f;
    goal_for_ = std::max(0.0f, goal_for_ - dt), set_new_ = std::max(0.0f, set_new_ - dt);
    if (controls.pressed.test(Controls::Enter) && fight_.state != Fight::State::Runs && since_begin_ > 1) begin();
    const float passed = paused_ ? 0.0f : std::min(dt, 0.1f);      // after a pause of the program the fight goes on where it was
    since_begin_ += passed;

    // The pointer lies in the picture of the last frame.
    const Ship* me = world_find(fight_.world, fight_.player);
    ShipInput input;
    if (me) {
        // Of all that he fires just now, whatever shines decides: it meets whoever is there now. What throws something has to aim ahead.
        const Aimed aimed = aim_from_pointer(fight_.world, *me, camera_, controls.pointer, target_, aims_ahead(*me, controls), fight_.tuning, part_);
        input = input_from(controls, aimed.aim);
        if (point_ != 0) input.aim = within_cone({point_ * std::tan(glm::radians(camera_.fov_y / 2)), 0, -1}, kAimCone);
        // The digits answer whoever talks to him; otherwise they shift the power.
        int digit = 0;
        for (int i = 1; i <= 4; ++i) if (controls.held.test(static_cast<size_t>('0' + i))) digit = i;
        digit_answers_ = digit != 0 && (digit_answers_ || !journey_.contact.choices.empty() || journey_.docking.state == Docking::State::Docked);     // until it is let go: an answer may end the talk
        if (!digit_answers_) input.power = static_cast<uint8_t>(digit);
        if (power_said_ != 0) input.power = static_cast<uint8_t>(power_said_);
        if (burst_said_ != 0) input.burst = true, input.thrust = burst_said_ == 2 ? vec3(1, 0, 0) : burst_said_ == 3 ? vec3(-1, 0, 0) : input.thrust;
        input.first |= trigger_ == 1, input.second |= trigger_ == 2, input.armed |= trigger_ > 0, input.ability |= trigger_ == 3;       // 3: what the key B does
        input.set = static_cast<uint8_t>(set_);
        if (trigger_ > 0 && close_ > 0) input.aim = within_cone({0.42f * std::sin(3.14159265f * since_begin_ + 3.14159265f), 0, -1}, kAimCone);      // from one side to the other, to see them turn
        weapons_out_ |= input.armed;
        if (weapons_held(journey_)) {
            if (controls.pressed.test('F')) says_ = "weapons stay in for now", says_for_ = 2.5f;
            weapons_out_ = false;
        }
        input.armed = weapons_out_;
        helped_ = aimed.at;
    }

    night_goes_on();
    if (!has_night(journey_.night)) wakes_up();
    skips_ = has_night(journey_.night) && controls.held.test(Controls::Enter) ? skips_ + passed : 0;
    if (skips_ > 1.5f) journey_.night.ends = true, skips_ = 0;
    const bool waits_for_giants = has_night(journey_.night) && loader_.how_far(giants()) == PlaceDoor::Far::Comes;
    if (waits_for_giants || !berth_.empty()) waits_ = 0, black_ = 1;
    else if (has_night(journey_.night) && journey_.night.beat == Night::Beat::Black) black_ = std::min(1.0f, black_ + passed / 2.5f);
    else black_ = std::max(0.0f, black_ - passed / 1.6f);
    std::vector<Event> events;
    bool stepped = false;
    const bool first = input.first, second = input.second;
    for (waits_ += waits_for_giants || !berth_.empty() ? 0.0 : static_cast<double>(passed); waits_ >= kStep; waits_ -= kStep) {
        if (wants_arms_) {
            if (fixed_) for (GunFit& g : wants_arms_->guns) g.fixed = true;
            journey_.purse.arms = *wants_arms_, wants_arms_.reset();
            if (Ship* mine = world_find(fight_.world, fight_.player)) mine->arms = journey_.purse.arms, mine->missiles = missiles_full(fight_.tuning, *mine, journey_.purse.racks);
        }
        if (wants_parts_) {
            Outfit has = outfit_of(journey_.purse);
            has.steps = *wants_parts_, wants_parts_.reset(), outfit_put(journey_.purse, has);
        }
        if (const Ship* mine = world_find(fight_.world, fight_.player); mine && mine->kind == ShipKind::Lancer) input.first = first, input.second = second, loads_first(*mine, input);
        before_ = fight_.world;
        if (arena_ || (visit_ > 0 && visit_ < 12)) fight_step(fight_, input, events);
        else {
            bool pressed = std::exchange(pressed_drive_, false);
            journey_.holds_drive = controls.held.test('J') || (approach_ && approach_how_ != 6);
            if (approach_) pressed = autopilot(input);
            fight_.mark = target_;
        drive_says(journey_step(journey_, input, pressed, events));
            if (journey_.said != AmbushSays::Nothing) ambush_said_.push_back(journey_.said);
        }
        stepped = true;
    }
    // --set bursts=2: something explodes every two seconds, 230 metres ahead; for looking at that.
    if (bursts_ > 0 && std::floor(since_begin_ / bursts_) != std::floor((since_begin_ - passed) / bursts_)) {
        const dvec3 at = last_place_ + last_facing_ * dvec3(14, 14, -230);
        events.push_back({.what = Event::What::Explosion, .from = at, .at = at, .strength = 18}), stepped = true;
    }
    hit_ = std::max(0.0f, hit_ - passed / 0.18f), power_new_ = std::max(0.0f, power_new_ - passed);
    if (controls.pressed.test(Controls::Ctrl) && !arena_ && burst_forbidden(journey_)) says_ = "no burst this close to a station", says_for_ = 2.0f;
    if (const int how = std::exchange(ends_, 0); how > 0) {
        for (const Ship& s : std::vector<Ship>(fight_.world.ships)) if (s.side == kTheirs && flies(s.kind) && !capital(s.kind)) ship_ends(fight_.world, s, static_cast<Ends>(how - 1), fight_.tuning, events), std::erase_if(fight_.world.ships, [&](const Ship& o) { return o.id == s.id; });
        stepped = true;
    }
    for (const Event& e : events) {
        if (e.what == Event::What::PowerShifts && e.ship == fight_.player) power_new_ = 1.6f, power_to_ = static_cast<int>(e.strength);
        if (e.what == Event::What::AbilityUsed && e.ship == fight_.player) {
            const Ship* mine = world_find(fight_.world, fight_.player);
            const bool goes = e.strength > 0, dark = mine && ability_of(mine->kind) == Ability::Dark, plates = mine && ability_of(mine->kind) == Ability::ThickBow, dives = mine && ability_of(mine->kind) == Ability::Dive, throws = mine && ability_of(mine->kind) == Ability::Splinters, kicks = mine && ability_of(mine->kind) == Ability::Kick;
            sound_play(sounds_, goes ? dark ? "power_down" : throws ? "explosion" : plates ? "plates" : dives || kicks ? "burst" : "kick" : "lock", {.own = true}, goes ? 0.55f : 0.16f, goes ? dark ? 0.8f : plates ? 1.0f : kicks ? 0.75f : 1.6f : 0.7f);
            if (goes) log_info("after {:.1f} s: {}", since_begin_, dark ? "gone dark" : plates ? "the bow is shut" : dives ? "a dive" : throws ? "splinters" : kicks ? "a kick" : "a snap turn"), went_dark_ = dark;
            else if (throws && !ability_paid(*mine, fight_.tuning)) says_ = "splinters: not enough energy", says_for_ = 2.0f;
        }
        if (e.what == Event::What::Burst && e.ship == fight_.player) {
            const auto says = static_cast<BurstSays>(static_cast<int>(e.strength));
            if (says != BurstSays::Goes) says_ = says == BurstSays::Blocked ? "burst: something is in the way" : says == BurstSays::Empty ? "burst: nothing is stored yet" : says == BurstSays::Steady ? "no burst while the gun fires or the bow is shut" : "burst: no power", says_for_ = 2.0f;
        }
        if ((e.what == Event::What::HitShield || e.what == Event::What::HitHull) && e.other == fight_.player) hit_ = 1;
        if (e.what == Event::What::PartOut || e.what == Event::What::PartBack)
            if (const Ship* ship = world_find(fight_.world, e.ship); ship && (e.ship == fight_.player || e.other == fight_.player)) {
                const std::string name = part_name(fight_.tuning.hulls.parts[static_cast<size_t>(ship->kind)], static_cast<size_t>(e.strength));
                const bool out = e.what == Event::What::PartOut, own = e.ship == fight_.player;
                says_ = (own ? "" : "their ") + name + (out ? " out" : " works again"), says_for_ = own ? 4.0f : 2.5f;
                if (own) sound_play(sounds_, out ? "power_down" : "shield_back", {.own = true}, out ? 0.5f : 0.4f, out ? 1.4f : 1.2f);
                log_info("after {:.1f} s: {}", since_begin_, says_);
            }
        if (e.what == Event::What::WeaponsLock && e.ship == fight_.player) log_info("after {:.1f} s: weapons {}", since_begin_, e.strength > 0 ? "out" : "in");
        if (e.what == Event::What::ShipGone) log_info("after {:.1f} s: a ship is gone, {}", since_begin_, e.ship == fight_.player ? "the player's" : "somebody else's");
    }
    if (const Ship* mine = world_find(fight_.world, fight_.player); went_dark_ && mine && !hidden(*mine)) went_dark_ = false, sound_play(sounds_, "shield_back", {.own = true}, 0.5f, 1.1f);
    if (fight_.state != told_) {
        told_ = fight_.state;
        if (told_ != Fight::State::Runs) log_info("{} after {:.0f} s", told_ == Fight::State::Won ? "won" : "lost", since_begin_);
    }
    const double part = waits_ / kStep;
    things_come_and_go();

    // Where the ship is in this picture, between the last two steps, and the camera behind it.
    const dvec3 place_before = last_place_;
    me = world_find(fight_.world, fight_.player);
    bool boosts = false, tumbles = false;
    if (me) {
        const Ship* old = world_find(before_, fight_.player);
        last_place_ = old ? glm::mix(old->place, me->place, part) : me->place;
        last_facing_ = old ? glm::normalize(glm::slerp(old->facing, me->facing, part)) : me->facing;
        boosts = me->boosts;
    } else if (const auto of_his = [&](const Wreck& w) { return w.of == fight_.player && w.leads && w.fuse > 0; }; std::ranges::any_of(fight_.world.wrecks, of_his)) {
        const Wreck& w = *std::ranges::find_if(fight_.world.wrecks, of_his);            // he is lost: the eye stays with what is left of his ship until it bursts
        last_place_ = w.place - w.speed * (kStep * (1 - part)), tumbles = true;
    }
    SceneView view;
    const bool carried = journey_.carried.tube >= 0;
    const bool rides = journey_.ride.track.has_value(), fast = journey_.drive.state == Drive::State::On || rides;
    if (fast && !journey_.here) {
        // Nothing is near but one's own ship and whoever flies beside it: the middle of the picture goes along with them, and to the picture they rest.
        origin_ += last_place_ - place_before;
    } else if (glm::distance(last_place_, origin_) > kShiftAfter) {
        const dvec3 origin = glm::round(last_place_);
        view.shifted = vec3(origin_ - origin);
        origin_ = origin;
        stage_->shift(view.shifted);
        sound_shift(sounds_, view.shifted);
    }
    camera_.loose = static_cast<float>(1 - tumble_answers(journey_.ambush.tumble));
    if (me && me->kick > 0) camera_.wider = std::max(camera_.wider, (me->burst_to != vec3(0) ? 9.0f : 30.0f) * std::min(1.0f, me->kick / 1600));       // with the speed, not before it
    if (me && passed > 0) {                             // what he feels: jumps of the drive and of the lanes are no push
        const dvec3 push = glm::inverse(last_facing_) * (me->speed - std::exchange(felt_speed_, me->speed)) / static_cast<double>(passed);
        camera_.felt = glm::length(push) < 400 ? push : dvec3(0);
    }
    if (me && std::exchange(camera_kind_, me->kind) != me->kind) camera_for(camera_, me->kind), fresh_ = true;
    if (std::exchange(fresh_, false)) chase_begin(camera_, last_place_, last_facing_, first_person_ && me), view.cut = true;
    else if (me || tumbles) chase_step(camera_, last_place_, last_facing_, boosts, first_person_ && me, passed, &fight_.grid);
    if (look_held_ != glm::vec2(0)) look_.turned = glm::radians(glm::dvec2(look_held_));
    else look_step(look_, journey_.docking.state == Docking::State::Docked ? Controls{} : controls, first_person_, dt);
    seen_ = looked_around(camera_, look_, last_place_, first_person_, &fight_.grid);
    if (const Workshop& w = journey_.workshop; me && (w.state == Workshop::State::There || w.state == Workshop::State::Rises)) {
        if (!in_hall_) shop_eye_ = {}, view.cut = true;
        in_hall_ = true;
        if (std::exchange(stood_, w.ship) != w.ship) shop_eye_.fresh = view.cut = true;       // another ship stands there
        workshop_eye_step(shop_eye_, w, passed);
        const WorkshopLook looks = workshop_eye(shop_eye_);
        const dvec3 stands = last_place_ - dvec3(0, kBelow + workshop_place(w, {0, 1, 0}).y, 0), from = stands + last_facing_ * dvec3(looks.from), to = stands + last_facing_ * dvec3(looks.to);      // the hall does not move with the ship
        seen_.place = from, seen_.facing = glm::quatLookAt(glm::normalize(to - from), dvec3(0, 1, 0)), seen_.fov_y = looks.fov;
    } else if (std::exchange(in_hall_, false)) view.cut = true;
    // The quay, from the hall when he looks at ships there, and when his corvette lies at it: slowly round it, from outside.
    const SmallStation* const quay = journey_.traffic.life ? quay_of(journey_.system, journey_.traffic.place) : nullptr;
    const bool from_hall = journey_.workshop.state == Workshop::State::There && journey_.workshop.bay == static_cast<int>(Bay::Ships) && ship_in_row(journey_.purse, journey_.workshop.offer) == kOwnShips && journey_.workshop.since > kComesDown;
    const bool at_quay = me && quay && (from_hall || (journey_.docking.state == Docking::State::Docked && journey_.docking.dock == Docking::kQuay));
    if (at_quay) {
        if (!at_quay_) quay_clock_ = 0;
        quay_clock_ += static_cast<double>(passed);
        const Station s = station_at(quay->place, quay->looks);
        const double a = 0.62 - 0.030 * quay_clock_, high = 70 + 8 * std::sin(0.11 * quay_clock_);
        // Its middle stands left of the middle of the picture, since at the right there is always a panel.
        const dvec3 from = quay->place + s.stands * dvec3(212 * std::sin(a), high, 212 * std::cos(a)), to = quay->place + s.stands * dvec3(40 * std::cos(a), -4, -40 * std::sin(a));
        seen_.place = from, seen_.facing = glm::quatLookAt(glm::normalize(to - from), s.stands[1]), seen_.fov_y = 44;
    }
    if (std::exchange(at_quay_, at_quay) != at_quay) view.cut = true;
    if (close_ > 0 && me) {                             // from a place beside the ship that goes slowly round
        constexpr struct { dvec3 from, to; float fov; } kViews[] = {{{3.6, -3.7, -6.6}, {0, -1.15, -2.0}, 38}, {{-3.0, -3.2, -7.4}, {0, -1.25, -2.4}, 34}, {{-5.4, 4.2, -5.6}, {-1.6, 0.9, 0.2}, 36}, {{-4.6, 3.6, 7.6}, {-2.0, 0.9, 0.4}, 34}};
        constexpr struct { dvec3 from, to; float fov; } kOfHarrier[] = {{{15.0, 6.5, -20.5}, {0.6, 0, -2.0}, 46}, {{7.5, -7.0, -17.0}, {0.4, -2.6, -6.5}, 38}, {{12.0, 5.0, -14.5}, {4.6, 0.8, -6.4}, 38}, {{-16.0, 8.5, 25.0}, {0, 0.2, 3.0}, 46}};
        constexpr struct { dvec3 from, to; float fov; } kOfShrike[] = {{{11.5, 5.5, -19.0}, {0, 0, -5.0}, 40}, {{2.2, 1.2, -20.5}, {0, -0.3, -8.0}, 34}, {{9.0, 5.5, -10.0}, {3.6, 1.4, -4.0}, 38}, {{-13.0, 8.5, 25.0}, {0, 0.6, 1.0}, 44}};
        constexpr struct { dvec3 from, to; float fov; } kOfGyrfalcon[] = {{{13.5, 6.0, -21.0}, {0, 0, -2.0}, 44}, {{7.0, -6.5, -14.0}, {0.8, -1.8, -2.0}, 38}, {{8.0, 6.0, -6.0}, {2.4, 1.6, 0.4}, 38}, {{-15.0, 8.0, 27.0}, {0, 0.6, 3.0}, 44}};
        constexpr struct { dvec3 from, to; float fov; } kOfBuzzard[] = {{{15.0, 7.0, -21.0}, {0, 0.6, -1.0}, 46}, {{9.5, 9.5, -13.5}, {3.0, 4.0, -3.0}, 38}, {{17.0, 7.0, -5.0}, {9.6, 2.2, 3.2}, 38}, {{-17.0, 8.5, 25.0}, {-1.0, 0.6, 3.0}, 46}};
        constexpr struct { dvec3 from, to; float fov; } kOfGnat[] = {{{6.4, 3.4, -8.4}, {0, 0.1, -0.5}, 42}, {{4.2, 2.3, -3.9}, {1.5, 0.3, -0.6}, 34}, {{-5.0, 2.7, -4.2}, {-1.8, 0.7, -0.6}, 34}, {{-6.0, 3.2, 8.6}, {-0.4, 0.1, 0.6}, 42}};
        const size_t which = std::min(static_cast<size_t>(close_), std::size(kViews)) - 1;
        const bool tiny = is_gnat(me->kind);
        const bool tank = me->kind == ShipKind::Buzzard;
        const bool broad = me->kind == ShipKind::Harrier;
        const bool bow = me->kind == ShipKind::Shrike, falcon = me->kind == ShipKind::Gyrfalcon;
        const dvec3 from = tiny ? kOfGnat[which].from : tank ? kOfBuzzard[which].from : falcon ? kOfGyrfalcon[which].from : bow ? kOfShrike[which].from : broad ? kOfHarrier[which].from : kViews[which].from, to = tiny ? kOfGnat[which].to : tank ? kOfBuzzard[which].to : falcon ? kOfGyrfalcon[which].to : bow ? kOfShrike[which].to : broad ? kOfHarrier[which].to : kViews[which].to;
        const float fov = tiny ? kOfGnat[which].fov : tank ? kOfBuzzard[which].fov : falcon ? kOfGyrfalcon[which].fov : bow ? kOfShrike[which].fov : broad ? kOfHarrier[which].fov : kViews[which].fov;
        const dvec3 off = glm::angleAxis(0.05 * static_cast<double>(since_begin_) - 0.2, dvec3(0, 1, 0)) * (from - to);
        seen_.place = last_place_ + last_facing_ * (to + off), seen_.facing = last_facing_ * glm::quatLookAt(glm::normalize(-off), dvec3(0, 1, 0)), seen_.fov_y = fov;
    }

    if (photo_.far > 0 && me) {
        const double a = glm::radians(photo_.around), e = glm::radians(photo_.up);
        const dvec3 off = photo_.far * dvec3(std::sin(a) * std::cos(e), std::sin(e), -std::cos(a) * std::cos(e));            // 0: before its bow
        dvec3 place = last_place_;
        glm::dquat facing = last_facing_;
        if (Ship* posed = posed_ ? world_find(fight_.world, posed_) : nullptr) {            // it turns before the camera, which so always has the sun behind it
            posed->facing = before_.ships.empty() ? posed->facing : me->facing * glm::angleAxis(a - glm::radians(70.0), dvec3(0, 1, 0)), posed->speed = posed->spin = {};
            if (puts_away(posed->kind)) posed->armed = me->armed;                           // its weapons come out with his own: weapons=1
            if (Ship* was = world_find(before_, posed_)) was->facing = posed->facing, was->place = posed->place;
            place = posed->place, facing = posed->facing;
        } else if (photo_.theirs) {
            const Ship* of = nullptr;
            for (const Ship& s : fight_.world.ships) if (s.side == kTheirs && flies(s.kind) && (!of || glm::distance(s.place, me->place) < glm::distance(of->place, me->place))) of = &s;
            if (const Ship* was = of ? world_find(before_, of->id) : nullptr) place = glm::mix(was->place, of->place, static_cast<double>(part)), facing = glm::normalize(glm::slerp(was->facing, of->facing, static_cast<double>(part)));
        }
        seen_.place = place + facing * (dvec3(0, 0.4, photo_.along) + off), seen_.facing = facing * glm::quatLookAt(glm::normalize(-off), dvec3(0, 1, 0)), seen_.fov_y = static_cast<float>(photo_.fov);
    }

    if (me) {                                           // his hands are not as quick as the numbers
        const float follows = 1 - std::exp(-passed / 0.07f);
        cockpit_.turn += (input.turn - cockpit_.turn) * follows, cockpit_.throttle += (me->throttle - cockpit_.throttle) * follows;
        cockpit_.power = 0.15f + 0.85f * static_cast<float>(tumble_answers(journey_.ambush.tumble)), cockpit_.clock += static_cast<double>(passed);
        cockpit_.alarm = alarm_of(me->hull, fight_.air, kAir);
    }

    // In the hall stands whatever ship he looks at, also one that is not his yet.
    const Workshop& hall = journey_.workshop;
    const bool other = me && in_workshop(hall) && hall.ship != me->kind;
    if (other)
        for (const auto& [from, to] : {std::pair<const World*, World*>{&before_, &hall_before_}, {&fight_.world, &hall_now_}}) {
            *to = *from;
            const auto which = static_cast<size_t>(std::ranges::find(kOwn, hall.ship, &OwnShip::kind) - std::begin(kOwn));
            if (Ship* it = world_find(*to, fight_.player)) it->kind = hall.ship, it->arms = owns(journey_.purse, which) ? journey_.purse.parked[which].arms : arms_built(hall.ship);
        }
    const FightView shows = {.before = other ? hall_before_ : before_, .now = other ? hall_now_ : fight_.world, .station = fight_.grid.station ? &*fight_.grid.station : nullptr, .part = part, .origin = origin_, .player = fight_.player, .first_person = first_person_, .photo = photo_.far > 0, .dt = passed, .shot_lasts = fight_.tuning.gun.left, .scatter_lasts = fight_.tuning.scatter.left, .rail_lasts = fight_.tuning.rail.left, .bow_lasts = fight_.tuning.bow_gun.left, .bow_charge = fight_.tuning.bow_gun.charge, .lance_charge = fight_.tuning.lance.charge, .eye = seen_.place, .right = vec3(seen_.facing * dvec3(1, 0, 0)), .hulls = fight_.tuning.hulls,
                             .fast = rides ? static_cast<float>(glm::smoothstep(0.6, 4.0, std::min(journey_.ride.since, kLaneTakes - journey_.ride.since))) : fast ? static_cast<float>(std::min(1.0, journey_.drive.on_for / 2)) * (journey_.drive.cruise ? 0.45f : 1.0f) : 0.0f, .loads = journey_.drive.state == Drive::State::Loads ? static_cast<float>(journey_.drive.loaded / kDriveLoads) : 0.0f, .ambush = &journey_.ambush, .signs = &journey_.signs, .places = &journey_.system.places, .system = arena_ ? nullptr : &journey_.system, .ride = &journey_.ride, .nest = &journey_.nest, .den = journey_.here ? journey_.system.places[*journey_.here].den.get() : nullptr, .traffic = &journey_.traffic, .docking = &journey_.docking, .node = journey_.node ? &*journey_.node : nullptr, .node_dark = fight_enemies(fight_) > 0, .cockpit = me && first_person_ && !capital(me->kind) ? &cockpit_ : nullptr, .workshop = &journey_.workshop, .night = &journey_.night, .great = fight_.tuning.great, .petrel_lies = !journey_.purse.flies};
    radio(events, passed);
    ambush_says(shows);
    if (stepped) shown_.happened(*stage_, sounds_, events, shows);
    shown_.show(*stage_, sounds_, shows);
    camera_.shakes = std::max(camera_.shakes, std::exchange(shown_.shakes, 0.0f));

    view.position = local(seen_.place);
    view.fov_y = seen_.fov_y;
    const glm::mat3 turned = glm::mat3_cast(glm::quat(seen_.facing));
    view.view = glm::mat4(glm::transpose(turned));
    view.view[3] = glm::vec4(-(glm::transpose(turned) * view.position), 1);
    sound_ears(sounds_, view.view, paused_ ? 0.0f : loud_);
    sky(view);

    choose_target(controls, me);
    if (!paused_) keeps(passed, false);
    says_for_ = std::max(0.0f, says_for_ - passed);
    // The faster, the higher it hums: a tone for each ten times.
    if (rides) {
        // The faster, the wider: it opens and closes with the speed, and nobody notices when it begins.
        const auto deep = static_cast<float>(glm::smoothstep(0.0, 5.0, std::min(journey_.ride.since, kLaneTakes - journey_.ride.since)));
        camera_.wider = std::max(camera_.wider, 18 * deep), camera_.shakes = std::max(camera_.shakes, 0.10f * deep);
        if (pull_sound_) sound_change(sounds_, pull_sound_, {.own = true}, 0.10f + 0.5f * deep, 0.75f + 0.3f * deep);
    }
    else if (carried) camera_.wider = std::max(camera_.wider, 10 * static_cast<float>(journey_.carried.speed / kTubeFast)), camera_.shakes = std::max(camera_.shakes, 0.05f);
    else if (fast) sound_change(sounds_, drive_sound_, {.own = true}, journey_.drive.charged > 0 ? 0.6f : 0.42f, 0.7f + 0.06f * static_cast<float>(std::log10(std::max(journey_.drive.speed, 400.0) / 400)) + (journey_.drive.charged > 0 ? 0.12f : 0.0f));
    fill_facts(controls, me, view, passed);
    cut_ = view.cut, passed_ = dt;
    return view;
}
// book-end: drive

// N goes from one part of the target to the next, past those that are out already, and after the last one back to all of it.
void SpaceScene::choose_part(bool next)
{
    const Ship* target = world_find(fight_.world, target_);
    if (target_ != parts_of_) parts_of_ = target_, part_ = -1;
    const auto many = target ? static_cast<int>(fight_.tuning.hulls.parts[static_cast<size_t>(target->kind)].size()) : 0;
    if (part_ >= many) part_ = -1;
    if (part_ >= 0 && target->parts[static_cast<size_t>(part_)] <= 0) part_ = -1;       // that is done
    if (!next || many == 0) return;
    do ++part_; while (part_ < many && target->parts[static_cast<size_t>(part_)] <= 0);
    if (part_ >= many) part_ = -1;
}

// What people call somebody's ship, and what sort of raider flies it.
static std::pair<const char*, const char*> raider_called(ShipKind kind)
{
    switch (kind) {
    case ShipKind::Goshawk: return {"Osprey", "raider"};
    case ShipKind::Caracara: return {"Caracara", "raider corvette"};
    case ShipKind::Mounted: return {"Turret", "on the corvette"};
    case ShipKind::Heavy: return {"Marabou", "heavy raider"};
    case ShipKind::Lancer: return {"Lancer", "one long pass"};
    case ShipKind::Gnat: return {"Gnat", "never alone"};
    case ShipKind::Bulwark: return {"Bulwark", "get behind it"};
    default: return {"Skua", "raider"};
    }
}
// The box around a ship in its own frame, from the balls that fill it. Nothing is known: both are the same.
static std::pair<vec3, vec3> box_around(const HullShape* shape)
{
    if (!shape || shape->balls.empty()) return {};
    vec3 low = vec3(1e9f), high = vec3(-1e9f);
    for (const HullBall& b : shape->balls) low = glm::min(low, b.place - b.radius), high = glm::max(high, b.place + b.radius);
    return {low, high};
}

HudFacts::Body SpaceScene::body_of(const Ship& ship)
{
    const Hulls& hulls = fight_.tuning.hulls;
    const auto kind = static_cast<size_t>(ship.kind);
    HudFacts::Body b;
    if (hulls.parts[kind].empty() || !hulls.of[kind]) return b;
    auto known = outlines_.find(ship.kind);
    if (known == outlines_.end()) known = outlines_.emplace(ship.kind, outline_of(*hulls.of[kind], stands_upright(hulls.parts[kind]))).first;
    b.outline = &known->second, b.shield = ship.shield, b.hull = ship.hull, b.kind = ship.kind, b.turned = glm::mat3_cast(glm::quat(ship.facing));
    for (size_t i = 0; i < hulls.parts[kind].size(); ++i) {
        const PartNumbers& p = hulls.parts[kind][i];
        b.parts.push_back({part_name(hulls.parts[kind], i), known->second.seen(p.place), p.radius, ship.parts[i]});
        if (b.mending < 0 && ship.parts[i] <= 0 && ship.mending > 0 && !(ship.mended >> i & 1)) b.mending = static_cast<int>(i), b.mended_in = kMendsAfter - ship.mending;
    }
    return b;
}

void SpaceScene::fill_facts(const Controls& controls, const Ship* me, const SceneView& view, float)
{
    HudFacts& f = facts_;
    f = {};
    f.holo = &holo_;
    f.view = view.view, f.fov_y = view.fov_y;
    f.first_person = first_person_;
    f.pointer = controls.pointer;
    f.practice = practice_says(journey_);
    f.black = black_;
    for (const uint32_t id : night_goals(journey_.night, fight_.world)) {
        const Ship& s = *world_find(fight_.world, id);
        f.breaks.push_back({.name = s.kind == ShipKind::Shielder ? "shield generator" : "beam emitter", .place = vec3(s.place - origin_), .metres = me ? glm::distance(s.place, me->place) : 0, .hull = s.hull, .shield = s.shield});
    }
    if (has_night(journey_.night)) {
        const Night& n = journey_.night;
        const Ship* she = world_find(fight_.world, n.meridian);
        f.night = n.beat == Night::Beat::Shields ? "break the two shield generators" : n.beat == Night::Beat::Mouth ? "its shield is down: break the beam emitter" : n.beat == Night::Beat::Strays ? "two raiders" : n.beat == Night::Beat::Boats ? n.saved ? "keep the raiders off her boats" : " " : n.beat == Night::Beat::WayHome ? n.adrift > 0 ? "engines dead" : "fly home" : " ";
        if (n.beat == Night::Beat::Black) {
            std::vector<std::string> lines = night_epilogue(n);
            lines.push_back(first_night_ ? "The Watch has closed your file. The bill for picking you up is 1,500 credits." : "That was years ago.");
            for (size_t i = 0; i < lines.size(); ++i) f.epilogue.push_back({lines[i], std::clamp(static_cast<float>(n.since - 2.8 - 3.4 * static_cast<double>(i)), 0.0f, 1.0f) * std::clamp(static_cast<float>(18.6 - n.since), 0.0f, 1.0f)});
        }
        f.may_skip = n.all < 14, f.skips = skips_ / 1.5f;
        if (she && she->dying <= 0 && n.beat >= Night::Beat::FirstBeam && n.beat <= Night::Beat::Boats) f.ward = {.on = true, .shield = she->shield, .hull = she->hull};
        if (const double beside = me ? great_beside(n.beam, fight_.tuning, me->place) : 1e300; beside < 160) f.in_line = beside < 45 ? 2 : 1;
    }
    f.wave = fight_.wave, f.waves = kWaves, f.next_wave = static_cast<float>(fight_.next_wave);
    f.outside = static_cast<float>(fight_.outside), f.outside_most = static_cast<float>(kTooLong);
    f.end = fight_.state == Fight::State::Won ? HudFacts::End::Won : fight_.state == Fight::State::Lost ? HudFacts::End::Lost : HudFacts::End::None;
    f.since_begin = since_begin_;
    f.keys = keys_shown_ || (is_new_ && since_begin_ < 20), f.hints = keys_shown_ || (is_new_ && since_begin_ < 300);
    f.hurt = shown_.hurt;
    const Ship* target = world_find(fight_.world, target_);
    for (const Ship& s : fight_.world.ships) {
        if (s.id == fight_.player) continue;
        if (has_night(journey_.night) && (giant(s.kind) || s.rides != 0)) continue;           // they are large enough without a mark
        const bool ours = s.side == kOurs;
        const char* const stands = s.kind == ShipKind::Turret ? "turret" : s.kind == ShipKind::Reactor ? "reactor" : s.kind == ShipKind::Dish ? "dish" : s.kind == ShipKind::Mounted ? "turret" : nullptr;
        f.enemies += s.side == kTheirs && !stands;
        if (hidden(s)) continue;                                                // he falls out of fast flight just now
        if (s.side == kNobodys && s.id != target_) f.passers.push_back(local(s.place));
        if (s.side == kNobodys && s.id != target_) continue;                    // there are too many of them for marks
        const Ship* old = world_find(before_, s.id);
        const dvec3 at = old ? glm::mix(old->place, s.place, waits_ / kStep) : s.place;
        const auto metres = static_cast<float>(glm::distance(at, last_place_));
        if (s.id != target_ && (s.kind == ShipKind::Reactor || s.kind == ShipKind::Dish || metres > (s.kind == ShipKind::Turret ? 900 : s.kind == ShipKind::Mounted ? 1500 : 8000))) continue;       // the first two have marks of their own
        const auto [low, high] = box_around(fight_.tuning.hulls.of[static_cast<size_t>(s.kind)].get());
        f.others.push_back({.place = local(at), .low = low, .high = high, .turned = glm::mat3_cast(glm::quat(s.facing)), .ship = s.side != kTheirs || stands ? "" : std::ranges::find(journey_.contact.hunters, s.id) != journey_.contact.hunters.end() ? "Aster Watch" : raider_called(s.kind).first, .metres = metres, .shield = s.shield, .hull = s.hull, .half_long = fight_.tuning.ships[static_cast<size_t>(s.kind)].length / 2, .ours = ours, .target = s.id == target_, .heavy = s.kind == ShipKind::Heavy, .armed = flies(s.kind) && s.armed > 0, .stands = stands});
        if (const Craft* c = s.side == kNobodys ? craft_of(journey_.traffic, s.id) : nullptr) {
            HudFacts::Other& o = f.others.back();
            o.name = std::format("{} {}", c->name, kTradeNumbers[static_cast<size_t>(c->trade)].name), o.note = std::format("{}, {}", kOwnerNames[static_cast<size_t>(c->owner)], craft_says(*journey_.traffic.life, *c));
            o.feels = c->owner == Owner::Private ? -1 : static_cast<int>(feels(journey_.contact.standing[c->owner]));
            const auto seen = journey_.contact.seen.find(c->id);
            if (seen != journey_.contact.seen.end() && (seen->second.leaves == c->leaves || seen->second.caught)) o.hold = seen->second.hold, o.caught = seen->second.caught;
            f.may_hail = journey_.contact.choices.empty() && !journey_.hand.station, f.may_scan = o.hold.empty() && metres < kScanWithin, f.scan = static_cast<float>(journey_.contact.scanned / kScanTakes);
        }
    }
    f.under_way = !arena_ && (visit_ == 0 || visit_ > 21);
    if (const auto& r = radio_; !r.said.words.empty()) {
        const double stays = std::max(chatter_lasts(r.said.words), r.lasts);
        f.radio = {.who = r.said.who, .words = r.said.words, .typed = std::min(1.0f, static_cast<float>(r.since / std::max(0.8 * r.lasts, 0.1))), .fades = journey_.contact.choices.empty() ? static_cast<float>(std::clamp((stays - r.since) / 0.35, 0.0, 1.0)) : 1.0f, .cut = r.said.cut, .civil = r.said.civil, .loud = {}};
        const auto at = static_cast<ptrdiff_t>(r.since * 30);
        for (ptrdiff_t i = at - 23; i <= at; ++i) f.radio.loud.push_back(i >= 0 && i < std::ssize(r.loud) ? r.loud[static_cast<size_t>(i)] : 0.0f);
    }
    if (!me) return;
    tasks(f);
    if (f.under_way) goals_seen(f), neighbours(f);
    {
        const Purse& p = journey_.purse;
        const Life* life = journey_.traffic.life ? &*journey_.traffic.life : nullptr;
        if (!is_aside(journey_))
            f.purse = thousands(p.credits) + " credits", f.hold = std::format("{:.0f} / {:.0f} t", hold_used(p), hold_room(p)), f.fuel = static_cast<float>(p.fuel / tank_room(p));
        if (journey_.drive.state == Drive::State::On && journey_.drive.limit < 1e5) f.limit = static_cast<float>(journey_.drive.limit);
        for (const Job& job : p.jobs) {
            if (!life) break;
            if (job.done >= std::max(job.count, 1)) {
                f.jobs.push_back({job.text, std::format("DONE   dock anywhere: {} credits", thousands(job.pay))});
                continue;
            }
            std::string how = job.count > 0 ? std::format("{} of {} shot down, ", job.done, job.count) : "";
            if (job.kind != Job::Kind::Raiders && job.kind != Job::Kind::Nest && job.kind != Job::Kind::Corvette) how += how_far(glm::distance(station_at_place(job.to), last_place_)) + ", ";
            f.jobs.push_back({job.text, std::format("{}{} left, {} credits", how, minutes(job.until - life->now), thousands(job.pay))});
        }
        for (const Purse::News& n : p.news) f.tidings.push_back({n.text, n.good});
        {
            const dvec3 stands = last_place_ - dvec3(0, kBelow + workshop_place(journey_.workshop, {0, 1, 0}).y, 0);
            f.shop = shop_facts(journey_, camera_projection(f.fov_y, hud_size_.x / hud_size_.y) * f.view * glm::translate(glm::mat4(1), local(stands)) * glm::mat4_cast(glm::quat(last_facing_)));
        }
        if (journey_.docking.state == Docking::State::Docked) {
            desk_facts(journey_, f);
            if (quits_ > 0) f.desk.says = "Press Esc again to leave the game. Your pilot is kept.", f.desk.good = true;
        }
    }
    f.choices = journey_.contact.choices;
    if (const Docking& d = journey_.docking; d.state != Docking::State::None && journey_.traffic.life) {
        const std::string& name = journey_.traffic.life->posts[d.post].name;
        f.dock.on = true, f.dock.held = holds_ship(d.state), f.dock.left = static_cast<float>(d.left), f.dock.limit = d.limit;
        f.dock.what = d.state == Docking::State::Docked ? "docked at " + name : d.state == Docking::State::Automatic ? "automatic approach to " + name : d.state == Docking::State::CastsOff ? "casting off" : d.large ? "coming alongside" : "touching down";
        // The nearest place of the line, as the ship sees it.
        const dvec3 own = me->place - journey_.system.places[journey_.traffic.place].place;
        dvec3 nearest = d.way[0];
        for (size_t i = 0; i + 2 < d.way.size(); ++i) {
            const dvec3 a = d.way[i], way = d.way[i + 1] - a, at = a + way * std::clamp(glm::dot(own - a, way) / glm::dot(way, way), 0.0, 1.0);
            if (glm::distance(at, own) < glm::distance(nearest, own)) nearest = at;
        }
        const dvec3 off = glm::inverse(me->facing) * (own - nearest);
        f.dock.beside = {static_cast<float>(off.x), static_cast<float>(off.y)};
    }
    if (const Contact& c = journey_.contact; !f.choices.empty() && journey_.traffic.life) {       // with whom
        const Life& life = *journey_.traffic.life;
        const auto feel = [&](Owner o) { return o == Owner::Private ? -1 : static_cast<int>(feels(c.standing[o])); };
        if (const Craft* who = c.talks ? craft_find(life, c.talks) : nullptr) {
            const dvec3 at = journey_.system.places[journey_.traffic.place].place + craft_at(life, *who, life.now).at;
            f.talk = {.who = who->name, .note = std::format("{}, {}, {}", kOwnerNames[static_cast<size_t>(who->owner)], kTradeNumbers[static_cast<size_t>(who->trade)].name, how_far(glm::distance(at, last_place_))), .feels = feel(who->owner)};
        } else if (c.talks_post >= 0) {
            const Post& p = life.posts[static_cast<size_t>(c.talks_post)];
            f.talk = {.who = p.name + " Control", .note = std::format("{}{}, {}", p.kind == Post::Kind::Port ? "" : std::string(kOwnerNames[static_cast<size_t>(p.owner)]) + ", ", post_is(p.kind), how_far(glm::distance(station_at_place(static_cast<size_t>(c.talks_post)), last_place_))), .feels = feel(p.owner)};
        }
    }
    for (const Contact::News& n : journey_.contact.news) if (std::abs(n.by) >= 0.5) f.news.push_back({kOwnerNames[static_cast<size_t>(n.owner)], static_cast<int>(std::lround(n.by))});
    f.alive = true;
    f.helped = helped_ != 0, f.hit = hit_;
    f.aim = local(last_place_ + last_facing_ * dvec3(me->aim) * 700.0);
    ShipNumbers numbers = fight_.tuning.ships[static_cast<size_t>(me->kind)];
    powered(numbers, *me);
    f.speed = static_cast<float>(glm::length(me->speed)), f.speed_most = me->boosts || f.speed > 1.05f * numbers.speed ? numbers.boost : numbers.speed, f.throttle = me->throttle, f.shield = me->shield, f.hull = me->hull, f.heat = me->heat;
    f.armed = me->armed, f.arming = me->armed > 0 && me->armed < 1;
    f.arms = me->arms, f.lance = 0, f.set = set_, f.set_new = std::max(0.0f, set_new_), f.store = me->store, f.dry = me->dry || me->store < 0.04f, f.dazzled = me->dazzled;
    f.fixed = f.throws = f.snaps = false, f.nose_at = local(last_place_ + last_facing_ * dvec3(0, 0, -700));
    std::vector<std::pair<std::string, int>> fires[2];          // by the buttons of the mouse: what, and how many of it
    for (size_t i = 0; i < kMostGuns; ++i) {
        const GunFit& g = me->arms.guns[i];
        if (g.gun == Gun::None || !(g.groups >> (2 * set_) & 3)) continue;
        if (g.gun == Gun::Lance) f.lance = std::max(f.lance, std::min(1.0f, me->guns[i].charge / std::max(fight_.tuning.lance.charge, 0.01f)));
        f.fixed |= g.fixed, f.throws |= !shines(g.gun);
        f.snaps |= g.fixed && me->armed >= 1 && fixed_snap(fight_.world, *me, i, fight_.tuning) > 0.5f;
        const char* name = kArmsForSale[shines(g.gun) ? 0 : 1][static_cast<size_t>(g.gun) % 3].name;
        for (const int button : {0, 1}) {
            if (!(g.groups & group_bit(set_, button))) continue;
            const auto known = std::ranges::find(fires[button], name, &std::pair<std::string, int>::first);
            known == fires[button].end() ? void(fires[button].push_back({name, 1})) : void(++known->second);
        }
    }
    for (const int button : {0, 1}) {
        std::string& all = button == 0 ? f.guns_first : f.guns_second;
        for (auto& [name, many] : fires[button]) {                // "2 beam lasers + Lance"
            if (many > 1) name[0] = static_cast<char>(name[0] | 32), name = std::format("{} {}s", many, name);
            all += (all.empty() ? "" : " + ") + name;
        }
    }
    if (capital(me->kind)) {
        f.turrets = static_cast<int>(std::ranges::count(fight_.world.ships, me->id, &Ship::rides)), f.turrets_all = static_cast<int>(fight_.tuning.hulls.mounts[static_cast<size_t>(me->kind)].size());
        f.long_gun = 1 - me->guns[1].wait / std::max(shells_of(fight_.tuning, *me).every, 0.01f);
    }
    f.missiles = me->missiles, f.racks = has_racks(me->kind), f.flares = me->flares, f.overheated = me->overheated, f.boosting = me->boosts;
    f.charges = me->charges, f.charges_most = static_cast<int>(fight_.tuning.burst.charges), f.bursting = me->burst > 0;
    const auto own_one = std::ranges::find(kOwn, me->kind, &OwnShip::kind);
    f.ability = own_one != std::end(kOwn) && ability_of(me->kind) != Ability::None ? own_one->does : "";
    f.ability_ready = ability_ready(*me, fight_.tuning), f.ability_in = static_cast<int>(std::ceil(me->ability_wait)), f.ability_on = me->ability > 0, f.coughs = coughs(*me), f.open = me->open > 0;
    std::ranges::copy(me->power, f.power), f.power_new = std::min(1.0f, power_new_), f.power_to = power_to_;
    f.drifting = fight_.said.assist_off;
    for (const Missile& m : fight_.world.missiles) {
        if (m.target != fight_.player) continue;
        f.missile_comes = true;
        const dvec3 off = me->place - m.place;
        const double away = glm::length(off), closes = glm::dot(m.speed - me->speed, off) / std::max(away, 1.0), in = closes > 5 ? away / closes : 0;
        if (in > 0 && in < 30 && (f.missile_in == 0 || in < static_cast<double>(f.missile_in))) f.missile_in = static_cast<float>(in);
    }
    const ShipParts& own = fight_.tuning.hulls.parts[static_cast<size_t>(me->kind)];
    if (std::any_of(me->parts.begin(), me->parts.begin() + static_cast<ptrdiff_t>(own.size()), [](float p) { return p < 0.98f; })) f.own = body_of(*me);
    f.own_ship = body_of(*me), f.seated = first_person_ && close_ == 0 && !capital(me->kind), f.seat = &seat_of(me->kind), f.looks_around = glm::length(look_.turned) > 0.02;
    f.cockpit = glm::translate(glm::mat4(1), local(last_place_)) * glm::mat4_cast(glm::quat(last_facing_));
    f.air = fight_.air < kAir ? static_cast<float>(fight_.air) : -1;
    // Without sensors the marks wander.
    const float blind = 1 - works(*me, own, PartKind::Sensors);
    const vec3 wanders = blind * 0.03f * vec3(std::sin(3.1f * since_begin_) + std::sin(7.3f * since_begin_), std::sin(4.3f * since_begin_ + 1) + std::sin(8.9f * since_begin_), 0);
    if (target && target->side == kTheirs) {
        f.theirs = body_of(*target), f.theirs.chosen = part_;
        const bool watch = std::ranges::find(journey_.contact.hunters, target->id) != journey_.contact.hunters.end();
        const auto [name, sort] = raider_called(target->kind);
        f.theirs.title = watch ? "Aster Watch" : name, f.theirs.note = watch ? "patrol" : sort;
        // Whoever has said something has a name from then on.
        if (const auto& met = radio_.chatter.met; std::ranges::find(met, target->id) != met.end()) f.theirs.pilot = chatter_name(static_cast<size_t>(std::ranges::find(met, target->id) - met.begin()), radio_.chatter.names);
    }
    Ship meant = target ? *target : Ship{};
    if (target && part_ >= 0) {
        meant.place = part_place(*target, fight_.tuning.hulls.parts[static_cast<size_t>(target->kind)][static_cast<size_t>(part_)]);
        const Ship* old = world_find(before_, target->id);
        f.part_seen = true, f.part_at = local(meant.place - target->place + (old ? glm::mix(old->place, target->place, waits_ / kStep) : target->place));
    }
    if (target && target->side != me->side) {
        const double reach = gun_reach(shells_of(fight_.tuning, *me));
        if (f.throws && glm::distance(target->place, me->place) < reach) f.has_lead = true, f.lead = local(lead_place(*me, meant, static_cast<double>(shells_of(fight_.tuning, *me).speed))), f.lead += static_cast<float>(glm::distance(target->place, me->place)) * (glm::mat3_cast(glm::quat(camera_.facing)) * wanders);
        if (me->lock_on == target_ && me->missiles > 0) f.lock = me->lock / missile_of(fight_.tuning, *me).lock;
    }
}

}   // namespace

std::unique_ptr<Scene> make_space_scene() { return std::make_unique<SpaceScene>(); }

std::string space_settings_help()
{
    return "  bot            0 or 1: somebody else flies the player's ship\n  photo          metres from which a camera beside his ship looks at it; photo_around and photo_up: degrees, 0 is before its bow; photo_along: metres back along it; photo_fov; photo_theirs=1: beside the raider who is closest to him\n  poses          with visit=4: one ship of that number (ShipKind in world.h) stands there alone, and photo looks at it\n  sharpness      0: as many lines are drawn as the card has time for, as in a window (key L); 1 all of the screen, 2 960, 3 720, 4 540\n  fuel           0 to 1: how full his tank is; said later than at the start (fuel=0.3@20)\n  power          1 to 4 press that key: more for the engines, the weapons, the shield, or evenly; 0 lets go\n  point          the weapons point that far to the right, in halves of the picture's height, without turning the ship\n  keys           0 or 1: all keys are listed, as with K\n  look           0 Ice, 1 Ember, 2 Signal: how the displays look (key M)\n  burst          1 presses the key for a burst ahead, 2 to the right, 3 to the left; 0 lets go (burst=1@100 burst=0@110)\n  look, look_up  degrees to the left and up that the head is turned\n  hurts          1: parts of his ship and of the target are hurt, to look at\n  close          1 to 4: his ship from close by: the belly, the belly from ahead, an engine from ahead, an engine from behind; 0: not\n  trigger        1: the laser is held, 2: the gun\n  weapons        0 or 1: they are out, or in, as with F\n  seed           which rocks and whose luck\n  first_person   0 or 1: from the nose\n  hud            0 or 1\n  again          1: another round begins, with other rocks\n  reactor, dish  0: that of the raiders' nest bursts, from then on\n  bursts         seconds from one explosion before the ship to the next; 0: none\n"
           "  petrel         1: he begins in a corvette of his own\n"
           "  night          1 to 10: the first night, from that beat on\n  harrier        1: he owns one, and flies it\n  shrike, gyrfalcon, buzzard, gnat  1: likewise\n  lancer         1: a trial flight in the raiders' ship\n  apart          with visit=4: the three raiders stand so many times farther away\n  ends           all raiders end now: 1 at once, 2 dark and tumbling, 3 in two or three parts\n  credits        so many in his purse at the beginning\n  fitted         a digit, 0 to 2, for each of hold, racks, coils, tank and nozzles: so far they are built into his ship (00201)\n  arena          1: three waves of enemies beside the station; 0: under way in the system\n  begin_at       beside which place of system.txt one begins, 0: the first\n  ambush         0 to 1: on how many trips raiders come; 1: on each, 0: never, and the nest sleeps\n  approach       1: somebody else flies to the next place, with the fast drive; 2: and does nothing when raiders pull at him; 3: to the first signal on the way; 4: through the lanes, round and round; 5, with begin_at=3: through the raiders' caves\n  signs          0: as they come; 1 only wrecks, 2 only calls for help, 3 only traps\n  visit          1 to 4: the arena, but before the bay, at the ring, in the bay, or before three raiders without pilots; 5 to 7: at the mine, before its pit, in it, at its pier; 8 to 11: at the shipyard, before its dock, in the ribs of the cruiser, behind it, over the bow; 12 to 21: at the raiders' nest, before its throat, in it, in the hall, at the shaft, before the back door; 17 at its bar, 18 before the trophies, 19 its reactor, 20 its dish, 21 a turret\n  loud           0 to 1; 0 from the start: no sound at all\n  and all of the scene 'model'\n";
}
