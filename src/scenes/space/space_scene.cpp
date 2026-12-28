#include "scenes/space/space_scene.h"

#include "base/assets.h"
#include "base/log.h"
#include "base/platform.h"
#include "base/space_sky.h"
#include "game/fight.h"
#include "game/sim/weapons.h"
#include "scenes/model/stage.h"
#include "scenes/space/fight_shown.h"
#include "scenes/space/hud.h"
#include "scenes/space/steering.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <format>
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
                 {"planet_azimuth", kPlanetAzimuth}, {"planet_elevation", kPlanetElevation}, {"planet_degrees", kPlanetDegrees}, {"star_light", 2.5f}, {"nebulae", 0.5f}, {"bloom", 0.07f}, {"bloom_width", 0.86f}, {"auto_exposure", 0}, {"exposure", 0.6f}, {"shine_spread", 1}, {"view_rays", 1}}) {
            if (!stage_->set(name, value)) log_error("the renderer has no setting '{}'", name);
        }
    }
    bool create(Gpu& gpu, const SceneInit& init) override;
    bool resize(Gpu& gpu, VkExtent2D extent) override { return stage_->resize(gpu, extent); }
    bool draw(const SceneFrame& frame) override { return stage_->draw(frame); }
    bool set(std::string_view name, float value) override;
    void ui() override;
    void destroy(Gpu& gpu) override
    {
        sound_close(sounds_);
        stage_->destroy(gpu);
    }
    bool drives() const override { return true; }
    SceneView drive(const Controls& controls, float dt) override;
    void hud(glm::vec2 size) override { if (show_hud_) hud_draw(facts_, *ImGui::GetBackgroundDrawList(), size); }

private:
    void begin();
    void choose_target(const Controls& controls, const Ship* me);
    void fill_facts(const Controls& controls, const Ship* me, const SceneView& view, float dt);
    vec3 local(const dvec3& place) const { return vec3(place - origin_); }

    std::unique_ptr<Stage> stage_ = make_stage({.runs = fight_runs(), .only_patterns = true, .lamps = true, .effects = true});
    Sounds sounds_;
    TuningFile tuning_file_;
    Tuning tuning_;
    Fight fight_;
    World before_;                      // the world one step ago
    FightShown shown_;
    HudFacts facts_;
    ChaseCamera camera_;
    dvec3 origin_ = {};                 // whole metres
    double waits_ = 0;                  // seconds that the fight is behind the clock, less than a step
    float since_begin_ = 0;
    uint64_t rounds_ = 0;
    uint32_t target_ = 0, helped_ = 0;
    float hit_ = 0;                     // 1 when a shot of ours lands, fading
    Fight::State told_ = Fight::State::Runs;
    bool bot_ = false, first_person_ = false, show_hud_ = true, fresh_ = true, has_sound_ = false, paused_ = false, again_ = false;
    float loud_ = 0.8f, bursts_ = 0;
    int seed_ = 1, visit_ = 0;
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
    if (const std::string problem = hulls_load(numbers.parent_path() / "hulls", tuning_.hulls); !problem.empty()) {
        log_error("{}: {}", path_text(numbers.parent_path() / "hulls"), problem);
        return false;
    }
    SceneInit own = init;
    if (own.model.empty()) own.model = shapes;
    if (!stage_->create(gpu, own)) return false;
    has_sound_ = loud_ > 0 && sound_open(sounds_, init.assets / "sounds", init.interactive);
    return true;
}

// Another round, with other rocks and other luck.
void SpaceScene::begin()
{
    fight_ = fight_begin(static_cast<uint64_t>(seed_) + 7919 * rounds_++, tuning_, bot_);
    if (visit_ == 4) {                  // two raiders without a pilot stand before the ship, to be looked at from close by
        const Ship me = *world_find(fight_.world, fight_.player);
        const auto put = [&](ShipKind kind, const dvec3& at, double turned) { world_add(fight_.world, tuning_, kind, kTheirs, me.place + me.facing * at, me.facing * glm::angleAxis(glm::radians(turned), dvec3(0, 1, 0))); };
        put(ShipKind::Light, {17, 7, -22}, -35), put(ShipKind::Light, {4, 12, -58}, 150), put(ShipKind::Heavy, {-32, 9, -55}, 215);
    } else if (visit_ > 0) {            // beside the station instead of where the fight begins: 1 before its bay, 2 at its ring, 3 in the bay
        const dvec3 looks = glm::normalize(kStationLooks), side = glm::normalize(glm::cross(dvec3(0, 1, 0), looks)), middle = fight_.middle + kStation;
        Ship& ship = *std::ranges::find(fight_.world.ships, fight_.player, &Ship::id);
        ship.place = visit_ == 1 ? middle + 1500.0 * looks + 300.0 * side + dvec3(0, 160, 0) : visit_ == 2 ? middle + 330.0 * looks + 780.0 * side + dvec3(0, 60, 0) : middle + 330.0 * looks;
        const dvec3 to = visit_ == 2 ? middle + 330.0 * side : middle;
        ship.facing = glm::quatLookAt(glm::normalize(to - ship.place), dvec3(0, 1, 0));
        ship.speed = dvec3(0);
    }
    before_ = fight_.world;
    const Ship& me = *world_find(fight_.world, fight_.player);
    const dvec3 origin = glm::round(me.place);
    origin_ = origin;
    shown_.begin(*stage_, sounds_, fight_, origin_);
    Effects& effects = stage_->effects();
    effects.to_sun = direction_at(kSunAzimuth, kSunElevation), effects.sun = vec3(kSpaceSun);
    effects.stars = {.strength = 1.6f, .to_planet = direction_at(kPlanetAzimuth, kPlanetElevation), .planet_degrees = kPlanetDegrees, .ring = glm::normalize(kRingAxis)};
    chase_begin(camera_, me.place, me.facing, first_person_);
    last_place_ = me.place, last_facing_ = me.facing;
    waits_ = 0, since_begin_ = 0, target_ = 0;
    fresh_ = true, again_ = false;
}

bool SpaceScene::set(std::string_view name, float value)
{
    const bool on = value != 0;
    if (name == "bot") return bot_ = on, true;
    if (name == "seed") return seed_ = static_cast<int>(std::clamp(value, 0.0f, 1e6f)), true;
    if (name == "first_person") return first_person_ = on, true;
    if (name == "again") return again_ = on, true;
    if (name == "visit") return visit_ = static_cast<int>(value), true;
    if (name == "bursts") return bursts_ = std::max(value, 0.0f), true;
    if (name == "hud") return show_hud_ = on, true;
    if (name == "loud") return loud_ = value >= 0 ? std::min(value, 1.0f) : 0.0f, true;
    return stage_->set(name, value);
}

void SpaceScene::ui()
{
    ImGui::Checkbox("somebody else flies", &bot_);
    if (ImGui::IsItemDeactivatedAfterEdit()) begin();
    ImGui::SliderFloat("volume", &loud_, 0, 1, "%.2f");
    if (ImGui::Button("another round")) begin();
    ImGui::TextUnformatted("numbers: assets/game/tuning.txt, read again when saved");
    stage_->ui();
}

void SpaceScene::choose_target(const Controls& controls, const Ship* me)
{
    if (!world_find(fight_.world, target_)) target_ = 0;
    if (!me) return;
    std::vector<uint32_t> enemies;
    for (const Ship& s : fight_.world.ships) if (s.side != me->side) enemies.push_back(s.id);
    if (enemies.empty()) return;
    if (controls.pressed.test('T') || controls.pressed.test(Controls::Tab)) {
        const auto now = std::ranges::find(enemies, target_);
        target_ = now == enemies.end() || now + 1 == enemies.end() ? enemies.front() : *(now + 1);
    }
    if (target_ == 0) {
        target_ = aimed_at(fight_.world, *me);
        if (target_ == 0) target_ = *std::ranges::min_element(enemies, {}, [&](uint32_t id) { return glm::distance(world_find(fight_.world, id)->place, me->place); });
    }
}

// book-begin: drive
SceneView SpaceScene::drive(const Controls& controls, float dt)
{
    Tuning fresh = tuning_;
    if (tuning_follow(tuning_file_, fresh)) tuning_ = fresh, fight_.tuning = fresh, log_info("other numbers for the game");
    if (rounds_ == 0 || again_) begin();    // the places for things exist since the first `resize`
    if (controls.pressed.test('V')) first_person_ = !first_person_, fresh_ = true;
    if (controls.pressed.test('P')) paused_ = !paused_;
    if (controls.pressed.test(Controls::Enter) && fight_.state != Fight::State::Runs && since_begin_ > 1) begin();
    const float passed = paused_ ? 0.0f : std::min(dt, 0.1f);      // after a pause of the program the fight goes on where it was
    since_begin_ += passed;

    // The pointer lies in the picture of the last frame.
    const Ship* me = world_find(fight_.world, fight_.player);
    ShipInput input;
    if (me) {
        // With both weapons at once the laser decides: it meets whoever is there now.
        const Aimed aimed = aim_from_pointer(fight_.world, *me, camera_, controls.pointer, target_, controls.buttons[1] && !controls.buttons[0], fight_.tuning);
        input = input_from(controls, aimed.aim);
        helped_ = aimed.at;
    }

    std::vector<Event> events;
    bool stepped = false;
    for (waits_ += static_cast<double>(passed); waits_ >= kStep; waits_ -= kStep) {
        before_ = fight_.world;
        fight_step(fight_, input, events);
        stepped = true;
    }
    // --set bursts=2: something explodes every two seconds, 230 metres ahead; for looking at that.
    if (bursts_ > 0 && std::floor(since_begin_ / bursts_) != std::floor((since_begin_ - passed) / bursts_)) {
        const dvec3 at = last_place_ + last_facing_ * dvec3(14, 14, -230);
        events.push_back({.what = Event::What::Explosion, .from = at, .at = at, .strength = 18}), stepped = true;
    }
    hit_ = std::max(0.0f, hit_ - passed / 0.18f);
    for (const Event& e : events) {
        if ((e.what == Event::What::HitShield || e.what == Event::What::HitHull) && e.other == fight_.player) hit_ = 1;
        if (e.what == Event::What::ShipGone) log_info("after {:.1f} s: a ship is gone, {}", since_begin_, e.ship == fight_.player ? "the player's" : "somebody else's");
    }
    if (fight_.state != told_) {
        told_ = fight_.state;
        if (told_ != Fight::State::Runs) log_info("{} after {:.0f} s", told_ == Fight::State::Won ? "won" : "lost", since_begin_);
    }
    const double part = waits_ / kStep;

    // Where the ship is in this picture, between the last two steps, and the camera behind it.
    me = world_find(fight_.world, fight_.player);
    bool boosts = false;
    if (me) {
        const Ship* old = world_find(before_, fight_.player);
        last_place_ = old ? glm::mix(old->place, me->place, part) : me->place;
        last_facing_ = old ? glm::normalize(glm::slerp(old->facing, me->facing, part)) : me->facing;
        boosts = me->boosts;
    }
    SceneView view;
    if (glm::distance(last_place_, origin_) > kShiftAfter) {
        const dvec3 origin = glm::round(last_place_);
        view.shifted = vec3(origin_ - origin);
        origin_ = origin;
        stage_->shift(view.shifted);
        sound_shift(sounds_, view.shifted);
    }
    if (std::exchange(fresh_, false)) chase_begin(camera_, last_place_, last_facing_, first_person_ && me), view.cut = true;
    else if (me) chase_step(camera_, last_place_, last_facing_, boosts, first_person_, passed, &fight_.grid);

    const FightView shows = {.before = before_, .now = fight_.world, .station = *fight_.grid.station, .part = part, .origin = origin_, .player = fight_.player, .first_person = first_person_, .dt = passed, .shot_lasts = fight_.tuning.gun.left, .eye = camera_.place, .hulls = fight_.tuning.hulls};
    if (stepped) shown_.happened(*stage_, sounds_, events, shows);
    shown_.show(*stage_, sounds_, shows);
    camera_.shakes = std::max(camera_.shakes, std::exchange(shown_.shakes, 0.0f));

    view.position = local(camera_.place);
    view.fov_y = camera_.fov_y;
    const glm::mat3 turned = glm::mat3_cast(glm::quat(camera_.facing));
    view.view = glm::mat4(glm::transpose(turned));
    view.view[3] = glm::vec4(-(glm::transpose(turned) * view.position), 1);
    sound_ears(sounds_, view.view, paused_ ? 0.0f : loud_);
    // The sun's disc, as far away as makes no difference.
    const vec3 to_sun = direction_at(kSunAzimuth, kSunElevation);
    effect_show(stage_->effects(), {.look = Look::Disc, .place = view.position + 1e6f * to_sun, .light = vec3(900), .size = 1e6f * 0.0062f});
    const vec3 sun = view.position + 1e6f * to_sun;
    effect_show(stage_->effects(), {.look = Look::Glare, .place = sun, .other = {1e6f * 0.0062f, 0, 0}, .light = vec3(1.5f, 1.4f, 1.25f), .size = 0.5f});
    constexpr struct { float where, size; vec3 light; } kGhosts[] = {{-0.35f, 0.045f, {0.10f, 0.16f, 0.20f}}, {-0.62f, 0.10f, {0.05f, 0.09f, 0.06f}}, {0.42f, 0.03f, {0.20f, 0.12f, 0.06f}}, {-1.15f, 0.17f, {0.035f, 0.03f, 0.06f}}, {0.7f, 0.02f, {0.12f, 0.16f, 0.22f}}};
    for (const auto& g : kGhosts) effect_show(stage_->effects(), {.look = Look::Ghost, .place = sun, .other = {1e6f * 0.0062f, g.where, 0}, .light = 0.16f * g.light, .size = g.size});

    choose_target(controls, me);
    fill_facts(controls, me, view, passed);
    return view;
}
// book-end: drive

void SpaceScene::fill_facts(const Controls& controls, const Ship* me, const SceneView& view, float)
{
    HudFacts& f = facts_;
    f = {};
    f.view = view.view, f.fov_y = view.fov_y;
    f.first_person = first_person_;
    f.pointer = controls.pointer;
    f.wave = fight_.wave, f.waves = kWaves, f.next_wave = static_cast<float>(fight_.next_wave);
    f.outside = static_cast<float>(fight_.outside), f.outside_most = static_cast<float>(kTooLong);
    f.end = fight_.state == Fight::State::Won ? HudFacts::End::Won : fight_.state == Fight::State::Lost ? HudFacts::End::Lost : HudFacts::End::None;
    f.since_begin = since_begin_;
    f.hurt = shown_.hurt;
    const Ship* target = world_find(fight_.world, target_);
    for (const Ship& s : fight_.world.ships) {
        if (s.id == fight_.player) continue;
        const bool ours = s.side == kOurs;
        f.enemies += !ours;
        const Ship* old = world_find(before_, s.id);
        const dvec3 at = old ? glm::mix(old->place, s.place, waits_ / kStep) : s.place;
        const auto metres = static_cast<float>(glm::distance(at, last_place_));
        if (metres > 8000) continue;
        f.others.push_back({.place = local(at), .metres = metres, .shield = s.shield, .hull = s.hull, .half_long = fight_.tuning.ships[static_cast<size_t>(s.kind)].length / 2, .ours = ours, .target = s.id == target_, .heavy = s.kind == ShipKind::Heavy});
    }
    if (!me) return;
    f.alive = true;
    f.helped = helped_ != 0, f.hit = hit_;
    f.aim = local(last_place_ + last_facing_ * dvec3(me->aim) * 700.0);
    f.speed = static_cast<float>(glm::length(me->speed)), f.throttle = me->throttle, f.shield = me->shield, f.hull = me->hull, f.heat = me->heat;
    f.missiles = me->missiles, f.flares = me->flares, f.overheated = me->overheated, f.boosting = me->boosts;
    f.drifting = fight_.said.assist_off;
    f.missile_comes = std::ranges::any_of(fight_.world.missiles, [&](const Missile& m) { return m.target == fight_.player; });
    if (target && target->side != me->side) {
        const double reach = static_cast<double>(fight_.tuning.gun.speed * fight_.tuning.gun.left);
        if (glm::distance(target->place, me->place) < reach) f.has_lead = true, f.lead = local(lead_place(*me, *target, static_cast<double>(fight_.tuning.gun.speed)));
        if (me->lock_on == target_ && me->missiles > 0) f.lock = me->lock / fight_.tuning.missile.lock;
    }
}

}   // namespace

std::unique_ptr<Scene> make_space_scene() { return std::make_unique<SpaceScene>(); }

std::string space_settings_help()
{
    return "  bot            0 or 1: somebody else flies the player's ship\n  seed           which rocks and whose luck\n  first_person   0 or 1: from the nose\n  hud            0 or 1\n  again          1: another round begins, with other rocks\n  bursts         seconds from one explosion before the ship to the next; 0: none\n"
           "  loud           0 to 1; 0 from the start: no sound at all\n  and all of the scene 'model'\n";
}
